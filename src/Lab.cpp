#include "Lab.h"

namespace proteon
{
static juce::uint32 now() { return juce::Time::getMillisecondCounter(); }

Lab::Lab() : juce::Thread ("PROTEON rendu")
{
    draw.styleId = project.styleId;
    loadBadDraws (folder().getChildFile ("MauvaisTirages.json"));
    syncMix();
    startThread (juce::Thread::Priority::low);
    startTimer (30);
}
Lab::~Lab()
{
    stopTimer();
    cancel = true;
    signalThreadShouldExit();
    wake.signal();
    stopThread (8000);
}
juce::File Lab::folder() { return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("ANKS Labs").getChildFile ("PROTEON"); }
void Lab::say (const String& s) { message = s; messageTime = now(); }

void Lab::prepare (double rate)
{
    core.prepare (rate);
    if (rate != sr) { sr = rate; live = false; core.setLive (nullptr, -1, 0); }
    publishBuses();
}

// ====================================================================== fil de rendu : un son apres l'autre
void Lab::run()
{
    while (! threadShouldExit())
    {
        wake.wait (200);
        if (threadShouldExit()) return;
        if (! busy || done) continue;
        juce::ScopedNoDenormals noDenormals;
        result = renderAsset (*job, cancel);
        done = true;
    }
}

juce::uint64 Lab::transitionKey (int t, int from, int to, int len, int bar) const
{
    return project.assetKey (t, from, sr) * 31 ^ project.assetKey (t, to, sr) * 131 ^ (juce::uint64) transitionId (from, to, len, bar);
}

bool Lab::nextRequest (RenderRequest& q, bool countOnly)
{
    int count = 0;
    bool found = false;
    std::array<juce::uint8, kTracks> seen {};
    auto fill = [&] (int t, int v)
    {
        found = true;
        if (countOnly) return;
        q.c = std::make_unique<Construction> (*project.tracks[(size_t) t].c);
        q.helpers = helperPatterns (project, *q.c);
        q.track = t; q.variant = v; q.bpm = project.bpm; q.sr = sr;
    };
    auto want = [&] (int t, int v)
    {
        auto& tr = project.tracks[(size_t) t];
        if (! tr.c || v < 0 || (live && t == selected) || (seen[(size_t) t] >> v & 1)) return;
        seen[(size_t) t] |= (juce::uint8) (1 << v);
        const auto key = project.assetKey (t, v, sr);
        if (tr.assets[(size_t) v] && tr.assets[(size_t) v]->key == key) { requested[(size_t) t] &= (juce::uint8) ~(1 << v); return; }
        ++count;
        if (! found) { fill (t, v); q.key = key; }
    };
    want (selected, variant());
    for (int t = 0; t < kTracks; ++t) want (t, core.wanted[(size_t) t]);
    for (int t = 0; t < kTracks; ++t) want (t, project.tracks[(size_t) t].variant);
    for (int t = 0; t < kTracks; ++t) for (int v = 0; v < kVariants; ++v) if (requested[(size_t) t] >> v & 1) want (t, v);
    if (core.arrangement)
        for (int t = 0; t < kTracks; ++t)
        {
            auto& tr = project.tracks[(size_t) t];
            for (int k = 0; k < (int) tr.blocks.size(); ++k)
            {
                const auto& b = tr.blocks[(size_t) k];
                want (t, b.slot);
                int from = 0;
                if (! tr.c || (live && t == selected) || ! project.transitionAt (t, k, from)) continue;
                const auto id = transitionId (from, b.slot, b.len, b.from);
                const auto key = transitionKey (t, from, b.slot, b.len, b.from);
                bool ok = false;
                for (auto& [i, a] : tr.transitions) ok |= i == id && a && a->key == key;
                if (ok) continue;
                ++count;
                if (! found) { fill (t, b.slot); q.from = from; q.glideBars = b.len; q.atBar = b.from; q.key = key; }
            }
        }
    waitingCount = count;
    return found;
}

void Lab::store (RenderRequest& q, AssetPtr a)
{
    if (! a) return;
    auto& t = project.tracks[(size_t) q.track];
    if (! t.c) return;
    lastRenderSeconds = a->renderSeconds;
    lastRenderAudio = a->audio.getNumSamples() / a->rate;
    if (q.from >= 0)
    {
        const auto id = transitionId (q.from, q.variant, q.glideBars, q.atBar);
        for (auto& [i, x] : t.transitions) if (i == id) { x = a; return; }
        t.transitions.emplace_back (id, a);
        return;
    }
    t.assets[(size_t) q.variant] = a;
    if (t.autoTrim && a->key == project.assetKey (q.track, q.variant, sr))
    {
        // mise a niveau du tirage : visible dans le bloc SORTIE, faite une seule fois
        t.autoTrim = false;
        if (a->rmsDb > -75) t.c->trimDb = juce::jlimit (-30.0f, 24.0f, std::round ((levelTarget (t.c->role) - a->rmsDb) * 10) / 10);
        else say (U8 ("Piste ") + String (q.track + 1) + U8 (" : ce tirage est muet."));
        syncMix();
    }
}

void Lab::timerCallback()
{
    core.collect();
    for (size_t i = 0; i < graveyard.size();)
        if (core.seenPlan >= std::get<0> (graveyard[i]) && now() - std::get<1> (graveyard[i]) > 2000) graveyard.erase (graveyard.begin() + (long) i);
        else ++i;
    if (midiSeen.exchange (false) && current()) { liveUntil = now() + 6000; if (! live) startLive(); }

    if (busy && done)
    {
        auto q = std::move (job);
        auto a = std::move (result);
        result = nullptr;
        done = false; busy = false; cancel = false; jobTrack = jobVariant = -1;
        store (*q, a);
        if (a) publishPlan();
        sendChangeMessage();
    }
    if (live && ! latched && now() > liveUntil && (juce::int32) (now() - liveUntil) > 0) stopLive();
    if (liveDirty && live) startLive();
    if (! live && ! busy && now() - bpmChanged > 450)
    {
        auto q = std::make_unique<RenderRequest>();
        if (nextRequest (*q))
        {
            jobTrack = q->track; jobVariant = q->variant;
            job = std::move (q);
            cancel = false;
            busy = true;
            wake.signal();
            sendChangeMessage();
        }
    }
    else { RenderRequest q; nextRequest (q, true); }
}

// ====================================================================== direct
void Lab::startLive()
{
    if (! current()) return;
    if (busy) { cancel = true; liveDirty = true; live = true; return; }    // le rendu en cours s'arrete, puis le direct prend la place
    liveDirty = false;
    live = true;
    core.setLive (std::make_unique<ConstructionEngine> (*current(), helperPatterns (project, *current()), sr, variant()), selected, variant());
}
void Lab::stopLive()
{
    if (! live) return;
    live = liveDirty = false;
    core.setLive (nullptr, -1, 0);
    sendChangeMessage();
}
void Lab::setDirect (bool on)
{
    latched = on;
    if (on) { liveUntil = now() + 4000; startLive(); }
    else stopLive();
    sendChangeMessage();
}
void Lab::key (int note, float vel, bool on)
{
    if (! current()) return;
    liveUntil = now() + 6000;
    if (! live) startLive();
    core.uiKey (note, vel, on);
}

void Lab::edited (bool structural)
{
    project.touch (selected);
    liveUntil = now() + 3500;
    if (live) { if (structural) liveDirty = true; }
    else if (core.playing || latched) startLive();
    if (structural) sendChangeMessage();
}

void Lab::set (Target t, float v, bool rebuild)
{
    if (! current()) return;
    const bool first = ! live;
    proteon::setParam (*current(), t, v, variant());
    if (t.block == kOutBlock) { syncMix(); return; }
    const bool type = t.block == kOscBlock && (t.param == opTypeA || t.param == opTypeB);
    edited (rebuild || type);
    if (! first && ! rebuild && ! type) core.liveParam (t, v);
}
void Lab::setPattern (const Pattern& p)
{
    if (! current()) return;
    const double before = current()->loopLen16 (variant());
    current()->patterns[(size_t) variant()] = p;
    project.touchPattern (selected, variant());
    liveUntil = now() + 3500;
    if (live) { liveDirty = liveDirty || before != current()->loopLen16 (variant()); core.livePattern (variant(), p); }
    else if (core.playing || latched) startLive();
}

// ====================================================================== recherche
void Lab::replaced()
{
    latched = false;
    stopLive();
    requested.fill (0);
    if (busy) cancel = true;
    if (! project.tracks[(size_t) selected].c) for (int t = 0; t < kTracks; ++t) if (project.tracks[(size_t) t].c) { selected = t; break; }
    syncMix();
    publishBuses();
    publishPlan();
    sendChangeMessage();
}
void Lab::random()
{
    remember ("tirage");
    draw.seed = (juce::uint32) juce::Random::getSystemRandom().nextInt (0x7ffffffe) + 1;
    drawSong (project, draw);
    for (int t = 0; t < kTracks; ++t)
    {
        if (project.tracks[(size_t) t].locked) continue;
        hybridize (project, t, hybrid, draw.seed);
        if (auto& c = project.tracks[(size_t) t].c) linkMacros (*c);
        core.wanted[(size_t) t] = project.tracks[(size_t) t].c ? 0 : -1;
    }
    core.bpm = project.bpm;
    replaced();
    if (! core.playing) play (true);        // chaque son entre des qu'il est pret
}
void Lab::redrawSelected()
{
    if (! track().c) return;
    remember ("piste");
    auto o = draw;
    o.styleId = project.styleId;
    o.seed = (juce::uint32) juce::Random::getSystemRandom().nextInt (0x7ffffffe) + 1;
    if (! redrawTrack (project, selected, o)) { say (U8 ("Cette piste a été construite à la main : pas de recette à retirer.")); return; }
    hybridize (project, selected, hybrid, o.seed);
    linkMacros (*track().c);
    if (core.wanted[(size_t) selected] < 0) core.wanted[(size_t) selected] = variant();
    replaced();
}
void Lab::addTrack (const String& role)
{
    remember ("ajout");
    auto o = draw;
    if (project.song) o.styleId = project.styleId; else project.styleId = o.styleId;
    o.seed = (juce::uint32) juce::Random::getSystemRandom().nextInt (0x7ffffffe) + 1;
    const int t = addRole (project, role, o);
    if (t < 0) { say (U8 ("Les 16 pistes sont prises.")); return; }
    hybridize (project, t, hybrid, o.seed);
    linkMacros (*project.tracks[(size_t) t].c);
    selected = t;
    core.wanted[(size_t) t] = 0;
    core.bpm = project.bpm;
    replaced();
}
void Lab::addManual()
{
    int t = 0;
    while (t < kTracks && project.tracks[(size_t) t].c) ++t;
    if (t >= kTracks) { say (U8 ("Les 16 pistes sont prises.")); return; }
    remember ("ajout");
    Track n;
    n.c = std::make_unique<Construction>();
    auto& c = *n.c;
    c.role = "LEAD";
    n.name = "MANUEL";
    initSource (c, SourceKind::Oscillators);
    for (auto& p : c.patterns) for (int i : { 0, 3, 6, 10 }) { p.steps[(size_t) i].on = true; p.steps[(size_t) i].note = 36 + project.root + (i == 6 ? 7 : 0); }
    static const char* const names[4] = { "MACRO 1", "MACRO 2", "MACRO 3", "MACRO 4" };
    for (size_t i = 0; i < 4; ++i) c.macros[i].name = names[i];
    project.tracks[(size_t) t] = std::move (n);
    selected = t;
    core.wanted[(size_t) t] = 0;
    replaced();
}
void Lab::removeTrack (int t)
{
    if (! project.tracks[(size_t) t].c) return;
    remember ("retrait");
    project.tracks[(size_t) t] = Track();
    core.wanted[(size_t) t] = -1;
    replaced();
}
void Lab::badDraw()
{
    if (! project.song) { say (U8 ("Rien à signaler : fais d'abord un tirage.")); return; }
    reportBadDraw (project);
    say (U8 ("Noté : ce mélange sortira moins souvent."));
}
void Lab::structure()
{
    remember ("structure");
    structureAuto (project, (juce::uint32) juce::Random::getSystemRandom().nextInt (0x7ffffffe) + 1);
    publishPlan();
    sendChangeMessage();
}

// ====================================================================== edition
void Lab::select (int t)
{
    if (t == selected) return;
    latched = false;
    stopLive();
    selected = t;
    sendChangeMessage();
}
void Lab::selectVariant (int v)
{
    track().variant = v;
    if (live) liveDirty = true;
    sendChangeMessage();
}
void Lab::addModule (const String& type)
{
    if (! current()) return;
    if (current()->chain.size() >= 10) { say (U8 ("10 modules dans la chaîne : retire-en un d'abord.")); return; }
    remember ("module+");
    current()->chain.push_back (makeInst (project, type));
    edited (true);
}
void Lab::addRack (int i)
{
    if (! current()) return;
    if (current()->chain.size() >= 10) { say (U8 ("10 modules dans la chaîne : retire-en un d'abord.")); return; }
    remember ("module+");
    current()->chain.push_back (makeNamedRack (project, i));
    edited (true);
}
void Lab::removeModule (int id)
{
    if (! current()) return;
    remember ("module-");
    auto& ch = current()->chain;
    ch.erase (std::remove_if (ch.begin(), ch.end(), [id] (auto& m) { return m.id == id; }), ch.end());
    for (auto& m : ch) if (m.type == "rack" && m.kids.size() > 1)
        for (size_t k = 0; k < m.kids.size(); ++k)
            if (m.kids[k].id == id)
            {
                m.kids.erase (m.kids.begin() + (long) k);
                std::vector<std::pair<int, int>> f;
                for (auto& x : m.face) if (x.first != (int) k) f.emplace_back (x.first > (int) k ? x.first - 1 : x.first, x.second);
                m.face = f;
                break;
            }
    edited (true);
}
void Lab::moveModule (int id, int d)
{
    if (! current()) return;
    auto shift = [&] (std::vector<ModuleInst>& v, bool rack, ModuleInst* owner)
    {
        for (int i = 0; i < (int) v.size(); ++i)
            if (v[(size_t) i].id == id)
            {
                const int to = juce::jlimit (0, (int) v.size() - 1, i + d);
                if (to == i) return true;
                remember ("ordre");
                std::swap (v[(size_t) i], v[(size_t) to]);
                if (rack) for (auto& f : owner->face) f.first = f.first == i ? to : (f.first == to ? i : f.first);
                edited (true);
                return true;
            }
        return false;
    };
    if (shift (current()->chain, false, nullptr)) return;
    for (auto& m : current()->chain) if (shift (m.kids, true, &m)) return;
}
void Lab::setOn (int id, bool on) { if (auto* m = current() ? current()->find (id) : nullptr) { remember ("actif"); m->on = on; edited (true); } }
void Lab::setSource (SourceKind k)
{
    auto* c = current();
    if (! c || c->source == k) return;
    if (k == SourceKind::Rx && ! c->rx) { say (U8 ("Cette construction n'a pas de voix RANDOMIZER X.")); return; }
    remember ("source");
    initSource (*c, k);
    c->source = k;
    track().autoTrim = true;
    edited (true);
}
void Lab::loadWaveAudio (Construction& c)
{
    if (c.waveFile.isEmpty()) return;
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (juce::File (c.waveFile)));
    if (! r) { say (U8 ("Son introuvable : ") + juce::File (c.waveFile).getFileName() + U8 (". Recharge-le depuis la case Source.")); return; }
    const int n = (int) std::min<juce::int64> (r->lengthInSamples, (juce::int64) (r->sampleRate * 60));
    c.waveAudio = std::make_shared<juce::AudioBuffer<float>> ((int) std::min (2u, r->numChannels), n);
    r->read (c.waveAudio.get(), 0, n, 0, true, true);
    c.waveRate = r->sampleRate;
}
void Lab::loadWave (const juce::File& f)
{
    auto* c = current();
    if (! c) return;
    remember ("wave");
    initSource (*c, SourceKind::Wave);
    c->waveFile = f.getFullPathName();
    loadWaveAudio (*c);
    c->source = SourceKind::Wave;
    track().autoTrim = true;
    edited (true);
}
void Lab::setLane (Target t, std::vector<juce::Point<float>> pts)
{
    auto* c = current();
    if (! c) return;
    std::sort (pts.begin(), pts.end(), [] (auto a, auto b) { return a.x < b.x; });
    auto it = std::find_if (c->lanes.begin(), c->lanes.end(), [t] (auto& l) { return l.target == t; });
    if (pts.empty()) { if (it != c->lanes.end()) c->lanes.erase (it); }
    else if (it != c->lanes.end()) it->points = std::move (pts);
    else c->lanes.push_back ({ t, std::move (pts) });
    edited (true);
}
void Lab::assignMacro (int m, Target t)
{
    auto* c = current();
    if (! c || t.block == kMacroBlock || t.block == kOutBlock) return;
    remember ("macro");
    auto& v = c->macros[(size_t) m].targets;
    v.erase (std::remove_if (v.begin(), v.end(), [t] (auto& x) { return x.t == t; }), v.end());
    // de la valeur actuelle jusqu'au bout de la course
    const auto blocks = blocksOf (*c);
    const auto* i = paramInfo (blocks, t);
    v.push_back ({ t, i ? i->toNorm (get (t)) : 0.0f, 1.0f });
    if (i) say ("Macro " + String (m + 1) + " > " + i->name);
    edited (true);
}
void Lab::clearMacro (int m) { if (auto* c = current()) { remember ("macro"); c->macros[(size_t) m].targets.clear(); c->macros[(size_t) m].value = 0; edited (true); } }
void Lab::copyVariant (int from, int to)
{
    auto* c = current();
    if (! c || from == to) return;
    remember ("copie");
    c->patterns[(size_t) to] = c->patterns[(size_t) from];
    for (auto& b : blocksOf (*c)) if (b.id >= kRxBlock && b.id < kFirstInst) for (int k = 0; k < (int) b.params.size(); ++k) proteon::setParam (*c, { b.id, k }, getParam (*c, { b.id, k }, from), to);
    project.touchPattern (selected, to);
    sendChangeMessage();
}
void Lab::copySoundTo (int t)
{
    if (! current() || t == selected) return;
    remember ("copie");
    Track n = track();
    n.part = -1; n.locked = false; n.assets = {}; n.transitions.clear(); n.revision = nextRevision();
    project.tracks[(size_t) t] = std::move (n);
    replaced();
}

