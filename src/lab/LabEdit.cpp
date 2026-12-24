// PROTEON - ANKS Labs
// Les editions du son : reglages, modules, sources, macros, automations.
#include "Lab.h"

namespace proteon
{
void Lab::select (int t)
{
    if (t == selected)
        return;
    latched = false;
    core.recording = false;
    stopLive();
    selected = t;
    sendChangeMessage();
}

void Lab::selectVariant (int v)
{
    track().variant = v;
    if (live)
        liveDirty = true;
    sendChangeMessage();
}

void Lab::set (Target t, float v, bool rebuild)
{
    if (! current())
        return;
    const bool first = ! live;
    proteon::setParam (*current(), t, v, variant());
    if (t.block == kOutBlock)
    {
        track().autoTrim = false; // regle a la main : le calcul n'y touchera plus
        syncMix();
        return;
    }
    const bool type = t.block == kOscBlock && (t.param == opTypeA || t.param == opTypeB);
    edited (rebuild || type);
    if (! first && ! rebuild && ! type)
        core.liveParam (t, v);
}

void Lab::addModule (const String& type)
{
    if (! current())
        return;
    if (current()->chain.size() >= 10)
    {
        say (U8 ("10 modules dans la chaîne : retire-en un d'abord."));
        return;
    }
    remember ("module+");
    current()->chain.push_back (makeInst (project, type));
    edited (true);
}

void Lab::addRack (int i)
{
    if (! current())
        return;
    if (current()->chain.size() >= 10)
    {
        say (U8 ("10 modules dans la chaîne : retire-en un d'abord."));
        return;
    }
    remember ("module+");
    current()->chain.push_back (makeNamedRack (project, i));
    edited (true);
}

void Lab::removeModule (int id)
{
    if (! current())
        return;
    remember ("module-");
    if (const auto* m = current()->find (id))
    {
        for (auto& k : m->kids)
            forget (*current(), k.id);
        forget (*current(), id);
    }
    auto& ch = current()->chain;
    ch.erase (std::remove_if (ch.begin(), ch.end(), [id] (auto& m) { return m.id == id; }), ch.end());
    for (auto& m : ch)
        if (m.type == "rack" && m.kids.size() > 1)
            for (size_t k = 0; k < m.kids.size(); ++k)
                if (m.kids[k].id == id)
                {
                    m.kids.erase (m.kids.begin() + (long) k);
                    std::vector<std::pair<int, int>> f;
                    for (auto& x : m.face)
                        if (x.first != (int) k)
                            f.emplace_back (x.first > (int) k ? x.first - 1 : x.first, x.second);
                    m.face = f;
                    break;
                }
    edited (true);
}

void Lab::moveModule (int id, int d)
{
    if (! current())
        return;
    auto shift = [&] (std::vector<ModuleInst>& v, bool rack, ModuleInst* owner)
    {
        for (int i = 0; i < (int) v.size(); ++i)
            if (v[(size_t) i].id == id)
            {
                const int to = juce::jlimit (0, (int) v.size() - 1, i + d);
                if (to == i)
                    return true;
                remember ("ordre");
                std::swap (v[(size_t) i], v[(size_t) to]);
                if (rack)
                    for (auto& f : owner->face)
                        f.first = f.first == i ? to : (f.first == to ? i : f.first);
                edited (true);
                return true;
            }
        return false;
    };
    if (shift (current()->chain, false, nullptr))
        return;
    for (auto& m : current()->chain)
        if (shift (m.kids, true, &m))
            return;
}

void Lab::setOn (int id, bool on)
{
    if (auto* m = current() ? current()->find (id) : nullptr)
    {
        remember ("actif");
        m->on = on;
        edited (true);
    }
}

void Lab::setSource (SourceKind k)
{
    auto* c = current();
    if (! c || c->source == k)
        return;
    if (k == SourceKind::Rx && ! c->rx)
    {
        say (U8 ("Cette construction n'a pas de voix RANDOMIZER X."));
        return;
    }
    remember ("source");
    initSource (*c, k);
    c->source = k;
    track().autoTrim = true;
    edited (true);
}

void Lab::loadWaveAudio (Construction& c)
{
    if (c.waveFile.isEmpty())
        return;
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (juce::File (c.waveFile)));
    if (! r)
    {
        say (U8 ("Son introuvable : ") + juce::File (c.waveFile).getFileName()
             + U8 (". Recharge-le depuis la case Source."));
        return;
    }
    const int n = (int) std::min<juce::int64> (r->lengthInSamples, (juce::int64) (r->sampleRate * 60));
    c.waveAudio = std::make_shared<juce::AudioBuffer<float>> ((int) std::min (2u, r->numChannels), n);
    r->read (c.waveAudio.get(), 0, n, 0, true, true);
    c.waveRate = r->sampleRate;
}

void Lab::loadWave (const juce::File& f)
{
    auto* c = current();
    if (! c)
        return;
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
    if (! c)
        return;
    std::sort (pts.begin(), pts.end(), [] (auto a, auto b) { return a.x < b.x; });
    auto it = std::find_if (c->lanes.begin(), c->lanes.end(), [t] (auto& l) { return l.target == t; });
    if (pts.empty())
    {
        if (it != c->lanes.end())
            c->lanes.erase (it);
    }
    else if (it != c->lanes.end())
        it->points = std::move (pts);
    else
        c->lanes.push_back ({ t, std::move (pts) });
    edited (true);
}

void Lab::assignMacro (int m, Target t)
{
    auto* c = current();
    if (! c || t.block == kMacroBlock || t.block == kOutBlock)
        return;
    remember ("macro");
    auto& v = c->macros[(size_t) m].targets;
    v.erase (std::remove_if (v.begin(), v.end(), [t] (auto& x) { return x.t == t; }), v.end());
    // de la valeur actuelle jusqu'au bout de la course
    const auto blocks = blocksOf (*c);
    const auto* i = paramInfo (blocks, t);
    v.push_back ({ t, i ? i->toNorm (get (t)) : 0.0f, 1.0f });
    if (i)
        say ("Macro " + String (m + 1) + " > " + i->name);
    edited (true);
}

void Lab::clearMacro (int m)
{
    if (auto* c = current())
    {
        remember ("macro");
        c->macros[(size_t) m].targets.clear();
        c->macros[(size_t) m].value = 0;
        edited (true);
    }
}

void Lab::copySoundTo (int t)
{
    if (! current() || t == selected)
        return;
    remember ("copie");
    Track n = track();
    n.part = -1;
    n.locked = false;
    n.assets = {};
    n.fills = {};
    n.transitions.clear();
    n.revision = nextRevision();
    project.tracks[(size_t) t] = std::move (n);
    replaced();
}
} // namespace proteon
