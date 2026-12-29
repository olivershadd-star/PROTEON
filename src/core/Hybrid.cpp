#include "Hybrid.h"
#include "Variation.h"
#include "Blocks.h"
#include "../engines/ModularBridge.h"

namespace proteon
{
namespace
{
struct RackDef
{
    const char* name;
    juce::StringArray types;
};

const std::vector<RackDef>& racks()
{
    static const std::vector<RackDef> r { { "Usine", { "rx.SHAPER", "rx.FILTER" } },
        { "Tôle", { "rx.RINGMOD", "rx.TILTEQ", "rx.COMP" } }, { "Cave", { "rx.CRUSH", "rx.SPRING" } },
        { "Dub sale", { "rx.DIST", "rx.DUBDELAY" } }, { "Orbite", { "rx.PHASER", "rx.DELAY", "rx.WIDENER" } },
        { "Marteau", { "rx.DIST", "rx.MORPHEQ", "rx.COMP" } }, { "Corde raide", { "rx.STRINGRES", "rx.WIDENER" } },
        { "Fantôme", { "rx.FREQSHIFT", "rx.REVERB2" } }, { "Turbine", { "rx.FLANGER", "rx.TREMOLO" } },
        { "Brouillard", { "rx.CHORUS", "rx.REVERB" } } };
    return r;
}

float roll (juce::Random& r, float lo, float hi)
{
    return lo + (hi - lo) * r.nextFloat();
}

// Fait bouger les reglages autour de leur valeur de depart ; les retours restent sous controle
void vary (ModuleInst& m, juce::Random& r, float spread, float mixLo, float mixHi)
{
    const auto* info = findInfo (m.type);
    if (! info)
        return;
    for (size_t i = 0; i < info->params.size(); ++i)
    {
        const auto& p = info->params[i];
        if (p.hidden || p.rebuild)
            continue;
        const auto n = p.name.toLowerCase();
        if (n.startsWith ("sortie") || n == "niveau" || n.contains ("output"))
            continue;
        if (n == U8 ("mélange") || n == "mix")
        {
            m.p[i] = p.fromNorm (p.toNorm (roll (r, mixLo, mixHi) * (p.max - p.min) + p.min));
            continue;
        }
        if (! p.choices.isEmpty())
        {
            if (r.nextFloat() < 0.45f)
                m.p[i] = p.snap (p.min + (float) r.nextInt (p.choices.size()) * std::max (1.0f, p.step));
            continue;
        }
        if (i >= 8 && r.nextFloat() < 0.6f)
            continue;
        float x = p.toNorm (p.def) + (r.nextFloat() - 0.5f) * spread;
        m.p[i] = p.fromNorm (x);
        if (n.contains ("feedback") || n.contains ("retour") || n.contains ("fdbk"))
            m.p[i] = juce::jlimit (-0.7f, 0.7f, m.p[i]);
    }
}

struct Pool
{
    juce::StringArray types;
    float lo, hi, spread;
};

Pool poolOf (const String& role)
{
    if (role == "KICK")
        return { { "modular.saturation", "modular.waveshaper", "modular.power", "modular.tape", "modular.slew",
                     "modular.filter" },
            0.1f, 0.45f, 0.4f };
    if (role == "BASS")
        return { { "modular.saturation", "modular.waveshaper", "modular.power", "modular.tape", "modular.slew",
                     "modular.filter", "modular.chorus", "modular.crusher", "modular.semi" },
            0.2f, 0.7f, 0.5f };
    if (role == "SNARE" || role == "CLAP" || role == "HAT" || role == "CYMBAL")
        return { { "modular.saturation", "modular.crusher", "modular.ring", "modular.comb", "modular.waveshaper",
                     "modular.slew", "modular.power", "modular.tape", "modular.filter", "modular.treemonster",
                     "modular.shifter", "modular.fxrack" },
            0.12f, 0.5f, 0.5f };
    if (role == "PERC" || role == "FX")
        return { { "modular.resonator", "modular.ring", "modular.comb", "modular.combulator", "modular.crusher",
                     "modular.shifter", "modular.waveshaper", "modular.treemonster", "modular.delay",
                     "modular.granular", "modular.tape", "modular.lpg", "modular.fxrack", "modular.freeze" },
            0.25f, 0.8f, 0.6f };
    if (role == "LEAD" || role == "CHORD")
        return { { "modular.filter", "modular.delay", "modular.chorus", "modular.phaser", "modular.shifter",
                     "modular.waveshaper", "modular.granular", "modular.comb", "modular.tape", "modular.rotary",
                     "modular.semi", "modular.fxrack", "modular.fm" },
            0.2f, 0.65f, 0.55f };
    return { { "modular.granular", "modular.freeze", "modular.shifter", "modular.resonator", "modular.phaser",
                 "modular.rotary", "modular.combulator", "modular.delay", "modular.tape", "modular.comb",
                 "modular.chorus", "modular.slew", "modular.fxrack", "modular.filter", "modular.treemonster" },
        0.3f, 0.85f, 0.65f };
}

juce::StringArray zcrFamilies (const String& role, bool dirty)
{
    if (role == "BASS")
        return { "DARK BASS", "FM DARK" };
    if (role == "LEAD")
        return dirty ? juce::StringArray { "DIST LEAD", "FM DARK", "INDUS" } : juce::StringArray { "FM DARK" };
    if (role == "PAD" || role == "CHORD" || role == "ATMOS")
        return { "ATMOS", "ORGANIC" };
    if (role == "DRONE")
        return { "DRONE", "ORGANIC" };
    return dirty ? juce::StringArray { "METAL", "INDUS" } : juce::StringArray { "METAL" };
}

void swapSource (Construction& c, juce::Random& r, float dirt)
{
    const bool perc = c.role == "PERC" || c.role == "FX";
    if (r.nextFloat() < 0.6f)
    {
        initSource (c, SourceKind::Zcr);
        c.source = SourceKind::Zcr;
        const auto fam = zcrFamilies (c.role, dirt >= 1 || (dirt > 0 && r.nextFloat() < dirt));
        juce::Array<int> ok;
        for (int i = 0; i < zcrCount(); ++i)
            if (fam.contains (zcrPresetCategory (i)))
                ok.add (i);
        c.zcr[zpPreset] = (float) ok[r.nextInt (ok.size())];
        c.sheet.notes.add ("Source MODULAR : ZCR, preset " + zcrPresetName ((int) c.zcr[zpPreset])
                           + U8 (" (à la place de la voix RX)."));
        return;
    }
    initSource (c, SourceKind::Oscillators);
    c.source = SourceKind::Oscillators;
    static const int percTypes[] = { 3, 7, 12, 13, 6 }, tonal[] = { 1, 2, 3, 4, 6, 8, 9, 10, 11, 12, 14 };
    auto pick = [&] { return perc ? percTypes[r.nextInt (5)] : tonal[r.nextInt (11)]; };
    setOscType (c.osc, 0, pick());
    setOscType (c.osc, 1, pick());
    const auto infos = oscInfos (c.osc);
    for (int s = 0; s < 2; ++s)
        for (int k = 0; k < 16; ++k)
        {
            const auto i = (size_t) (kOscCommon + s * 16 + k);
            const auto& p = infos[i];
            if (! p.choices.isEmpty())
            {
                if (r.nextFloat() < 0.4f)
                    c.osc[i] = p.min + (float) r.nextInt (p.choices.size());
            }
            else if (r.nextFloat() < 0.6f)
                c.osc[i] = p.fromNorm (p.toNorm (p.def) + (r.nextFloat() - 0.5f) * 0.6f);
        }
    c.osc[opLevelB] = r.nextFloat() < 0.6f ? roll (r, -18, -6) : -60.0f;
    c.osc[opSub] = c.role == "BASS" ? roll (r, -14, -5) : -60.0f;
    c.osc[opFine] = roll (r, 0, 14);
    c.osc[opFm] = r.nextFloat() < 0.3f ? roll (r, 0.02f, 0.4f) : 0.0f;
    const bool longSound = c.role == "PAD" || c.role == "ATMOS" || c.role == "DRONE";
    c.osc[opAttack] = longSound ? roll (r, 0.1f, 1.2f) : 0.003f;
    c.osc[opDecay] = perc ? roll (r, 0.05f, 0.35f) : roll (r, 0.1f, 0.8f);
    c.osc[opSustain] = perc ? 0.0f : (longSound ? 0.85f : roll (r, 0.2f, 0.8f));
    c.osc[opRelease] = longSound ? roll (r, 0.5f, 2.5f) : roll (r, 0.05f, 0.4f);
    c.osc[opLife] = roll (r, 0, 6);
    c.sheet.notes.add ("Source MODULAR : oscillateurs " + infos[0].text (c.osc[0]) + " / " + infos[1].text (c.osc[1])
                       + U8 (" (à la place de la voix RX)."));
}
} // namespace

void initSource (Construction& c, SourceKind k)
{
    if (k == SourceKind::Oscillators && c.osc.empty())
    {
        c.osc = defaultsOf (oscInfos ({ 1, 1 }));
        setOscType (c.osc, 0, 1);
        setOscType (c.osc, 1, 1);
    }
    if (k == SourceKind::Zcr && c.zcr.empty())
        c.zcr = defaultsOf (zcrInfos());
    if (k == SourceKind::Wave && c.wave.empty())
        c.wave = defaultsOf (waveInfos());
    if (k != SourceKind::Rx && ! c.driven)
    {
        // un son tenu par un module RX n'avait pas de notes : une note longue prend le relais
        for (auto& p : c.patterns)
        {
            p = {};
            p.length = 16;
            auto& s = p.steps[0];
            s.on = true;
            s.note = 36;
            s.len = 16;
            s.vel = 100;
        }
        c.driven = true;
        c.sheet.notes.addIfNotAlreadyThere (U8 ("Une note tenue a été ajoutée : la voix d'origine n'en avait pas."));
    }
}

void linkMacros (Construction& c)
{
    static const juce::StringArray words[] = { { "grains", "drive", "pousser", "intens", U8 ("quantité"), "feedback",
                                                   "retour", "niveau" },
        { "coupure", U8 ("fréquence"), "frequence", "filtre", "position", "timbre", "forme", "couleur", "morph" },
        { "taille", "temps", U8 ("déclin"), "declin", "relach", U8 ("relâch"), "largeur", "size", "decay" },
        { U8 ("mélange"), "mix" }, { U8 ("résonance"), "resonance", "q" }, { "vitesse", "rate", "speed", "lfo" },
        { U8 ("écart"), "stereo", U8 ("désaccord"), "profondeur", "depth" } };
    static const char* const found7[] = { "RÉSONANCE", "VITESSE", "ÉCART" }; // les quatre premiers gardent leur nom
    const auto blocks = blocksOf (c, false);
    std::vector<Target> used;
    for (int m = 0; m < 7; ++m)
    {
        if (! c.macros[(size_t) m].targets.empty())
            continue;
        Target found;
        // les ajouts de la chaine d'abord, puis la voix
        for (int pass = 0; pass < 2 && found.block < 0; ++pass)
            for (auto& w : words[m])
            {
                for (auto& b : blocks)
                {
                    if (b.id == kOutBlock || b.title == "SORTIE RX" || (b.id >= kFirstInst) != (pass == 0))
                        continue;
                    for (int k : b.face)
                    {
                        const auto& p = b.params[(size_t) k];
                        const Target t { b.id, k };
                        if (found.block < 0 && p.choices.isEmpty() && ! p.rebuild && p.name.toLowerCase().contains (w)
                            && std::find (used.begin(), used.end(), t) == used.end())
                            found = t;
                    }
                }
                if (found.block >= 0)
                    break;
            }
        if (found.block < 0)
            continue;
        used.push_back (found);
        if (m >= 4)
            c.macros[(size_t) m].name = U8 (found7[m - 4]);
        const float n = paramInfo (blocks, found)->toNorm (getParam (c, found, 0));
        c.macros[(size_t) m].targets.push_back (
            { found, n, n < 0.55f ? std::min (1.0f, n + 0.45f) : std::max (0.0f, n - 0.45f) });
    }
}

juce::StringArray rackNames()
{
    juce::StringArray a;
    for (auto& r : racks())
        a.add (U8 (r.name));
    return a;
}

ModuleInst makeNamedRack (Project& p, int i)
{
    const auto& r = racks()[(size_t) juce::jlimit (0, (int) racks().size() - 1, i)];
    return makeRack (p, r.types, U8 (r.name));
}

// Ce qui salit volontairement le son : saturations, reducteurs, ring mod, usure
static bool isDirty (const String& type)
{
    static const juce::StringArray dirty { "modular.saturation", "modular.waveshaper", "modular.power", "modular.tape",
        "modular.slew", "modular.crusher", "modular.ring", "modular.treemonster", "modular.fxrack", "rx.SHAPER",
        "rx.RINGMOD", "rx.CRUSH", "rx.DIST" };
    return dirty.contains (type);
}

static juce::StringArray clean (juce::StringArray types)
{
    for (int i = types.size(); --i >= 0;)
        if (isDirty (types[i]))
            types.remove (i);
    return types;
}

static int pickRack (juce::Random& r, float dirt)
{
    const int any = r.nextInt ((int) racks().size());
    if (dirt >= 1 || clean (racks()[(size_t) any].types) == racks()[(size_t) any].types || r.nextFloat() < dirt)
        return any;
    std::vector<int> calm;
    for (int i = 0; i < (int) racks().size(); ++i)
        if (clean (racks()[(size_t) i].types) == racks()[(size_t) i].types)
            calm.push_back (i);
    return calm[(size_t) r.nextInt ((int) calm.size())];
}

void hybridize (Project& p, int t, const HybridOptions& o, juce::uint32 seed)
{
    auto& tr = p.tracks[(size_t) t];
    if (! tr.c)
        return;
    auto& c = *tr.c;
    juce::Random r ((juce::int64) seed * 2654435761LL + t * 7919);
    // socle : le kick techno de la recette ne se tire jamais autrement
    if (isFoundation (p, c))
        return;
    static const juce::StringArray swappable { "BASS", "LEAD", "PAD", "CHORD", "ATMOS", "DRONE", "PERC", "FX" };
    if (swappable.contains (c.role) && r.nextFloat() < o.sources)
        swapSource (c, r, o.dirt);
    const auto pool = poolOf (c.role);
    int count = 0;
    for (int k = 0; k < 3; ++k)
        if (r.nextFloat() < o.modules * (k == 0 ? 1.3f : 0.7f))
            ++count;
    juce::StringArray used;
    for (int k = 0; k < count; ++k)
    {
        auto type = pool.types[r.nextInt (pool.types.size())];
        if (o.dirt < 1 && isDirty (type) && r.nextFloat() >= o.dirt)
        {
            const auto calm = clean (pool.types);
            type = calm[r.nextInt (calm.size())];
        }
        if (used.contains (type))
            continue;
        used.add (type);
        auto m = makeInst (p, type);
        vary (m, r, pool.spread, pool.lo, pool.hi);
        c.sheet.notes.add (U8 ("Ajout MODULAR : ") + m.name + ".");
        c.chain.push_back (std::move (m));
    }
    if (r.nextFloat() < o.racks)
    {
        auto rack = makeNamedRack (p, pickRack (r, o.dirt));
        for (auto& k : rack.kids)
            vary (k, r, 0.35f, 0.15f, 0.55f);
        c.sheet.notes.add ("Ajout sous-rack RX : " + rack.name + ".");
        c.chain.insert (c.chain.begin() + r.nextInt ((int) c.chain.size() + 1), std::move (rack));
    }
}
} // namespace proteon