// ====================================================================== console et arrangement
void Lab::syncMix()
{
    bool solo = false;
    for (auto& t : project.tracks) solo |= t.solo;
    for (int t = 0; t < kTracks; ++t)
    {
        const auto& tr = project.tracks[(size_t) t];
        auto& m = core.mix[(size_t) t];
        m.gain = juce::Decibels::decibelsToGain (tr.gainDb + (tr.c ? tr.c->trimDb : 0.0f), -59.9f);
        if (tr.gainDb <= -59.9f) m.gain = 0;
        m.pan = tr.pan; m.sendA = tr.sendA; m.sendB = tr.sendB;
        m.audible = ! tr.mute && (! solo || tr.solo);
    }
    core.masterGain = juce::Decibels::decibelsToGain (project.masterDb, -59.9f);
    core.limiter = project.limiter;
}
void Lab::setMix (int t, std::function<void (Track&)> f) { f (project.tracks[(size_t) t]); syncMix(); }
void Lab::setMaster (float db) { project.masterDb = db; syncMix(); }
void Lab::setBpm (double b) { project.bpm = juce::jlimit (40.0, 250.0, b); core.bpm = project.bpm; bpmChanged = now(); sendChangeMessage(); }
void Lab::launch (int t, int v)
{
    if (! project.tracks[(size_t) t].c) return;
    if (core.arrangement) setArrangement (false);
    const bool same = core.wanted[(size_t) t] == v && core.playing;
    core.wanted[(size_t) t] = same ? -1 : v;
    if (! same)
    {
        requested[(size_t) t] |= (juce::uint8) (1 << v);
        project.tracks[(size_t) t].variant = v;
        if (live && t == selected) liveDirty = true;
        if (! core.playing) play (true);
    }
    sendChangeMessage();
}
void Lab::launchRow (int v)
{
    if (core.arrangement) setArrangement (false);
    for (int t = 0; t < kTracks; ++t) if (project.tracks[(size_t) t].c) { core.wanted[(size_t) t] = v; project.tracks[(size_t) t].variant = v; }
    if (live) liveDirty = true;
    if (! core.playing) play (true);
    sendChangeMessage();
}
void Lab::stopAll() { for (auto& w : core.wanted) w = -1; sendChangeMessage(); }
void Lab::paintBlock (int t, int bar, int len, int slot)
{
    auto& b = project.tracks[(size_t) t].blocks;
    std::vector<Block> out;
    for (auto x : b)
    {
        const int a = x.from, e = x.from + x.len;
        if (e <= bar || a >= bar + len) { out.push_back (x); continue; }
        if (a < bar) { auto y = x; y.len = bar - a; out.push_back (y); }
        if (e > bar + len) { auto y = x; y.from = bar + len; y.len = e - bar - len; y.transition = false; out.push_back (y); }
    }
    if (slot >= 0) out.push_back ({ bar, len, slot, false });
    std::sort (out.begin(), out.end(), [] (auto& x, auto& y) { return x.from < y.from; });
    std::vector<Block> merged;
    for (auto& x : out)
        if (! merged.empty() && merged.back().slot == x.slot && merged.back().from + merged.back().len == x.from && ! x.transition && ! merged.back().transition) merged.back().len += x.len;
        else merged.push_back (x);
    b = std::move (merged);
    publishPlan();
}
void Lab::toggleTransition (int t, int bar)
{
    const int k = project.blockAt (t, bar);
    if (k < 0) return;
    remember ("transition");
    auto& b = project.tracks[(size_t) t].blocks[(size_t) k];
    b.transition = ! b.transition;
    int from = 0;
    if (b.transition && ! project.transitionAt (t, k, from)) { b.transition = false; say (U8 ("Une transition relie deux variantes différentes qui se suivent.")); }
    publishPlan();
    sendChangeMessage();
}
void Lab::setLength (int bars) { remember ("longueur"); project.length = juce::jlimit (8, 256, bars); publishPlan(); sendChangeMessage(); }

