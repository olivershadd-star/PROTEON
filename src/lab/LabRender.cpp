// PROTEON - ANKS Labs
// Les calculs : quel son calculer ensuite, le fil de rendu, l'ecoute directe. Un seul calcul lourd a la fois.
#include "Lab.h"

namespace proteon
{
void Lab::run()
{
    while (! threadShouldExit())
    {
        wake.wait (200);
        if (threadShouldExit())
            return;
        if (! busy || done)
            continue;
        juce::ScopedNoDenormals noDenormals;
        result = renderAsset (*job, cancel);
        done = true;
    }
}

juce::uint64 Lab::transitionKey (int t, int from, int to, int len, int bar) const
{
    return project.assetKey (t, from, sr) * 31 ^ project.assetKey (t, to, sr) * 131
           ^ (juce::uint64) transitionId (from, to, len, bar);
}

bool Lab::nextRequest (RenderRequest& q, bool countOnly)
{
    int count = 0;
    bool found = false;
    if (freezing.wanted && project.tracks[(size_t) freezing.track].c)
    {
        // un son a figer passe devant ; il ne remplace le rendu d'aucune piste
        ++count;
        found = true;
        if (! countOnly)
        {
            q.c = std::make_unique<Construction> (*project.tracks[(size_t) freezing.track].c);
            q.context = contextOf (project, freezing.track);
            q.track = -1;
            q.variant = freezing.variant;
            q.fill = false;
            q.bpm = project.bpm;
            q.sr = sr;
            if (freezing.kind != Freeze::Everything)
                q.c->chain.clear();
            if (freezing.kind == Freeze::Note)
            {
                auto& p = q.c->patterns[(size_t) freezing.variant];
                int note = 48;
                for (int i = p.length; --i >= 0;)
                    if (p.steps[(size_t) i].on)
                        note = p.steps[(size_t) i].note;
                p = {};
                p.length = 64;
                p.steps[0].on = true;
                p.steps[0].note = note;
                p.steps[0].len = 8;
                p.steps[0].vel = 110;
                q.c->patterns[0] = p;
                q.c->transpose.clear();
                q.c->harmonyBars = 0;
                q.c->life = {};
                q.context = {};
                q.context.helpers.resize (rxHelpers (*q.c).size());
            }
            return true;
        }
    }
    std::array<juce::uint8, kTracks> seen {};
    auto prepare = [&] (int t, int v)
    {
        found = true;
        if (countOnly)
            return;
        q.c = std::make_unique<Construction> (*project.tracks[(size_t) t].c);
        q.context = contextOf (project, t);
        q.track = t;
        q.variant = v;
        q.fill = false;
        q.bpm = project.bpm;
        q.sr = sr;
    };
    auto want = [&] (int t, int v)
    {
        auto& tr = project.tracks[(size_t) t];
        if (! tr.c || v < 0 || (live && t == selected) || (seen[(size_t) t] >> v & 1))
            return;
        seen[(size_t) t] |= (juce::uint8) (1 << v);
        const auto key = project.assetKey (t, v, sr);
        const bool ready = tr.assets[(size_t) v] && tr.assets[(size_t) v]->key == key;
        if (! ready)
        {
            ++count;
            if (! found)
            {
                prepare (t, v);
                q.key = key;
            }
        }
        if (project.usesFill (t, v))
        {
            const auto second = project.assetKey (t, v, sr, true);
            if (! tr.fills[(size_t) v] || tr.fills[(size_t) v]->key != second)
            {
                ++count;
                if (! found)
                {
                    prepare (t, v);
                    q.key = second;
                    q.fill = true;
                }
                return;
            }
        }
        if (ready)
            requested[(size_t) t] &= (juce::uint8) ~(1 << v);
    };
    want (selected, variant());
    for (int t = 0; t < kTracks; ++t)
        want (t, core.wanted[(size_t) t]);
    for (int t = 0; t < kTracks; ++t)
        want (t, project.tracks[(size_t) t].variant);
    for (int t = 0; t < kTracks; ++t)
        for (int v = 0; v < kVariants; ++v)
            if (requested[(size_t) t] >> v & 1)
                want (t, v);
    if (core.arrangement)
        for (int t = 0; t < kTracks; ++t)
        {
            auto& tr = project.tracks[(size_t) t];
            for (int k = 0; k < (int) tr.blocks.size(); ++k)
            {
                const auto& b = tr.blocks[(size_t) k];
                want (t, b.slot);
                int from = 0;
                if (! tr.c || (live && t == selected) || ! project.transitionAt (t, k, from))
                    continue;
                const auto id = transitionId (from, b.slot, b.len, b.from);
                const auto key = transitionKey (t, from, b.slot, b.len, b.from);
                bool ok = false;
                for (auto& [i, a] : tr.transitions)
                    ok |= i == id && a && a->key == key;
                if (ok)
                    continue;
                ++count;
                if (! found)
                {
                    prepare (t, b.slot);
                    q.from = from;
                    q.glideBars = b.len;
                    q.atBar = b.from;
                    q.key = key;
                }
            }
        }
    waitingCount = count;
    return found;
}

void Lab::store (RenderRequest& q, AssetPtr a)
{
    if (q.track < 0)
    {
        frozen (q, a);
        return;
    }
    if (! a)
        return;
    auto& t = project.tracks[(size_t) q.track];
    if (! t.c)
        return;
    lastRenderSeconds = a->renderSeconds;
    lastRenderAudio = a->audio.getNumSamples() / a->rate;
    if (q.from >= 0)
    {
        const auto id = transitionId (q.from, q.variant, q.glideBars, q.atBar);
        for (auto& [i, x] : t.transitions)
            if (i == id)
            {
                x = a;
                return;
            }
        t.transitions.emplace_back (id, a);
        return;
    }
    if (q.fill)
    {
        t.fills[(size_t) q.variant] = a;
        return;
    }
    t.assets[(size_t) q.variant] = a;
    if (! project.usesFill (q.track, q.variant))
        t.fills[(size_t) q.variant] = nullptr;
    if (t.autoTrim && a->key == project.assetKey (q.track, q.variant, sr))
    {
        // mise a niveau du tirage : visible dans le bloc SORTIE, faite une seule fois
        t.autoTrim = false;
        if (a->rmsDb > -75)
            t.c->trimDb = autoLevel (t.c->role, a->rmsDb, a->peakDb);
        else
            say (U8 ("Piste ") + String (q.track + 1) + U8 (" : ce tirage est muet."));
        syncMix();
    }
}

void Lab::timerCallback()
{
    core.collect();
    for (size_t i = 0; i < graveyard.size();)
        if (core.seenPlan >= std::get<0> (graveyard[i]) && now() - std::get<1> (graveyard[i]) > 2000)
            graveyard.erase (graveyard.begin() + (long) i);
        else
            ++i;
    drainPlayed();
    drainControllers();
    followGesture();
    if (live && track().autoTrim)
    {
        // pas encore de son calcule pour connaitre son niveau : on suit la plus forte crete entendue
        const float top = juce::Decibels::gainToDecibels (core.livePeak.load(), -60.0f);
        if (const float level = std::min (kCautious, -12 - top); level < cautious - 0.2f)
        {
            cautious = level;
            syncMix();
        }
    }
    if (midiSeen.exchange (false) && current())
    {
        liveUntil = now() + 6000;
        if (! live)
            startLive();
    }

    if (busy && done)
    {
        auto q = std::move (job);
        auto a = std::move (result);
        result = nullptr;
        done = false;
        busy = false;
        cancel = false;
        jobTrack = jobVariant = -1;
        store (*q, a);
        if (a)
            publishPlan();
        sendChangeMessage();
    }
    if (live && ! latched && now() > liveUntil && (juce::int32) (now() - liveUntil) > 0)
        stopLive();
    if (liveDirty && live)
        startLive();
    if (! live && ! busy && now() - bpmChanged > 450)
    {
        auto q = std::make_unique<RenderRequest>();
        if (nextRequest (*q))
        {
            jobTrack = q->track;
            jobVariant = q->variant;
            job = std::move (q);
            cancel = false;
            busy = true;
            wake.signal();
            sendChangeMessage();
        }
    }
    else
    {
        RenderRequest q;
        nextRequest (q, true);
    }
}

void Lab::startLive()
{
    if (! current())
        return;
    if (busy)
    {
        cancel = true;
        liveDirty = true;
        live = true;
        return;
    } // le rendu en cours s'arrete, puis le direct prend la place
    liveDirty = false;
    live = true;
    if (core.liveTrack != selected)
    {
        cautious = kCautious;
        core.livePeak = 0;
        syncMix();
    }
    core.setLive (
        std::make_unique<ConstructionEngine> (*current(), contextOf (project, selected), sr, variant(), core.fill),
        selected, variant());
}

void Lab::stopLive()
{
    if (! live)
        return;
    live = liveDirty = false;
    core.setLive (nullptr, -1, 0);
    sendChangeMessage();
}

void Lab::setDirect (bool on)
{
    latched = on;
    if (on)
    {
        liveUntil = now() + 4000;
        startLive();
    }
    else
        stopLive();
    sendChangeMessage();
}

void Lab::key (int note, float vel, bool on)
{
    if (! current())
        return;
    liveUntil = now() + 6000;
    if (! live)
        startLive();
    core.uiKey (note, vel, on);
}

void Lab::edited (bool structural)
{
    project.touch (selected);
    liveUntil = now() + 3500;
    if (live)
    {
        if (structural)
            liveDirty = true;
    }
    else if (core.playing || latched)
        startLive();
    if (structural)
        sendChangeMessage();
}
} // namespace proteon
