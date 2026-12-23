// PROTEON - ANKS Labs
// Le seul fichier qui connait le code de MODULAR 1.16.8 : modules du rack, sources et lecteur Kinetakt.
#include <juce_audio_basics/juce_audio_basics.h>
#include "ModularBridge.h"
#include "Sequence.h"

#include "Engine.h"            // MODULAR
#include "KinetaktSequence.h"  // MODULAR
#include "MasterDynamics.h"    // MODULAR
#include "../third_party/modular/third_party/rmc/Engine/ToneEngine.h"
#include "../third_party/modular/third_party/rmc/ZcrPresets.h"

namespace proteon
{
namespace
{
using anks::RackParameters;
using anks::RackField;

struct FieldRef { int table = 0, index = 0; };   // 0 = rackFields, 1 = lightFields, 2 = lifeFields, 3 = FX Rack
struct TypeDef { int type; const char *key, *name, *category, *help; };

// Les 29 types de MODULAR. Ceux qui ne traitent pas le son dans une chaine restent visibles, non inserables.
const TypeDef kTypes[] = {
    { Module::Resonator, "resonator", "Double corps", "Résonance", "Deux corps résonants accordés sur la note" },
    { Module::Filter, "filter", "Filtre / EQ", "Filtre", "Filtre multimode ou égaliseur quatre bandes" },
    { Module::Saturation, "saturation", "Saturation", "Distorsion", "Trois distorsions avec biais et asymétrie" },
    { Module::Granular, "granular", "Granulaire", "Texture", "Nuage de grains pris dans le son" },
    { Module::Delay, "delay", "Delay", "Espace", "Delay stéréo avec saturation dans la boucle" },
    { Module::Chorus, "chorus", "Chorus", "Modulation", "Chorus stéréo" },
    { Module::FrequencyShifter, "shifter", "Décalage de fréquence", "Modulation", "Décale toutes les fréquences : métal, dérive" },
    { Module::SpectralFreeze, "freeze", "Freeze spectral", "Texture", "Fige le spectre du son" },
    { Module::SemiModular, "semi", "Semi-modulaire", "Filtre", "Filtre, enveloppe, LFO et deux patchs" },
    { Module::RingMod, "ring", "Ring mod", "Modulation", "Modulation en anneau" },
    { Module::BitCrusher, "crusher", "Bitcrusher", "Distorsion", "Réduction de bits et d'échantillonnage" },
    { Module::Phaser, "phaser", "Phaser", "Modulation", "Phaser stéréo" },
    { Module::Comb, "comb", "Peigne", "Résonance", "Filtre en peigne accordé" },
    { Module::Fm, "fm", "FM", "Modulation", "Le son entrant module une porteuse accordée" },
    { Module::Wavetable, "wavetable", "Wavetable", "Modulation", "Table d'onde modulée par le son entrant" },
    { Module::SurgeWaveshaper, "waveshaper", "Surge Waveshaper", "Distorsion", "Huit formes de distorsion de Surge" },
    { Module::SurgeTreemonster, "treemonster", "Surge Treemonster", "Modulation", "Ring mod qui suit la hauteur du son" },
    { Module::SurgeRotary, "rotary", "Surge Rotary", "Modulation", "Cabine tournante" },
    { Module::SurgeCombulator, "combulator", "Surge Combulator", "Résonance", "Trois peignes accordés" },
    { Module::LowPassGate, "lpg", "Low-pass gate", "Filtre", "Volume et timbre liés, façon Buchla" },
    { Module::SlewTexture, "slew", "Texture slew", "Texture", "Limite la pente du son : usure, grain" },
    { Module::PowerMemory, "power", "Saturation à mémoire", "Distorsion", "Saturation dont la réserve s'épuise" },
    { Module::EnvelopeFollower, "follower", "Suiveur assignable", "Contrôle", "Agit sur le module suivant de MODULAR" },
    { Module::FxRack, "fxrack", "FX Rack", "Espace", "Deux effets Airwindows enchaînés" },
    { Module::Drift, "drift", "Dérive", "Contrôle", "Fait vivre les réglages : remplacé ici par Vie dans la source" },
    { Module::Tape, "tape", "Bande magnétique", "Couleur", "Saturation douce, pleurage, souffle" },
    { Module::Kick, "kick", "Kick", "Source", "Corps de kick posé sous le son à chaque note" },
    { Module::Control1, "control1", "Contrôle 1", "Contrôle", "Écran de réglages du châssis de MODULAR" },
    { Module::Control2, "control2", "Contrôle 2", "Contrôle", "Écran de réglages du châssis de MODULAR" },
};
bool insertable (int t)
{
    return t != Module::EnvelopeFollower && t != Module::Drift && t != Module::Control1 && t != Module::Control2;
}

bool shows (int type, const RackField& f)
{
    const String key (f.id);
    if (key == "on" || key == "link") return false;
    if (key == "dsp_v2") return false;   // PROTEON utilise toujours le moteur recent
    if (type == Module::FxRack || type == Module::Tape || type == Module::Kick || anks::isLight (type))
        return key == "mix" || key == "level";
    if (f.group == 0) return true;
    switch (type)
    {
        case Module::SurgeWaveshaper:  return f.group == 116;
        case Module::SurgeTreemonster: return f.group == 117 || key == "sg_low" || key == "sg_high";
        case Module::SurgeRotary:      return f.group == 118 || key == "sg_drive";
        case Module::SurgeCombulator:  return f.group == 119;
        case Module::Fm:        return key.startsWith ("gen_") || key.startsWith ("fm_input_");
        case Module::Wavetable: return key.startsWith ("wt_") || key == "gen_tune" || key == "gen_index";
        case Module::Resonator: return f.group == 1 || f.group == 10 || f.group == 11;
        case Module::Filter:    return f.group == 2 || f.group == 12;
        case Module::Saturation: return f.group == 3 || f.group == 30;
        case Module::Delay:     return f.group == 5 || f.group == 30 || key == "input_hp";
        case Module::RingMod:   if (key == "fx_frequency") return true; break;
        case Module::Phaser:    if (f.group == 100 || f.group == 112 || key == "rate" || key == "depth") return true; break;
        case Module::Comb:      if (f.group == 100) return true; break;
        default: break;
    }
    if (f.group == 100 + type) return true;
    if (type < Module::RingMod && f.group == type) return true;
    if (f.group == 114)
    {
        if (key == "color") return type == Module::FrequencyShifter || type == Module::SpectralFreeze || type == Module::RingMod || type == Module::BitCrusher || type == Module::Comb;
        if (key == "fine_hz" || key.startsWith ("motion")) return type == Module::FrequencyShifter || type == Module::RingMod || type == Module::Comb;
    }
    return false;
}

juce::StringArray choicesOf (const String& id)
{
    if (id == "filter_mode") return { "Passe-bas", "Passe-haut", "Passe-bande", "Coupe-bande", "EQ 4 bandes" };
    if (id == "disto_mode") return { "Douce", "Dure", "Repli" };
    if (id == "lfo_shape") return { "Sinus", "Triangle" };
    if (id == "ring_shape") return { "Sinus", "Triangle", U8 ("Carré") };
    if (id == "grain_mode") return { "Classique", "Live", "Nuage", "Sync" };
    if (id == "grain_window") return { "Douce", "Percussive", "Large" };
    if (id == "sg_shape") return { "Forme 1", "Forme 2", "Forme 3", "Forme 4", "Forme 5", "Forme 6", "Forme 7", "Forme 8" };
    if (id == "sm_patch1_source" || id == "sm_patch2_source") return { "Aucune", "LFO", "Enveloppe", "Suivi" };
    if (id == "sm_patch1_dest" || id == "sm_patch2_dest") return { "Filtre", "Volume" };
    if (id == "tp_speed") return { "Lente", "Moyenne", "Rapide", "Studio" };
    return {};
}

ParamInfo infoOf (const RackField& f)
{
    ParamInfo p;
    p.name = f.label;
    if (p.name == "Melange") p.name = U8 ("Mélange");
    p.min = f.min; p.max = f.max; p.def = f.initial;
    p.step = f.step >= 1.0f ? f.step : 0.0f;
    p.skew = f.skew;
    p.choices = choicesOf (f.id);
    for (auto* u : { " Hz", " dB", " ms", " s" })
        if (p.name.endsWith (u)) { p.unit = String (u).trim(); p.name = p.name.dropLastCharacters ((int) std::strlen (u)); break; }
    return p;
}

struct Layout { ModuleInfo info; int type = 0; std::vector<FieldRef> refs; };

const std::vector<Layout>& layouts()
{
    static const std::vector<Layout> all = []
    {
        std::vector<Layout> v;
        for (auto& t : kTypes)
        {
            Layout L;
            L.type = t.type;
            L.info.type = "modular." + String (t.key);
            L.info.name = U8 (t.name);
            L.info.category = U8 (t.category);
            L.info.help = U8 (t.help);
            L.info.origin = Origin::Modular;
            L.info.insertable = insertable (t.type);
            auto add = [&] (int table, int index, const RackField& f)
            {
                for (auto& r : L.refs) if (r.table == table && r.index == index) return;
                L.refs.push_back ({ table, index });
                auto p = infoOf (f);
                if (t.type == Module::Granular && String (f.id) == "grain_mode") p.def = 2;
                L.info.params.push_back (p);
            };
            if (t.type == Module::FxRack)
            {
                for (int s = 0; s < 2; ++s)
                {
                    ParamInfo k;
                    k.name = "Effet " + String (s + 1);
                    k.max = 8; k.step = 1; k.def = s == 0 ? 6.0f : 7.0f;
                    for (auto* n : anks::fxNames) k.choices.add (n);
                    L.info.params.push_back (k);
                    L.refs.push_back ({ 3, s * 10 });
                    for (int i = 0; i < 3; ++i)
                    {
                        ParamInfo a;
                        a.name = "Effet " + String (s + 1) + (i == 0 ? " A" : (i == 1 ? " B" : " C"));
                        a.def = 0.4f;
                        L.info.params.push_back (a);
                        L.refs.push_back ({ 3, s * 10 + 1 + i });
                    }
                }
                add (0, 1, anks::rackFields[1]); add (0, 2, anks::rackFields[2]);
            }
            else
            {
                // les 8 commandes principales choisies par MODULAR d'abord, puis tout le reste
                RackParameters rp;
                rp.type = t.type; rp.modernDsp = true; rp.grainMode = 2; rp.inputConnected = true;
                if (insertable (t.type))
                    for (auto& target : anks::mainTargets (rp))
                    {
                        if (! target.field) continue;
                        for (size_t i = 0; i < anks::rackFields.size(); ++i) if (target.field == &anks::rackFields[i]) add (0, (int) i, *target.field);
                        for (size_t i = 0; i < anks::lightFields.size(); ++i) if (target.field == &anks::lightFields[i]) add (1, (int) i, *target.field);
                        for (size_t i = 0; i < anks::lifeFields.size(); ++i) if (target.field == &anks::lifeFields[i]) add (2, (int) i, *target.field);
                    }
                for (size_t i = 0; i < anks::lightFields.size(); ++i) if (anks::lightFields[i].group == t.type) add (1, (int) i, anks::lightFields[i]);
                for (size_t i = 0; i < anks::lifeFields.size(); ++i) if (anks::lifeFields[i].group == t.type) add (2, (int) i, anks::lifeFields[i]);
                for (size_t i = 0; i < anks::rackFields.size(); ++i) if (shows (t.type, anks::rackFields[i])) add (0, (int) i, anks::rackFields[i]);
            }
            v.push_back (std::move (L));
        }
        return v;
    }();
    return all;
}
const Layout* layoutOf (const String& type)
{
    for (auto& l : layouts()) if (l.info.type == type) return &l;
    return nullptr;
}

class RackAdapter final : public AudioModule
{
public:
    RackAdapter (const Layout& l, const std::vector<float>& p) : layout (l)
    {
        for (size_t i = 0; i < raw.size(); ++i) raw[i] = anks::rackFields[i].initial;
        for (size_t i = 0; i < l.refs.size(); ++i) write ((int) i, i < p.size() ? p[i] : l.info.params[i].def);
        rebuild();
    }
    void prepare (double s) override
    {
        sr = s;
        dsp.prepare (s);
        if (layout.type == Module::FxRack) dsp.prepareFx (s);
        dsp.reset();
        first = true;
    }
    void setParam (int i, float v) override { write (i, v); dirty = true; }
    void setOn (bool b) override { rp.on = b; dirty = true; }
    int latency() const override { return anks::nativeLatency (rp) + anks::surgeLatency (rp.type); }
    void process (float* l, float* r, int n, const BlockCtx& c) override
    {
        if (dirty) { const bool on = rp.on; rebuild(); rp.on = on; dirty = false; }
        dsp.configure (rp, c.noteHz, c.bpm, c.pos16 * 0.25, first, true);
        first = false;
        dsp.setGate (c.gate);
        dsp.setSourceEnvelope (c.gate ? c.velocity : 0.0);
        dsp.setStrike (c.strike ? c.velocity : lastStrike);
        if (c.strike) lastStrike = c.velocity;
        bool bad = false;
        for (int i = 0; i < n; ++i)
        {
            auto y = dsp.next ({ l[i], r[i] });
            if (! std::isfinite (y.left) || ! std::isfinite (y.right)) { bad = true; y = {}; }
            l[i] = (float) y.left;
            r[i] = (float) y.right;
        }
        if (bad) { dsp.reset(); first = true; }
    }
private:
    void write (int i, float v)
    {
        if (i < 0 || i >= (int) layout.refs.size()) return;
        const auto ref = layout.refs[(size_t) i];
        v = juce::jlimit (layout.info.params[(size_t) i].min, layout.info.params[(size_t) i].max, v);
        if (ref.table == 0) raw[(size_t) ref.index] = v;
        else if (ref.table == 1) light[ref.index] = v;
        else if (ref.table == 2) life[ref.index] = v;
        else fxValues[(size_t) ref.index] = v;
    }
    void rebuild()
    {
        RackParameters p;
        p.type = layout.type;
        auto v = [this] (size_t n) { return raw[n]; };
#include "ModularMapping.inc"
        p.modernDsp = true;
        p.light = light;
        p.life = life;
        for (int s = 0; s < 2; ++s)
        {
            p.fx.kind[(size_t) s] = (int) std::lround (fxValues[(size_t) s * 10]);
            for (int k = 0; k < 3; ++k) p.fx.value[(size_t) s][(size_t) k] = fxValues[(size_t) (s * 10 + 1 + k)];
        }
        p.inputConnected = true;
        rp = p;
    }
    const Layout& layout;
    std::array<float, 143> raw {};
    std::array<float, 20> fxValues {};
    anks::LightParameters light;
    anks::LifeParameters life;
    RackParameters rp;
    anks::StereoRackModule dsp;
    double sr = 48000, lastStrike = 0.8;
    bool dirty = true, first = true;
};

ParamInfo makeInfo (const char* name, float lo, float hi, float def, float step = 0, float skew = 1, const char* unit = "", juce::StringArray ch = {})
{
    ParamInfo p;
    p.name = U8 (name); p.min = lo; p.max = hi; p.def = def; p.step = step; p.skew = skew; p.unit = unit; p.choices = std::move (ch);
    return p;
}
} // namespace

void registerModularCatalog (std::vector<ModuleInfo>& v)
{
    for (auto& l : layouts()) v.push_back (l.info);
}
std::unique_ptr<AudioModule> createModularModule (const String& type, const std::vector<float>& p)
{
    const auto* l = layoutOf (type);
    if (! l || ! l->info.insertable) return nullptr;
    return std::make_unique<RackAdapter> (*l, p);
}

// ====================================================================== oscillateurs A / B
std::vector<float> defaultsOf (const std::vector<ParamInfo>& infos)
{
    std::vector<float> v;
    for (auto& i : infos) v.push_back (i.def);
    return v;
}

std::vector<ParamInfo> oscInfos (const std::vector<float>& values)
{
    juce::StringArray types;
    for (auto& t : anks::oscTypes) types.add (U8 (t.name));
    std::vector<ParamInfo> v {
        makeInfo ("Type A", 0, 14, 1, 1, 1, "", types), makeInfo ("Type B", 0, 14, 1, 1, 1, "", types),
        makeInfo ("Niveau A", -60, 0, -6, 0, 2, "dB"), makeInfo ("Niveau B", -60, 0, -60, 0, 2, "dB"),
        makeInfo ("Octave A", -3, 3, 0, 1), makeInfo ("Octave B", -3, 3, 0, 1),
        makeInfo ("Épaisseur A-B", 0, 50, 0, 0, 1, "ct"), makeInfo ("Sous-oscillateur", -60, 0, -60, 0, 2, "dB"),
        makeInfo ("Bruit", -60, 0, -60, 0, 2, "dB"), makeInfo ("Sync B sur A", 0, 1, 0),
        makeInfo ("FM de B vers A", 0, 1, 0, 0, 0.5f), makeInfo ("Anneau A x B", -60, 0, -60, 0, 2, "dB"),
        makeInfo ("Attaque", 0, 4, 0.004f, 0, 0.3f, "s"), makeInfo ("Déclin", 0.005f, 8, 0.3f, 0, 0.3f, "s"),
        makeInfo ("Maintien", 0, 1, 0.7f), makeInfo ("Relâchement", 0.01f, 8, 0.2f, 0, 0.3f, "s"),
        makeInfo ("Glisse", 0, 2, 0, 0, 0.4f, "s"), makeInfo ("Vie", 0, 25, 0, 0, 0.5f, "ct"),
        makeInfo ("Vie vitesse", 1, 60, 12, 0, 0.4f, "s"), makeInfo ("Gain", -24, 12, 0, 0, 1, "dB") };
    jassert ((int) v.size() == kOscCommon);
    for (int slot = 0; slot < 2; ++slot)
    {
        const int type = values.size() > (size_t) slot ? (int) std::lround (values[(size_t) slot]) : 1;
        const auto* knobs = anks::oscKnobs (anks::oscTypeOf (type));
        for (int k = 0; k < 16; ++k)
        {
            if (! knobs) { v.push_back (makeInfo ("-", 0, 1, 0)); continue; }
            const auto& o = (*knobs)[(size_t) k];
            ParamInfo p;
            p.name = String (slot == 0 ? "A " : "B ") + U8 (o.label);
            p.min = o.min; p.max = o.max; p.def = o.initial; p.step = o.step >= 1 ? o.step : 0; p.skew = o.skew;
            if (o.names) for (int c = 0; c <= (int) (o.max - o.min); ++c) p.choices.add (U8 (o.names[c]));
            if (o.unit == anks::OscUnit::Hz) p.unit = "Hz";
            if (o.unit == anks::OscUnit::Seconds) p.unit = "s";
            if (o.unit == anks::OscUnit::Cents) p.unit = "ct";
            v.push_back (p);
        }
    }
    return v;
}
void setOscType (std::vector<float>& values, int slot, int type)
{
    values.resize ((size_t) kOscCommon + 32, 0.0f);
    values[(size_t) slot] = (float) type;
    const auto d = anks::oscDefaults (anks::oscTypeOf (type));
    for (int k = 0; k < 16; ++k) values[(size_t) (kOscCommon + slot * 16 + k)] = (float) d[(size_t) k];
}

int zcrCount() { return mcr7::zcrPresetCount; }
String zcrPresetName (int i) { return mcr7::zcrName (i); }
String zcrPresetCategory (int i) { return mcr7::zcrCategory (i); }
const std::vector<ParamInfo>& zcrInfos()
{
    static const std::vector<ParamInfo> v = []
    {
        juce::StringArray names;
        for (int i = 0; i < mcr7::zcrPresetCount; ++i) names.add (zcrPresetName (i));
        return std::vector<ParamInfo> { makeInfo ("Preset ZCR", 0, (float) mcr7::zcrPresetCount - 1, 0, 1, 1, "", names),
                                        makeInfo ("Accord", -24, 24, 0, 1, 1, "dt"), makeInfo ("Gain", -24, 12, 0, 0, 1, "dB") };
    }();
    return v;
}
const std::vector<ParamInfo>& waveInfos()
{
    static const std::vector<ParamInfo> v { makeInfo ("Début", 0, 1, 0), makeInfo ("Fin", 0, 1, 1), makeInfo ("Note d'origine", 0, 127, 48, 1),
        makeInfo ("Accord", -24, 24, 0, 0, 1, "dt"), makeInfo ("Boucle", 0, 1, 0, 1), makeInfo ("À l'envers", 0, 1, 0, 1),
        makeInfo ("Attaque", 0, 4, 0, 0, 0.3f, "s"), makeInfo ("Relâchement", 0.01f, 8, 0.15f, 0, 0.3f, "s"), makeInfo ("Gain", -24, 12, 0, 0, 1, "dB") };
    return v;
}

struct ModularSource::Impl
{
    SourceKind kind;
    double sr;
    std::vector<float> v;
    std::unique_ptr<anks::Voice> voice;
    anks::Parameters params;
    anks::Sample sample;
    mcr7::ToneEngine tone;
    mcr7::Track track;
    int loadedPreset = -1, note = -1;
    double bpm = 0, gain = 1, startedNote = 48;
    bool dirty = true;
    juce::uint64 serial = 0;
    float lastL = 0, lastR = 0, tailL = 0, tailR = 0, tailCoef = 0;