void Lab::play (bool on)
{
    if (! on) { core.playing = false; if (! latched) liveUntil = std::min (liveUntil, now() + 800); }
    else { core.seek (core.arrangement ? core.loopStart * 16.0 : 0.0); core.playing = true; }
    sendChangeMessage();
}
void Lab::setArrangement (bool on)
{
    if (core.arrangement == on) return;
    core.arrangement = on;
    if (core.playing) core.seek (on ? core.loopStart * 16.0 : 0.0);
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
        for (auto& a : tr.assets) if (a) used.push_back (a);
        p->bars[(size_t) t].assign ((size_t) project.length, (juce::int8) -1);
        for (int k = 0; k < (int) tr.blocks.size(); ++k)
        {
            const auto& b = tr.blocks[(size_t) k];
            for (int bar = std::max (0, b.from); bar < std::min (project.length, b.from + b.len); ++bar) p->bars[(size_t) t][(size_t) bar] = (juce::int8) b.slot;
            int from = 0;
            if (project.transitionAt (t, k, from))
                for (auto& [id, a] : tr.transitions) if (id == transitionId (from, b.slot, b.len, b.from) && a) { p->transitions[(size_t) t].push_back ({ b.from, b.len, a }); used.push_back (a); }
        }
    }
    for (auto& a : lastAssets) if (std::find (used.begin(), used.end(), a) == used.end()) graveyard.emplace_back (planSerial, now(), a);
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
            if (b->fx[k]) b->fx[k]->prepare (sr);
            b->gain[k] = juce::Decibels::decibelsToGain (project.buses[k].db);
        }
    core.setBuses (std::move (b));
}

