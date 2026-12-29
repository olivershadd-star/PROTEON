// PROTEON - ANKS Labs
// Les motifs : pas, locks, VARIER, GENERER, LIVE REC.
#include "Lab.h"

namespace proteon
{
void Lab::setPattern (const Pattern& p)
{
    if (! current())
        return;
    const auto& old = current()->patterns[(size_t) variant()];
    const auto listened = project.above (selected, variant());
    auto length = [&]
    { return std::make_pair (current()->loopLen16 (variant()), current()->clipLen16 (variant(), &listened)); };
    const auto before = length();
    // un reglage verrouille pour la premiere fois demande une construction neuve en direct
    std::set<std::pair<int, int>> known;
    for (auto& s : old.steps)
        for (int k = 0; k < s.locks; ++k)
            known.insert ({ s.lock[(size_t) k].t.block, s.lock[(size_t) k].t.param });
    if (old.lfo.active())
        known.insert ({ old.lfo.dest.block, old.lfo.dest.param });
    bool fresh = p.lfo.active() && ! known.count ({ p.lfo.dest.block, p.lfo.dest.param });
    for (auto& s : p.steps)
        for (int k = 0; k < s.locks; ++k)
            fresh |= ! known.count ({ s.lock[(size_t) k].t.block, s.lock[(size_t) k].t.param });
    fresh |= p.uses (condNei, condNotNei) != old.uses (condNei, condNotNei);
    current()->patterns[(size_t) variant()] = p;
    project.touchPattern (selected, variant());
    liveUntil = now() + 3500;
    if (live)
    {
        liveDirty = liveDirty || fresh || before != length();
        core.livePattern (variant(), p);
    }
    else if (core.playing || latched)
        startLive();
}

void Lab::lockSteps (const std::set<int>& steps, Target t, float value)
{
    auto* c = current();
    if (! c || steps.empty())
        return;
    const auto blocks = blocksOf (*c);
    const auto* info = paramInfo (blocks, t);
    if (! info || ! lockable (*info, t))
    {
        say (U8 ("Ce réglage ne peut pas changer pas par pas."));
        return;
    }
    auto p = c->patterns[(size_t) variant()];
    bool full = false;
    for (int i : steps)
        if (i >= 0 && i < p.length)
        {
            auto& s = p.steps[(size_t) i];
            for (int k = s.locks; --k >= 0;)
                if (! paramInfo (blocks, s.lock[(size_t) k].t))
                    s.removeLock (s.lock[(size_t) k].t);
            full |= ! s.setLock (t, info->toNorm (value));
        }
    if (full)
        say (U8 ("8 locks par pas au maximum : enlèves-en un d'abord."));
    setPattern (p);
}

void Lab::unlockSteps (const std::set<int>& steps, Target t)
{
    auto* c = current();
    if (! c)
        return;
    auto p = c->patterns[(size_t) variant()];
    for (int i : steps)
        if (i >= 0 && i < kMaxSteps)
            p.steps[(size_t) i].removeLock (t);
    setPattern (p);
}

void Lab::keepVariant (int v)
{
    track().kept ^= 1 << v;
    sendChangeMessage();
}

void Lab::varySteps (bool wholeSong, float amount)
{
    auto& rng = juce::Random::getSystemRandom();
    const int from = variant();
    std::vector<int> list;
    int foundations = 0, all = 0;
    for (int t = 0; t < kTracks; ++t)
    {
        const auto& tr = project.tracks[(size_t) t];
        if (! tr.c || (! wholeSong && t != selected))
            continue;
        ++all;
        if (isFoundation (project, *tr.c))
            ++foundations;
        else if (! (wholeSong && tr.locked))
            list.push_back (t);
    }
    if (all == 0)
    {
        say (U8 ("Rien à varier : tire d'abord un morceau."));
        return;
    }
    if (list.empty())
    {
        say (foundations ? U8 ("Le kick techno est le socle du morceau : VARIER le laisse tel quel.")
                         : U8 ("Toutes les pistes sont verrouillées."));
        return;
    }
    remember ("varier" + String (juce::Time::getMillisecondCounter()));
    int made = 0;
    for (int t : list)
    {
        auto& tr = project.tracks[(size_t) t];
        auto& c = *tr.c;
        const auto choices = lockChoices (c, from);
        const auto source = c.patterns[(size_t) from];
        const auto views = blocksOf (c);
        for (int v = 0; v < kVariants; ++v)
        {
            if (v == from || (tr.kept >> v & 1))
                continue;
            // meme son que la variante de depart, puis son propre motif
            for (auto& b : views)
                if (b.id >= kRxBlock && b.id < kFirstInst)
                    for (int k = 0; k < (int) b.params.size(); ++k)
                        if (rxVaries (c, b.id, k))
                            proteon::setParam (c, { b.id, k }, getParam (c, { b.id, k }, from), v);
            c.patterns[(size_t) v] = vary (source, v == 0 ? from : v, amount, choices, ! c.driven, rng);
            project.touchPattern (t, v);
            requested[(size_t) t] |= (juce::uint8) (1 << v);
            ++made;
        }
    }
    if (live)
        liveDirty = true;
    say (made == 0 ? U8 ("Toutes les variantes sont verrouillées.")
                   : String (made) + U8 (" variantes faites depuis ")
                         + String::charToString ((juce::juce_wchar) kVariantNames[from])
                         + (foundations && wholeSong ? U8 (", kick laissé tel quel.") : String (".")));
    publishPlan();
    sendChangeMessage();
}

void Lab::generateSteps (int id, Target touched)
{
    auto* c = current();
    if (! c)
        return;
    if (! c->driven && id != genLocks && id != genLuck && id != genClearLocks)
    {
        say (U8 ("Ce son est tenu par son module d'origine : il n'a pas de notes, seulement des locks."));
        return;
    }
    const auto blocks = blocksOf (*c);
    const auto* info = paramInfo (blocks, touched);
    LockChoice lock;
    if (info && lockable (*info, touched))
        lock = { touched, info->toNorm (get (touched)) };
    else
        info = nullptr;
    remember ("generer" + String (juce::Time::getMillisecondCounter()));
    auto p = c->patterns[(size_t) variant()];
    const auto text = generate (p, id, info ? &lock : nullptr, juce::Random::getSystemRandom());
    setPattern (p);
    say (text);
    sendChangeMessage();
}

void Lab::forget (Construction& c, int block)
{
    for (auto& p : c.patterns)
    {
        for (auto& s : p.steps)
            for (int k = s.locks; --k >= 0;)
                if (s.lock[(size_t) k].t.block == block)
                    s.removeLock (s.lock[(size_t) k].t);
        if (p.lfo.dest.block == block)
            p.lfo.dest = {};
    }
    for (auto& m : c.macros)
        m.targets.erase (
            std::remove_if (m.targets.begin(), m.targets.end(), [block] (auto& x) { return x.t.block == block; }),
            m.targets.end());
    c.lanes.erase (
        std::remove_if (c.lanes.begin(), c.lanes.end(), [block] (auto& l) { return l.target.block == block; }),
        c.lanes.end());
}

void Lab::setRecording (bool on)
{
    if (on && ! (current() && current()->driven))
    {
        say (U8 ("Choisis d'abord une piste qui joue des notes."));
        return;
    }
    AudioCore::Played x;
    while (core.popPlayed (x))
    {
    }
    recHeld.clear();
    core.recording = on;
    if (on)
    {
        remember ("rec" + String (juce::Time::getMillisecondCounter()));
        if (core.wanted[(size_t) selected] < 0)
            core.wanted[(size_t) selected] = variant();
        setDirect (true);
        if (! core.playing)
            play (true);
        say (U8 ("LIVE REC : joue sur ton clavier MIDI, les notes se posent sur les pas."));
    }
    else
        setDirect (false);
}

void Lab::drainPlayed()
{
    AudioCore::Played x;
    while (core.popPlayed (x))
    {
        auto* c = current();
        if (! c || ! c->driven)
            continue;
        auto p = c->patterns[(size_t) variant()];
        const double speed = speedFactor (p.speed), at = x.pos16 * speed;
        if (x.on)
        {
            const int k = (int) (((juce::int64) std::llround (at)) % p.length);
            auto& s = p.steps[(size_t) k];
            s.on = true;
            s.note = x.note;
            s.vel = juce::jlimit (1, 127, juce::roundToInt (x.vel * 127));
            s.len = 1;
            s.gate = 100;
            s.micro = 0;
            s.retrig = 1;
            s.cond = 0;
            s.prob = 100;
            s.slide = false;
            recHeld[x.note] = { k, at };
        }
        else if (const auto it = recHeld.find (x.note); it != recHeld.end())
        {
            auto& s = p.steps[(size_t) it->second.first];
            if (s.on && s.note == x.note)
                s.len = juce::jlimit (1, p.length, (int) std::lround (at - it->second.second));
            recHeld.erase (it);
        }
        else
            continue;
        setPattern (p);
        sendChangeMessage();
    }
}

void Lab::copyVariant (int from, int to)
{
    auto* c = current();
    if (! c || from == to)
        return;
    remember ("copie");
    c->patterns[(size_t) to] = c->patterns[(size_t) from];
    for (auto& b : blocksOf (*c))
        if (b.id >= kRxBlock && b.id < kFirstInst)
            for (int k = 0; k < (int) b.params.size(); ++k)
                proteon::setParam (*c, { b.id, k }, getParam (*c, { b.id, k }, from), to);
    project.touchPattern (selected, to);
    sendChangeMessage();
}
} // namespace proteon