    void read()
    {
        auto get = [this] (int i) { return (double) (i < (int) v.size() ? v[(size_t) i] : 0.0f); };
        params.rack.enabled = true;
        params.rack.customChain = true;
        for (auto& m : params.rack.modules) m.type = Module::Empty;
        params.preparedTail = 0.02;
        params.polyphony = 1;
        auto& c = params.chassis;
        if (kind == SourceKind::Oscillators)
        {
            params.morphSource = true;
            c[anks::osc_layout] = 1;
            for (int s = 0; s < 2; ++s)
            {
                c[size_t (s == 0 ? anks::oa_type : anks::ob_type)] = get (s);
                for (int k = 0; k < 16; ++k) params.oscKnobs[(size_t) s][(size_t) k] = get (kOscCommon + s * 16 + k);
            }
            c[anks::oa_level] = get (opLevelA);  c[anks::ob_level] = get (opLevelB);
            c[anks::oa_octave] = get (opOctA);   c[anks::ob_octave] = get (opOctB);
            c[anks::osc_thick] = get (opFine);   c[anks::sub_level] = get (opSub);
            c[anks::sub_shape] = 0;              c[anks::noise_level] = get (opNoise);
            c[anks::sync_amount] = get (opSync); c[anks::fm_amount] = get (opFm);
            c[anks::ring_level] = get (opRing);
            params.attack = get (opAttack);      c[anks::env_decay] = get (opDecay);
            c[anks::env_sustain] = get (opSustain); params.release = get (opRelease);
            c[anks::glide] = get (opGlide);
            c[anks::life_on] = get (opLife) > 0.01 ? 1 : 0;
            c[anks::ls_drift] = get (opLife);    c[anks::ls_speed] = get (opLifeSpeed);
            c[anks::lr_amount] = 0;
            gain = juce::Decibels::decibelsToGain (get (opGain));
        }
        else if (kind == SourceKind::Wave)
        {
            params.useSample = params.waveChosen = params.stereoSource = true;
            c[anks::wv_start] = get (0);
            c[anks::wv_end] = std::max (get (0) + 0.001, get (1));
            params.root = get (2);
            c[anks::wv_tune] = get (3);
            params.loop = get (4) > 0.5;
            c[anks::wv_reverse] = get (5);
            params.attack = get (6);
            c[anks::env_sustain] = 1;
            params.release = get (7);
            gain = juce::Decibels::decibelsToGain (get (8));
        }
        else gain = juce::Decibels::decibelsToGain (get (zpGain));
    }
    void updateTone (double tempo)
    {
        const int p = juce::jlimit (0, zcrCount() - 1, (int) std::lround (v[zpPreset]));
        if (p != loadedPreset) mcr7::loadZcrTone (track.tone, p);
        if (p != loadedPreset || tempo != bpm) { tone.update (track, tempo); loadedPreset = p; bpm = tempo; }
    }
};

ModularSource::ModularSource (const Construction& c, double sr) : impl (std::make_unique<Impl>())
{
    auto& s = *impl;
    s.kind = c.source;
    s.sr = sr;
    s.tailCoef = (float) std::exp (-1.0 / (0.003 * sr));
    s.v = c.source == SourceKind::Zcr ? c.zcr : (c.source == SourceKind::Wave ? c.wave : c.osc);
    if (c.source == SourceKind::Zcr)
    {
        s.v.resize (zcrInfos().size(), 0.0f);
        mcr7::dsp::WavetableBank::get();
        s.tone.prepare (sr, 4);
        s.tone.seedRandom (9157);
        s.updateTone (120);
    }
    else
    {
        if (c.source == SourceKind::Wave) s.v.resize (waveInfos().size(), 0.0f);
        s.voice = std::make_unique<anks::Voice>();
        s.voice->prepare (sr);
        if (c.source == SourceKind::Wave && c.waveAudio && c.waveAudio->getNumSamples() > 0)
        {
            auto& a = *c.waveAudio;
            const int n = a.getNumSamples();
            s.sample.rate = c.waveRate;
            s.sample.left.assign (a.getReadPointer (0), a.getReadPointer (0) + n);
            const float* r = a.getReadPointer (a.getNumChannels() > 1 ? 1 : 0);
            s.sample.right.assign (r, r + n);
            s.sample.mono.resize ((size_t) n);
            for (int i = 0; i < n; ++i) s.sample.mono[(size_t) i] = 0.5f * (s.sample.left[(size_t) i] + s.sample.right[(size_t) i]);
        }
    }
    s.read();
}
ModularSource::~ModularSource() = default;
void ModularSource::setParam (int i, float value)
{
    if (i >= 0 && i < (int) impl->v.size()) { impl->v[(size_t) i] = value; impl->dirty = true; }
}
bool ModularSource::sounding() const { return impl->voice ? impl->voice->active : ! impl->tone.isSilent(); }

void ModularSource::note (const NoteEv& e)
{
    auto& s = *impl;
    if (s.dirty) { s.read(); s.dirty = false; }
    if (s.kind == SourceKind::Zcr)
    {
        const int n = juce::jlimit (0, 127, e.note + (int) std::lround (s.v[zpTune]));
        if (e.on)
        {
            if (s.note >= 0 && s.note != n) s.tone.noteOff (s.note);
            s.tone.noteOn (n, juce::jlimit (1, 127, (int) (e.vel * 127)));
            s.note = n;
        }
        else if (n == s.note) { s.tone.noteOff (n); s.note = -1; }
        return;
    }
    if (e.on)
    {
        if (e.legato && s.voice->active && s.voice->held) s.voice->pitch (e.note - s.startedNote);
        else
        {
            s.tailL += s.lastL; s.tailR += s.lastR;   // court fondu de la note remplacee
            s.voice->glideFrom = s.note >= 0 ? s.note : -1;
            s.voice->start (e.note, 1, e.vel, ++s.serial, s.params, s.sample.mono.empty() ? nullptr : &s.sample, 0);
            s.voice->apply (s.params);
            s.startedNote = e.note;
        }
        s.note = e.note;
    }
    else if (e.note == s.note) s.voice->release();
}
void ModularSource::process (float* l, float* r, int n, double bpm)
{
    auto& s = *impl;
    if (s.kind == SourceKind::Zcr)
    {
        if (s.dirty) { s.read(); s.dirty = false; }
        s.updateTone (bpm);
        std::fill (l, l + n, 0.0f);
        std::fill (r, r + n, 0.0f);
        s.tone.render (l, r, 0, n);
        for (int i = 0; i < n; ++i) { l[i] *= (float) s.gain; r[i] *= (float) s.gain; }
        return;
    }
    s.params.rack.bpm = bpm;
    if (s.dirty) { s.read(); s.dirty = false; if (s.voice->active) s.voice->apply (s.params); }
    for (int i = 0; i < n; ++i)
    {
        const auto y = s.voice->nextStereo();
        s.lastL = (float) (y.left * s.gain);
        s.lastR = (float) (y.right * s.gain);
        l[i] = s.lastL + s.tailL;
        r[i] = s.lastR + s.tailR;
        s.tailL *= s.tailCoef;
        s.tailR *= s.tailCoef;
    }
}

struct MasterFx::Impl { anks::performance::MasterDynamics dsp; float red = 0; };
MasterFx::MasterFx() : impl (std::make_unique<Impl>()) {}
MasterFx::~MasterFx() = default;
void MasterFx::prepare (double sr) { impl->dsp.prepare (sr, {}); }
float MasterFx::reductionDb() const { return impl->red; }
void MasterFx::process (float* l, float* r, int n, bool limiter)
{
    anks::performance::MasterSettings s;
    s.limiter = limiter;
    impl->dsp.beginBlock (s);
    for (int i = 0; i < n; ++i) { const auto y = impl->dsp.next ({ l[i], r[i] }); l[i] = (float) y.left; r[i] = (float) y.right; }
    impl->red = (float) impl->dsp.limiterReduction();
}

// ====================================================================== sequenceur Kinetakt
double speedFactor (int speed) { return lab::trigSpeedFactor (speed); }
juce::StringArray conditionNames()
{
    juce::StringArray a;
    for (int i = 0; i < lab::trigConditionCount(); ++i) a.add (U8 (lab::trigConditionName (i).c_str()));
    return a;
}

struct SequencePlayer::Impl
{
    static constexpr int T = anks::kinetakt::synthTrack;
    anks::kinetakt::Project project;
    anks::kinetakt::Player player;
    Pattern pattern;
    double expected = -1;
    bool wasPlaying = false;
    int heldNote = -1, heldOrigin = -1;
    double offAt = 1e18;           // fin de note avancee par la porte, en doubles-croches
    bool slideHold = false;        // la note glisse vers la suivante : sa fin attend