// ====================================================================== etats montres a l'ecran
Lab::Cell Lab::cell (int t, int v) const
{
    const auto& tr = project.tracks[(size_t) t];
    if (! tr.c) return Cell::Empty;
    if (busy && t == jobTrack && v == jobVariant) return Cell::Rendering;
    const auto& a = tr.assets[(size_t) v];
    if (! a) return Cell::Waiting;
    return a->key == project.assetKey (t, v, sr) ? Cell::Ready : Cell::Stale;
}
bool Lab::allReady() { RenderRequest q; return ! busy && ! live && ! nextRequest (q, true); }
String Lab::status() const
{
    if (now() - messageTime < 5000 && message.isNotEmpty()) return message;
    const auto name = [this] (int t) { return String (t + 1).paddedLeft ('0', 2) + " " + project.tracks[(size_t) t].name; };
    if (live) return U8 ("ÉCOUTE DIRECTE : ") + name (selected) + (waitingCount > 0 ? U8 ("  ·  ") + String (waitingCount) + U8 (" rendu(s) en attente") : String());
    if (busy) return "CALCUL : " + name (std::max (0, jobTrack)) + " " + String::charToString ((juce::juce_wchar) kVariantNames[std::max (0, jobVariant)]) + (waitingCount > 1 ? U8 ("  ·  encore ") + String (waitingCount - 1) : String());
    return U8 ("UNE CONSTRUCTION ACTIVE : ") + (project.tracks[(size_t) selected].c ? name (selected) : String ("aucune"));
}

