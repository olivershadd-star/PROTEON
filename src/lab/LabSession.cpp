// PROTEON - ANKS Labs
// La console, le lancement des cases, l'arrangement et le transport.
#include "Lab.h"

namespace proteon
{
float Lab::levelOf (const Track& t) const
{
    if (! t.c)
        return 0;
    return t.autoTrim ? std::min (t.c->trimDb, cautious) : t.c->trimDb;
}

void Lab::syncMix()
{
    bool solo = false;
    for (auto& t : project.tracks)
        solo |= t.solo;
    for (int t = 0; t < kTracks; ++t)
    {
        const auto& tr = project.tracks[(size_t) t];
        auto& m = core.mix[(size_t) t];
        m.gain = juce::Decibels::decibelsToGain (levelOf (tr), -100.0f);
        m.fader = juce::Decibels::decibelsToGain (tr.gainDb, -59.9f);
        m.setTone (tr.tone);
        m.pan = tr.pan;
        m.sendA = tr.sendA;
        m.sendB = tr.sendB;
        m.audible = ! tr.mute && (! solo || tr.solo);
    }
    core.masterGain = juce::Decibels::decibelsToGain (project.masterDb, -59.9f);
    core.whole.setTone (project.masterTone);
    core.glue = project.glue;
    core.limiter = project.limiter;
    core.limiterLoud = project.limiterLoud;
    core.ceilingDb = project.ceilingDb;
    core.pushDb = project.pushDb;
    for (size_t k = 0; k < 2; ++k)
    {
        core.returns[k].fader = juce::Decibels::decibelsToGain (project.buses[k].db, -59.9f);
        core.returns[k].setTone (project.buses[k].tone);
    }
}

void Lab::setBus (int k, std::function<void (BusState&)> f)
{
    f (project.buses[(size_t) k]);
    syncMix();
}

void Lab::setBusParam (int k, int param, float value)
{
    auto& b = project.buses[(size_t) k];
    if (param < 0 || param >= (int) b.p.size())
        return;
    b.p[(size_t) param] = value;
    publishBuses();
}

void Lab::setMasterSettings (std::function<void (Project&)> f)
{
    f (project);
    syncMix();
}

void Lab::levelAll()
{
    remember ("niveaux");
    for (auto& t : project.tracks)
    {
        if (! t.c)
            continue;
        t.gainDb = 0;
        // le niveau se deduit du son deja calcule ; sinon il se fera au prochain calcul
        AssetPtr a = t.assets[(size_t) t.variant];
        for (size_t v = 0; v < kVariants && ! a; ++v)
            a = t.assets[v];
        t.autoTrim = a == nullptr;
        if (a && a->rmsDb > -75)
            t.c->trimDb = autoLevel (t.c->role, a->rmsDb, a->peakDb);
    }
    project.masterDb = kMasterDb;
    syncMix();
    core.clearHolds();
    say (U8 ("Niveaux remis à plat : tous les volumes sont à 0, chaque son est remis à son niveau."));
    sendChangeMessage();
}

void Lab::setMix (int t, std::function<void (Track&)> f)
{
    f (project.tracks[(size_t) t]);
    syncMix();
}

void Lab::setMaster (float db)
{
    project.masterDb = db;
    syncMix();
}

void Lab::setBpm (double b)
{
    project.bpm = juce::jlimit (40.0, 250.0, b);
    core.bpm = project.bpm;
    bpmChanged = now();
    sendChangeMessage();
}

void Lab::launch (int t, int v)
{
    if (! project.tracks[(size_t) t].c)
        return;
    if (core.arrangement)
        setArrangement (false);
    const bool same = core.wanted[(size_t) t] == v && core.playing;
    core.wanted[(size_t) t] = same ? -1 : v;
    if (! same)
    {
        requested[(size_t) t] |= (juce::uint8) (1 << v);
        project.tracks[(size_t) t].variant = v;
        if (live && t == selected)
            liveDirty = true;
        if (! core.playing)
            play (true);
    }
    sendChangeMessage();
}

void Lab::launchRow (int v)
{
    if (core.arrangement)
        setArrangement (false);
    for (int t = 0; t < kTracks; ++t)
        if (project.tracks[(size_t) t].c)
        {
            core.wanted[(size_t) t] = v;
            project.tracks[(size_t) t].variant = v;
        }
    if (live)
        liveDirty = true;
    if (! core.playing)
        play (true);
    sendChangeMessage();
}

void Lab::stopAll()
{
    for (auto& w : core.wanted)
        w = -1;
    sendChangeMessage();
}

void Lab::paintBlock (int t, int bar, int len, int slot)
{
    auto& b = project.tracks[(size_t) t].blocks;
    std::vector<Block> out;
    for (auto x : b)
    {
        const int a = x.from, e = x.from + x.len;
        if (e <= bar || a >= bar + len)
        {
            out.push_back (x);
            continue;
        }
        if (a < bar)
        {
            auto y = x;
            y.len = bar - a;
            out.push_back (y);
        }
        if (e > bar + len)
        {
            auto y = x;
            y.from = bar + len;
            y.len = e - bar - len;
            y.transition = false;
            out.push_back (y);
        }
    }
    if (slot >= 0)
        out.push_back ({ bar, len, slot, false });
    std::sort (out.begin(), out.end(), [] (auto& x, auto& y) { return x.from < y.from; });
    std::vector<Block> merged;
    for (auto& x : out)
        if (! merged.empty() && merged.back().slot == x.slot && merged.back().from + merged.back().len == x.from
            && ! x.transition && ! merged.back().transition)
            merged.back().len += x.len;
        else
            merged.push_back (x);
    b = std::move (merged);
    publishPlan();
}

void Lab::toggleTransition (int t, int bar)
{
    const int k = project.blockAt (t, bar);
    if (k < 0)
        return;
    remember ("transition");
    auto& b = project.tracks[(size_t) t].blocks[(size_t) k];
    b.transition = ! b.transition;
    int from = 0;
    if (b.transition && ! project.transitionAt (t, k, from))
    {
        b.transition = false;
        say (U8 ("Une transition relie deux variantes différentes qui se suivent."));
    }
    publishPlan();
    sendChangeMessage();
}

void Lab::setLength (int bars)
{
    remember ("longueur");
    project.length = juce::jlimit (8, 256, bars);
    publishPlan();
    sendChangeMessage();
}

void Lab::play (bool on)
{
    if (! on)
    {
        core.playing = false;
        if (! latched)
            liveUntil = std::min (liveUntil, now() + 800);
    }
    else
    {
        core.seek (core.arrangement ? core.loopStart * 16.0 : 0.0);
        core.playing = true;
    }
    sendChangeMessage();
}

void Lab::setArrangement (bool on)
{
    if (core.arrangement == on)
        return;
    core.arrangement = on;
    if (core.playing)
        core.seek (on ? core.loopStart * 16.0 : 0.0);
    publishPlan();
    sendChangeMessage();
}

void Lab::publishPlan()
{
    auto p = std::make_unique<PlayPlan>();
    p->serial = ++planSerial;
    p->length = project.length;
    std::vector<AssetPtr> used;
    for (int t = 0; t < kTracks; ++t)
    {
        const auto& tr = project.tracks[(size_t) t];
        p->clips[(size_t) t] = tr.assets;
        p->fills[(size_t) t] = tr.fills;
        for (auto& a : tr.assets)
            if (a)
                used.push_back (a);
        for (auto& a : tr.fills)
            if (a)
                used.push_back (a);
        p->bars[(size_t) t].assign ((size_t) project.length, (juce::int8) -1);
        for (int k = 0; k < (int) tr.blocks.size(); ++k)
        {
            const auto& b = tr.blocks[(size_t) k];
            for (int bar = std::max (0, b.from); bar < std::min (project.length, b.from + b.len); ++bar)
                p->bars[(size_t) t][(size_t) bar] = (juce::int8) b.slot;
            int from = 0;
            if (project.transitionAt (t, k, from))
                for (auto& [id, a] : tr.transitions)
                    if (id == transitionId (from, b.slot, b.len, b.from) && a)
                    {
                        p->transitions[(size_t) t].push_back ({ b.from, b.len, a });
                        used.push_back (a);
                    }
        }
    }
    for (auto& a : lastAssets)
        if (std::find (used.begin(), used.end(), a) == used.end())
            graveyard.emplace_back (planSerial, now(), a);
    lastAssets = std::move (used);
    core.setPlan (std::move (p));
}

void Lab::publishBuses()
{
    auto b = std::make_unique<BusSet>();
    for (size_t k = 0; k < 2; ++k)
        if (project.buses[k].type.isNotEmpty())
        {
            b->fx[k] = createBus (project.buses[k]);
            if (b->fx[k])
                b->fx[k]->prepare (sr);
        }
    core.setBuses (std::move (b));
}
} // namespace proteon