    void seek (double pos16, double sr, double bpm)
    {
        player.reset();
        // le lecteur d'origine part toujours de zero : on l'avance en silence jusqu'a la position voulue
        const double cycle = pattern.lengthIn16() * 8;
        const double from = pos16 - std::floor (pos16 / cycle) * cycle;
        const double perSample = bpm / (15.0 * sr);
        juce::int64 left = (juce::int64) std::floor (from / perSample);
        const int chunk = std::max (1, (int) (8.0 / perSample));
        int none = 0;
        auto sink = [&none] (const anks::kinetakt::Event&) { ++none; };
        while (left > 0) { const int k = (int) std::min<juce::int64> (left, chunk); player.process (project, k, sr, bpm, true, 48, sink); left -= k; }
    }
};

double Pattern::lengthIn16() const { return juce::jlimit (1, kMaxSteps, length) / speedFactor (speed); }

SequencePlayer::SequencePlayer() : impl (std::make_unique<Impl>()) { impl->project.enabled = true; setPattern ({}); }
SequencePlayer::~SequencePlayer() = default;
void SequencePlayer::reset() { impl->player.reset(); impl->expected = -1; impl->heldNote = -1; impl->offAt = 1e18; impl->slideHold = false; impl->wasPlaying = false; }

void SequencePlayer::setPattern (const Pattern& p)
{
    auto& s = *impl;
    const bool restart = p.length != s.pattern.length || p.speed != s.pattern.speed || p.swing != s.pattern.swing;
    s.pattern = p;
    auto& pat = s.project.patterns[0];
    pat.swing = juce::jlimit (50, 80, p.swing);
    auto& tr = pat.tracks[(size_t) Impl::T];
    tr.type = lab::TrigTrackType::Midi;
    tr.length = (uint8_t) juce::jlimit (1, kMaxSteps, p.length);
    tr.speed = (uint8_t) juce::jlimit (0, 4, p.speed);
    for (size_t i = 0; i < p.steps.size(); ++i)
    {
        const auto& a = p.steps[i];
        auto& b = tr.steps[i];
        b.trig = a.on;
        b.note = (int8_t) juce::jlimit (0, 127, a.note);
        b.velocity = (uint8_t) juce::jlimit (1, 127, a.vel);
        b.length = (uint8_t) juce::jlimit (1, 64, a.len);
        b.probability = (uint8_t) juce::jlimit (0, 100, a.prob * p.prob / 100);
        b.condition = (uint8_t) a.cond;
        b.micro = (int8_t) juce::jlimit (-23, 23, a.micro);
        b.retrig = (uint8_t) juce::jlimit (1, 8, a.retrig);
    }
    if (restart) s.expected = -1;
}

int SequencePlayer::process (double pos16, int n, double sr, double bpm, bool playing, NoteEv* out, int maxOut)
{
    auto& s = *impl;
    int count = 0;
    auto emit = [&] (int offset, int note, float vel, bool on, bool legato)
    {
        if (count < maxOut) out[count++] = { juce::jlimit (0, n - 1, offset), note, vel, on, legato };
    };
    auto release = [&] (int offset)
    {
        if (s.heldNote >= 0) emit (offset, s.heldNote, 0, false, false);
        s.heldNote = -1; s.heldOrigin = -1; s.offAt = 1e18; s.slideHold = false;
    };
    if (! playing)
    {
        if (s.wasPlaying) { release (0); s.player.reset(); s.expected = -1; }
        s.wasPlaying = false;
        return count;
    }
    s.wasPlaying = true;
    const double perSample = bpm / (15.0 * sr);
    if (s.expected < 0 || std::abs (pos16 - s.expected) > 0.02) { release (0); s.seek (pos16, sr, bpm); }
    s.expected = pos16 + n * perSample;

    const double unit = 1.0 / speedFactor (s.pattern.speed);   // un pas, en doubles-croches
    auto due = [&] (int upTo)
    {
        if (s.offAt < pos16 + upTo * perSample) release ((int) ((s.offAt - pos16) / perSample));
    };
    s.player.process (s.project, n, sr, bpm, true, 48, [&] (const anks::kinetakt::Event& e)
    {
        using anks::kinetakt::Kind;
        if (e.kind == Kind::On && e.track == Impl::T)
        {
            due (e.offset);
            const double at = pos16 + e.offset * perSample;
            const double local = at / unit;
            int idx = (int) std::floor (local + 1e-3);
            const int len = juce::jlimit (1, kMaxSteps, s.pattern.length);
            auto wrap = [len] (int i) { return ((i % len) + len) % len; };
            // un pas avance (micro negatif) commence juste avant sa case
            const auto& nextStep = s.pattern.steps[(size_t) wrap (idx + 1)];
            if (nextStep.on && nextStep.micro < 0 && std::abs (local - (idx + 1 + nextStep.micro / 24.0)) < 0.03) ++idx;
            const auto& st = s.pattern.steps[(size_t) wrap (idx)];
            const bool legato = s.slideHold && s.heldNote >= 0;
            const int old = s.heldNote;
            if (! legato) release (e.offset);
            emit (e.offset, e.note, e.velocity / 127.0f, true, legato);
            if (legato && old >= 0 && old != e.note) emit (e.offset, old, 0, false, false);
            s.heldNote = e.note;
            s.heldOrigin = e.origin;
            s.slideHold = st.slide;
            const double gate = juce::jlimit (0.05, 1.0, st.gate * s.pattern.gate / 10000.0);
            const double length = st.retrig > 1 ? unit / st.retrig * 0.75 : st.len * unit;
            s.offAt = st.slide ? at + (st.len + 1) * unit : at + length * gate - 0.02 * unit;
        }
        else if (e.kind == Kind::Stop) release (e.offset);
    });
    due (n);
    return count;
}
} // namespace proteon