// ====================================================================== historique et fichiers
void Lab::remember (const String& tag)
{
    if (tag == lastTag && now() - lastRemember < 900 && ! past.empty()) { lastRemember = now(); return; }
    lastTag = tag; lastRemember = now();
    past.push_back (project);
    future.clear();
    if (past.size() > 30) past.pop_front();
    if (past.size() > 5) { auto& old = past[past.size() - 6]; for (auto& t : old.tracks) { t.assets = {}; t.transitions.clear(); } }
}
void Lab::undo()
{
    if (past.empty()) return;
    future.push_back (std::move (project));
    project = std::move (past.back());
    past.pop_back();
    lastTag = {};
    core.bpm = project.bpm;
    replaced();
}
void Lab::redo()
{
    if (future.empty()) return;
    past.push_back (std::move (project));
    project = std::move (future.back());
    future.pop_back();
    lastTag = {};
    core.bpm = project.bpm;
    replaced();
}
void Lab::newProject()
{
    remember ("nouveau");
    project = Project();
    file = juce::File();
    play (false);
    stopAll();
    core.bpm = project.bpm;
    replaced();
}

static juce::Result writeWav (const juce::File& f, const juce::AudioBuffer<float>& b, double rate, int bits)
{
    f.deleteFile();
    std::unique_ptr<juce::OutputStream> os (f.createOutputStream().release());
    if (! os) return juce::Result::fail (U8 ("Impossible d'écrire ") + f.getFullPathName());
    juce::WavAudioFormat wav;
    auto w = wav.createWriterFor (os, juce::AudioFormatWriterOptions().withSampleRate (rate).withNumChannels (2).withBitsPerSample (bits)
        .withSampleFormat (bits == 32 ? juce::AudioFormatWriterOptions::SampleFormat::floatingPoint : juce::AudioFormatWriterOptions::SampleFormat::integral));
    if (! w || ! w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples())) return juce::Result::fail (U8 ("Écriture interrompue : ") + f.getFileName());
    return juce::Result::ok();
}

juce::Result Lab::save (const juce::File& f)
{
    project.name = f.getFileNameWithoutExtension();
    auto v = project.toVar();
    // les rendus a jour accompagnent le projet, dans un dossier du meme nom
    const auto dir = f.getSiblingFile (f.getFileNameWithoutExtension() + "_rendus");
    juce::Array<juce::var> list;
    for (int t = 0; t < kTracks; ++t)
        for (int k = 0; k < kVariants; ++k)
        {
            const auto& a = project.tracks[(size_t) t].assets[(size_t) k];
            if (! a || a->key != project.assetKey (t, k, sr)) continue;
            dir.createDirectory();
            const auto name = String (t + 1).paddedLeft ('0', 2) + "_" + String::charToString ((juce::juce_wchar) kVariantNames[k]) + ".wav";
            if (const auto r = writeWav (dir.getChildFile (name), a->audio, a->rate, 32); r.failed()) return r;
            auto* o = new juce::DynamicObject();
            o->setProperty ("piste", t); o->setProperty ("variante", k); o->setProperty ("fichier", name); o->setProperty ("duree16", a->len16); o->setProperty ("bpm", a->bpm);
            list.add (juce::var (o));
        }
    v.getDynamicObject()->setProperty ("rendus", list);
    juce::TemporaryFile tmp (f);
    if (! f.getParentDirectory().createDirectory() || ! tmp.getFile().replaceWithText (juce::JSON::toString (v, true)) || ! tmp.overwriteTargetFileWithTemporary())
        return juce::Result::fail (U8 ("Impossible d'enregistrer dans ce dossier."));
    file = f;
    say (U8 ("Enregistré : ") + f.getFileName());
    return juce::Result::ok();
}

juce::Result Lab::open (const juce::File& f)
{
    juce::var v;
    if (const auto r = juce::JSON::parse (f.loadFileAsString(), v); r.failed()) return juce::Result::fail (U8 ("Fichier illisible."));
    Project p;
    String error;
    if (! p.fromVar (v, error)) return juce::Result::fail (error);
    remember ("ouvrir");
    project = std::move (p);
    for (auto& t : project.tracks) if (t.c) loadWaveAudio (*t.c);
    const auto dir = f.getSiblingFile (f.getFileNameWithoutExtension() + "_rendus");
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    if (auto* a = v["rendus"].getArray())
        for (auto& x : *a)
        {
            const int t = x["piste"], k = x["variante"];
            if (t < 0 || t >= kTracks || k < 0 || k >= kVariants) continue;
            std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (dir.getChildFile (juce::File::createLegalFileName (x["fichier"].toString()))));
            if (! r || r->sampleRate != sr) continue;      // absent ou autre frequence : il sera recalcule
            auto as = std::make_shared<AudioAsset>();
            as->audio.setSize (2, (int) r->lengthInSamples);
            r->read (&as->audio, 0, (int) r->lengthInSamples, 0, true, true);
            as->rate = r->sampleRate; as->len16 = x["duree16"]; as->bpm = x["bpm"]; as->key = project.assetKey (t, k, sr);
            project.tracks[(size_t) t].assets[(size_t) k] = as;
        }
    file = f;
    draw.styleId = project.styleId;
    play (false);
    for (int t = 0; t < kTracks; ++t) core.wanted[(size_t) t] = project.tracks[(size_t) t].c ? project.tracks[(size_t) t].variant : -1;
    core.bpm = project.bpm;
    replaced();
    say (U8 ("Ouvert : ") + f.getFileName());
    return juce::Result::ok();
}

juce::Result Lab::exportLoops (const juce::File& dir, int& count)
{
    count = 0;
    if (! dir.createDirectory()) return juce::Result::fail (U8 ("Impossible de créer le dossier."));
    for (int t = 0; t < kTracks; ++t)
        for (int k = 0; k < kVariants; ++k)
        {
            const auto& tr = project.tracks[(size_t) t];
            const auto& a = tr.assets[(size_t) k];
            if (! tr.c || ! a) continue;
            auto b = a->audio;
            b.applyGain (juce::Decibels::decibelsToGain (tr.c->trimDb));
            const auto name = juce::File::createLegalFileName (String (t + 1).paddedLeft ('0', 2) + "_" + tr.name + "_" + String::charToString ((juce::juce_wchar) kVariantNames[k]) + "_" + String (juce::roundToInt (a->bpm)) + "bpm.wav");
            if (const auto r = writeWav (dir.getChildFile (name), b, a->rate, 24); r.failed()) return r;
            ++count;
        }
    return juce::Result::ok();
}

juce::Result Lab::exportMix (const juce::File& f)
{
    // seulement la lecture des clips deja calcules : aucune construction n'est relancee
    AudioCore c;
    c.prepare (sr);
    c.bpm = project.bpm;
    c.arrangement = true;
    c.masterGain = core.masterGain.load();
    c.limiter = core.limiter.load();
    for (size_t t = 0; t < kTracks; ++t) { c.mix[t].gain = core.mix[t].gain.load(); c.mix[t].pan = core.mix[t].pan.load(); c.mix[t].sendA = core.mix[t].sendA.load(); c.mix[t].sendB = core.mix[t].sendB.load(); c.mix[t].audible = core.mix[t].audible.load(); }
    {
        auto p = std::make_unique<PlayPlan>();
        p->length = project.length;
        for (int t = 0; t < kTracks; ++t)
        {
            const auto& tr = project.tracks[(size_t) t];
            p->clips[(size_t) t] = tr.assets;
            p->bars[(size_t) t].assign ((size_t) project.length, (juce::int8) -1);
            for (int k = 0; k < (int) tr.blocks.size(); ++k)
            {
                const auto& b = tr.blocks[(size_t) k];
                for (int bar = std::max (0, b.from); bar < std::min (project.length, b.from + b.len); ++bar) p->bars[(size_t) t][(size_t) bar] = (juce::int8) b.slot;
                int from = 0;
                if (project.transitionAt (t, k, from)) for (auto& [id, a] : tr.transitions) if (id == transitionId (from, b.slot, b.len, b.from) && a) p->transitions[(size_t) t].push_back ({ b.from, b.len, a });
            }
        }
        c.setPlan (std::move (p));
        auto bs = std::make_unique<BusSet>();
        for (size_t k = 0; k < 2; ++k) if (project.buses[k].type.isNotEmpty()) { bs->fx[k] = createBus (project.buses[k]); if (bs->fx[k]) bs->fx[k]->prepare (sr); bs->gain[k] = juce::Decibels::decibelsToGain (project.buses[k].db); }
        c.setBuses (std::move (bs));
    }
    c.playing = true;
    const int total = (int) (project.length * 16.0 * 15.0 / project.bpm * sr), tail = (int) (4 * sr);
    juce::AudioBuffer<float> out (2, total + tail);
    out.clear();
    for (int d = 0; d < total + tail; d += 512)
    {
        if (d >= total) c.playing = false;
        const int n = std::min ({ 512, total + tail - d, d < total ? total - d : 512 });
        c.process (out.getWritePointer (0) + d, out.getWritePointer (1) + d, n);
        if (n < 512 && d < total) d -= 512 - n;
    }
    return writeWav (f, out, sr, 24);
}
} // namespace proteon
