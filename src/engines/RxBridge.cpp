// PROTEON - ANKS Labs
// Le seul fichier qui connait le code de RANDOMIZER X 0.2.1.
#include "RxBridge.h"
#include <StylesData.h>
#include <mutex>

#include "../../third_party/randomizer-x/Source/Core/Generator.h"
#include "../../third_party/randomizer-x/Source/Core/Engine.h"
#include "../../third_party/randomizer-x/Source/Core/Song.h"
#include "../../third_party/randomizer-x/Source/Engines/Engines.h"

namespace proteon
{
static_assert (kBlock == rr::kBlock);

struct RxSong
{
    rr::Model model;
};

struct RxPatch
{
    rr::Model model; // partie 0 = ce son ; suivantes = seulement le rythme des pistes liees
    std::vector<int> helperTracks;
};

RxPatchPtr::RxPatchPtr (const RxPatchPtr& o) : p (o.p ? std::make_shared<RxPatch> (*o.p) : nullptr) {}

RxPatchPtr& RxPatchPtr::operator= (const RxPatchPtr& o)
{
    if (this != &o)
        p = o.p ? std::make_shared<RxPatch> (*o.p) : nullptr;
    return *this;
}

namespace
{
void ensureEngines()
{
    static std::once_flag once;
    std::call_once (once, [] { rr::engines::registerAll(); });
}

const std::vector<rr::Recipe>& recipes()
{
    static const std::vector<rr::Recipe> all = []
    {
        ensureEngines();
        std::vector<rr::Recipe> v;
        for (int i = 0; i < StylesData::namedResourceListSize; ++i)
        {
            int size = 0;
            const char* data = StylesData::getNamedResource (StylesData::namedResourceList[i], size);
            std::string err;
            rr::Recipe r;
            r.j = rr::Json::parse (std::string (data, (size_t) size), &err);
            if (! err.empty() || ! r.j.isObject())
            {
                jassertfalse;
                continue;
            }
            if (rr::isFragment (r.j))
                rr::fragmentStore().push_back (r);
            else
                v.push_back (r);
        }
        static const juce::StringArray order { "TECHNO", "ELECTRO", "INDUS", "HARDCORE", "IDM / AMBIENT" };
        auto rank = [] (const rr::Recipe& r)
        {
            const int i = order.indexOf (String (r.family()));
            return i < 0 ? 99 : i;
        };
        std::stable_sort (v.begin(), v.end(),
            [&] (auto& a, auto& b) { return rank (a) != rank (b) ? rank (a) < rank (b) : a.name() < b.name(); });
        return v;
    }();
    return all;
}

const rr::Recipe& recipeOf (const String& id)
{
    for (auto& r : recipes())
        if (String (r.id()) == id)
            return r;
    return recipes().front();
}

String french (const char* raw, const char* label)
{
    if (label)
        return U8 (label);
    static const std::map<String, const char*> t { { "CUTOFF", "Coupure" }, { "RES", "Résonance" },
        { "DECAY", "Déclin" }, { "ATTACK", "Attaque" }, { "RELEASE", "Relâchement" }, { "SUSTAIN", "Maintien" },
        { "DRIVE", "Drive" }, { "MIX", "Mélange" }, { "TONE", "Timbre" }, { "TUNE", "Accord" }, { "LEVEL", "Niveau" },
        { "SHAPE", "Forme" }, { "RATE", "Vitesse" }, { "DEPTH", "Profondeur" }, { "FDBK", "Retour" },
        { "FEEDBACK", "Retour" }, { "TIME", "Temps" }, { "SIZE", "Taille" }, { "WIDTH", "Largeur" },
        { "NOISE", "Bruit" }, { "PITCH", "Hauteur" }, { "OCT", "Octave" }, { "CURVE", "Courbe" }, { "GAIN", "Gain" },
        { "DETUNE", "Désaccord" }, { "MODE", "Mode" }, { "ENV", "Enveloppe" }, { "CVAMT", "Enveloppe > filtre" },
        { "COLOR", "Couleur" }, { "PUNCH", "Punch" }, { "CLICK", "Clic" }, { "SWEEP", "Balayage" },
        { "DAMP", "Amorti" }, { "BITS", "Bits" }, { "MORPH", "Morphologie" }, { "SPREAD", "Écart" },
        { "ACCENT", "Accent" }, { "RATIO", "Rapport" }, { "INDEX", "Intensité FM" }, { "LOWCUT", "Coupe-bas" },
        { "PINGPONG", "Ping-pong" }, { "SUB", "Sub" }, { "GLIDE", "Glisse" }, { "WAVE", "Onde" },
        { "FINE", "Accord fin" } };
    const auto it = t.find (String (raw));
    if (it != t.end())
        return U8 (it->second);
    String s = U8 (raw);
    if (s == s.toUpperCase() && s.length() > 3)
        s = s.substring (0, 1) + s.substring (1).toLowerCase();
    return s;
}

ParamInfo infoOf (const rr::ParamDesc& d)
{
    ParamInfo p;
    p.name = french (d.name, d.label);
    p.min = d.min;
    p.max = d.max;
    p.def = d.def;
    p.unit = U8 (d.unit);
    // les durees, vitesses et frequences de Surge ne sont pas en secondes ni en hertz
    if (d.min < 0 && (p.unit == "s" || (p.unit == "Hz" && d.min >= -8)))
        p.scale = Scale::Doubling;
    else if (d.min < 0 && p.unit == "Hz")
        p.scale = Scale::Semitones;
    for (auto* c : d.choices)
        p.choices.add (U8 (c));
    if (d.steps > 1)
        p.step = (d.max - d.min) / (float) (d.steps - 1);
    else if (! d.choices.empty())
        p.step = 1;
    if (p.step == 0 && rr::logScaled (d))
        p.skew = std::log (0.5f) / std::log ((std::sqrt (d.min * d.max) - d.min) / (d.max - d.min));
    p.hidden = d.hidden;
    p.rebuild = d.rebuild;
    return p;
}

bool stereoIn (const rr::ModuleDesc& d)
{
    return d.in ("L") >= 0 && d.in ("R") >= 0;
}

bool stereoOut (const rr::ModuleDesc& d)
{
    return d.out ("L") >= 0 && d.out ("R") >= 0;
}

const std::vector<ModuleInfo>& rxInfos()
{
    static const std::vector<ModuleInfo> all = []
    {
        ensureEngines();
        std::vector<ModuleInfo> v;
        for (auto& d : rr::catalog())
        {
            ModuleInfo m;
            m.type = "rx." + String (d.type);
            m.name = String (d.type);
            m.category = d.category == "Sequenceurs" ? U8 ("Séquenceur") : U8 (d.category.c_str());
            m.help = U8 (d.help.c_str());
            m.origin = Origin::RandomizerX;
            for (auto& pd : d.params)
                m.params.push_back (infoOf (pd));
            if (d.type == "OUT")
                for (auto* n : { "SENDA", "SENDB", "TRIM" })
                    if (const int k = d.param (n); k >= 0)
                        m.params[(size_t) k].hidden = true;
            m.insertable = (d.category == "Effets" || d.category == "Filtres") && (stereoIn (d) || d.in ("IN") >= 0)
                           && (stereoOut (d) || d.out ("OUT") >= 0) && d.type != "FXR";
            v.push_back (std::move (m));
        }
        return v;
    }();
    return all;
}

rr::Ctx toCtx (const BlockCtx& c)
{
    rr::Ctx x;
    x.sr = c.sr;
    x.bpm = c.bpm;
    x.playing = c.playing;
    x.pos16 = c.pos16;
    x.inc16 = c.playing ? c.bpm / 15.0 / c.sr : 0.0;
    x.liberty = 0.0f;
    static const float zero[rr::kBlock] {};
    x.duck = zero;
    return x;
}

// Une brique RANDOMIZER X utilisee comme traitement de la chaine commune
struct RxFx final : AudioModule
{
    RxFx (const rr::ModuleDesc& desc, std::vector<float> params) : d (desc), p (std::move (params))
    {
        while (p.size() < d.params.size())
            p.push_back (d.params[p.size()].def);
        il = d.in ("L");
        ir = d.in ("R");
        im = d.in ("IN");
        ol = d.out ("L");
        orr = d.out ("R");
        om = d.out ("OUT");
        pitch = d.in ("PITCH");
        gate = d.type == "SEMI" ? d.in ("GATE") : (d.type == "LPG" ? d.in ("CV") : -1);
    }

    void prepare (double s) override
    {
        sr = s;
        rr::ModuleState ms;
        ms.type = d.type;
        for (int side = 0; side < 2; ++side)
        {
            m[side].reset();
            if (side == 1 && (il >= 0 && ir >= 0))
                break; // vraiment stereo : une seule instance
            m[side] = rr::Runtime::makeModule (ms, p, s);
            for (int k : { il, ir, im, pitch, gate })
                if (k >= 0)
                    m[side]->connected[k] = true;
        }
    }

    void setParam (int i, float v) override
    {
        if (i < 0 || i >= (int) p.size())
            return;
        p[(size_t) i] = v;
        for (auto& x : m)
            if (x)
                x->p[(size_t) i] = v;
    }

    void setOn (bool b) override { on = b; }

    void process (float* l, float* r, int n, const BlockCtx& c) override
    {
        const auto ctx = toCtx (c);
        const float target = on ? 1.0f : 0.0f;
        for (int side = 0; side < 2; ++side)
        {
            if (! m[side])
                continue;
            auto& x = *m[side];
            if (il >= 0 && ir >= 0)
            {
                std::copy (l, l + n, x.in[il]);
                std::copy (r, r + n, x.in[ir]);
            }
            else
                std::copy (side == 0 ? l : r, (side == 0 ? l : r) + n, x.in[im]);
            if (pitch >= 0)
                std::fill (x.in[pitch], x.in[pitch] + n,
                    (float) ((69.0 + 12.0 * std::log2 (std::max (20.0, c.noteHz) / 440.0)) / 12.0));
            if (gate >= 0)
                std::fill (x.in[gate], x.in[gate] + n, c.gate ? 1.0f : 0.0f);
            x.process (ctx, n);
        }
        const float* a = ol >= 0 && orr >= 0 ? m[0]->out[ol] : m[0]->out[om];
        const float* b = ol >= 0 && orr >= 0 ? m[0]->out[orr] : (m[1] ? m[1]->out[om] : a);
        bool bad = false;
        for (int i = 0; i < n; ++i)
        {
            wet += 0.004f * (target - wet);
            const float yl = a[i], yr = b[i];
            if (! std::isfinite (yl) || ! std::isfinite (yr))
            {
                bad = true;
                continue;
            }
            l[i] += wet * (yl - l[i]);
            r[i] += wet * (yr - r[i]);
        }
        if (bad)
            for (auto& x : m)
                if (x)
                    x->prepare (sr);
    }

    const rr::ModuleDesc& d;
    std::vector<float> p;
    std::unique_ptr<rr::Module> m[2];
    double sr = 48000;
    int il, ir, im, ol, orr, om, pitch, gate;
    bool on = true;
    float wet = 1;
};
} // namespace

void registerRxCatalog (std::vector<ModuleInfo>& v)
{
    for (auto& m : rxInfos())
        v.push_back (m);
}

std::unique_ptr<AudioModule> createRxModule (const String& type, const std::vector<float>& p)
{
    const auto* info = findInfo (type);
    const auto* d = rr::findModule (type.fromFirstOccurrenceOf ("rx.", false, false).toStdString());
    if (! info || ! d || ! info->insertable)
        return nullptr;
    return std::make_unique<RxFx> (*d, p);
}

std::unique_ptr<AudioModule> createBus (const BusState& b)
{
    ensureEngines();
    const auto* d = rr::findModule (b.type.toStdString());
    if (! d)
        return nullptr;
    return std::make_unique<RxFx> (*d, b.p);
}

const juce::StringArray& roles()
{
    static const juce::StringArray r = []
    {
        juce::StringArray a;
        for (auto* k : rr::kRoles)
            a.add (k);
        return a;
    }();
    return r;
}

const std::vector<StyleInfo>& styles()
{
    static const std::vector<StyleInfo> all = []
    {
        std::vector<StyleInfo> v;
        for (auto& r : recipes())
        {
            StyleInfo s;
            s.id = String (r.id());
            s.name = accented (U8 (r.name().c_str()));
            s.family = U8 (r.family().c_str());
            s.description = U8 (r.description().c_str());
            s.colour = juce::Colour::fromString ("ff" + String (r.colour()).substring (1));
            const auto t = rr::Generator::tempoRange (r);
            s.tempoLo = t.first;
            s.tempoHi = t.second;
            v.push_back (s);
        }
        return v;
    }();
    return all;
}

// ====================================================================== du morceau RX a une construction isolee
namespace
{
std::vector<char> upstream (const rr::Model& m, const std::vector<int>& seeds)
{
    std::vector<char> keep (m.modules.size(), 0);
    std::vector<int> todo;
    for (int s : seeds)
        if (s >= 0 && s < (int) keep.size() && ! keep[(size_t) s])
        {
            keep[(size_t) s] = 1;
            todo.push_back (s);
        }
    while (! todo.empty())
    {
        const int d = todo.back();
        todo.pop_back();
        for (auto& c : m.cables)
            if (c.dst == d && ! keep[(size_t) c.src])
            {
                keep[(size_t) c.src] = 1;
                todo.push_back (c.src);
            }
    }
    return keep;
}

rr::Part partOf (const rr::Model& m, int pi, const std::vector<char>& keep, const std::vector<int>& map, bool main)
{
    const auto& src = m.parts[(size_t) pi];
    rr::Part p = src;
    p.modules.clear();
    p.routes.clear();
    p.blocks.clear();
    p.mute = p.solo = p.midiIn = false;
    for (auto& s : p.slots)
    {
        s.p.clear();
        s.data.clear();
    }
    auto re = [&] (int i) { return i >= 0 && keep[(size_t) i] ? map[(size_t) i] : -1; };
    for (size_t k = 0; k < src.modules.size(); ++k)
    {
        const int mi = src.modules[k];
        if (! keep[(size_t) mi])
            continue;
        p.modules.push_back (map[(size_t) mi]);
        for (size_t s = 0; s < p.slots.size(); ++s)
        {
            const auto& from = src.slots[s];
            p.slots[s].p.push_back (k < from.p.size() ? from.p[k] : m.modules[(size_t) mi].p);
            p.slots[s].data.push_back (k < from.data.size() ? from.data[k] : m.modules[(size_t) mi].data);
        }
    }
    p.noteModule = re (src.noteModule);
    p.outModule = main ? re (src.outModule) : -1;
    p.chordModule = re (src.chordModule);
    if (main)
    {
        // les liaisons gardent leur place : une liaison peut en viser une autre par son numero
        for (auto r : src.routes)
        {
            r.src = re (r.src);
            if (r.dst >= 0)
            {
                r.dst = re (r.dst);
                if (r.dst < 0)
                    r.src = -1;
            }
            p.routes.push_back (r);
        }
    }
    return p;
}

bool drivable (const rr::Model& m, int module)
{
    if (module < 0)
        return false;
    const auto* d = rr::findModule (m.modules[(size_t) module].type);
    return d && (d->out ("GATE") >= 0 || d->out ("TRIG") >= 0);
}

RxPatchPtr isolate (const rr::Model& m, int pi, const std::vector<int>& partTrack)
{
    const auto& main = m.parts[(size_t) pi];
    std::vector<int> helpers;
    auto addHelper = [&] (int h)
    {
        if (h != pi && h >= 0 && m.parts[(size_t) h].noteModule >= 0
            && std::find (helpers.begin(), helpers.end(), h) == helpers.end())
            helpers.push_back (h);
    };
    if (main.role != "KICK")
        for (size_t k = 0; k < m.parts.size(); ++k)
            if (m.parts[k].role == "KICK")
            {
                addHelper ((int) k);
                break;
            }
    for (auto& l : m.links)
        if (l.to == pi)
            addHelper (l.from);

    std::vector<int> seeds = main.modules;
    for (int h : helpers)
        seeds.push_back (m.parts[(size_t) h].noteModule);
    const auto keep = upstream (m, seeds);

    auto out = std::make_shared<RxPatch>();
    auto& s = out->model;
    s.styleId = m.styleId;
    s.styleName = m.styleName;
    s.root = m.root;
    s.scale = m.scale;
    s.tempo = m.tempo;
    s.seed = m.seed;
    s.glue = 0;
    s.autoLevel = false;
    for (auto& b : s.buses)
    {
        b.type.clear();
        b.p.clear();
        b.range.clear();
    } // les bus partages restent dans la console
    std::vector<int> map (m.modules.size(), -1);
    for (size_t i = 0; i < m.modules.size(); ++i)
        if (keep[i])
        {
            map[i] = (int) s.modules.size();
            s.modules.push_back (m.modules[i]);
            auto& p = s.modules.back().part;
            if (p == pi)
                p = 0;
            else
            {
                const auto it = std::find (helpers.begin(), helpers.end(), p);
                p = it == helpers.end() ? -1 : 1 + (int) (it - helpers.begin());
            }
        }
    for (auto c : m.cables)
        if (keep[(size_t) c.src] && keep[(size_t) c.dst])
        {
            c.src = map[(size_t) c.src];
            c.dst = map[(size_t) c.dst];
            s.cables.push_back (c);
        }
    s.clockModule = m.clockModule >= 0 ? map[(size_t) m.clockModule] : -1;
    s.harmonyModule = m.harmonyModule >= 0 ? map[(size_t) m.harmonyModule] : -1;
    s.parts.push_back (partOf (m, pi, keep, map, true));
    for (int h : helpers)
    {
        s.parts.push_back (partOf (m, h, keep, map, false));
        out->helperTracks.push_back (h < (int) partTrack.size() ? partTrack[(size_t) h] : -1);
    }
    for (auto l : m.links)
        if (l.to == pi)
        {
            const auto it = std::find (helpers.begin(), helpers.end(), l.from);
            if (it != helpers.end())
                s.links.push_back ({ 1 + (int) (it - helpers.begin()), 0, l.kind, l.amount });
        }
    for (size_t k = 0; k < s.parts.size(); ++k)
        s.parts[k].midiIn = drivable (s, s.parts[k].noteModule);
    if (const int o = s.parts[0].outModule; o >= 0)
    {
        s.setParam (o, "TRIM", 0);
        const auto* d = rr::findModule ("OUT");
        const int trim = d->param ("TRIM");
        for (size_t k = 0; k < s.parts[0].modules.size(); ++k)
            if (s.parts[0].modules[k] == o)
                for (auto& sl : s.parts[0].slots)
                    if (k < sl.p.size() && trim < (int) sl.p[k].size())
                        sl.p[k][(size_t) trim] = 0;
    }
    RxPatchPtr r;
    r.p = std::move (out);
    return r;
}

// ---------------------------------------------------------------------- lecture des motifs RX
struct Onset
{
    double pos = 0, end = 0;
    int note = 48, vel = 96;
    bool slide = false;
};

// Fait tourner seulement le sequenceur d'origine (tres leger) et releve ce qu'il joue
std::vector<Onset> listen (const rr::Model& m, int slot, double length16)
{
    std::vector<Onset> found;
    const auto& pt = m.parts[0];
    const auto keep = upstream (m, { pt.noteModule });
    constexpr double sr = 12000, bpm = 120, inc = bpm / 15.0 / sr;
    std::vector<std::unique_ptr<rr::Module>> mods (m.modules.size());
    for (size_t i = 0; i < m.modules.size(); ++i)
    {
        if (! keep[i] || (int) i == m.harmonyModule)
            continue; // la transposition est suivie a part
        auto ms = m.modules[i];
        for (size_t k = 0; k < pt.modules.size(); ++k)
            if (pt.modules[k] == (int) i)
            {
                const auto& s = pt.slots[(size_t) slot];
                if (k < s.p.size() && s.p[k].size() == ms.p.size())
                    ms.p = s.p[k];
                if (k < s.data.size() && ! s.data[k].empty())
                    ms.data = s.data[k];
            }
        if (const auto* d = rr::findModule (ms.type))
            for (auto* n : { "ALIVE" })
                if (const int q = d->param (n); q >= 0)
                    ms.p[(size_t) q] = 0;
        if (const auto* d = rr::findModule (ms.type))
            if (const int q = d->param ("CHANCE"); q >= 0)
                ms.p[(size_t) q] = 1;
        mods[i] = rr::Runtime::makeModule (ms, ms.p, sr);
    }
    for (auto& c : m.cables)
        if (mods[(size_t) c.dst] && mods[(size_t) c.src])
            mods[(size_t) c.dst]->connected[c.dstPort] = true;
    auto& seq = *mods[(size_t) pt.noteModule];
    const auto* d = seq.desc;
    const int op = d->out ("PITCH"), og = d->out ("GATE"), ot = d->out ("TRIG"), oa = d->out ("ACC"),
              ov = d->out ("VEL"), os = d->out ("SLIDE");
    const int role = rr::roleIndex (pt.role);
    const int fixed = role >= 0 && rr::kRoleMidiNote[(size_t) role] >= 0 ? rr::kRoleMidiNote[(size_t) role] : 48;
    rr::Ctx ctx;
    ctx.sr = sr;
    ctx.bpm = bpm;
    ctx.playing = true;
    ctx.inc16 = inc;
    ctx.root = m.root;
    ctx.scale = rr::Scale::byIndex (m.scale);
    ctx.liberty = 0;
    static const float zero[rr::kBlock] {};
    ctx.duck = zero;
    bool gateWas = false, trigWas = false;
    const juce::int64 total = (juce::int64) (length16 / inc);
    for (juce::int64 done = 0; done < total; done += rr::kBlock)
    {
        ctx.pos16 = (double) done * inc;
        for (size_t i = 0; i < mods.size(); ++i)
        {
            if (! mods[i])
                continue;
            auto& x = *mods[i];
            for (int k = 0; k < rr::kMaxIn; ++k)
                if (x.connected[k])
                    std::fill (x.in[k], x.in[k] + rr::kBlock, 0.0f);
            for (auto& c : m.cables)
                if (c.dst == (int) i && mods[(size_t) c.src])
                    for (int s = 0; s < rr::kBlock; ++s)
                        x.in[c.dstPort][s] += mods[(size_t) c.src]->out[c.srcPort][s] * c.amt;
            x.process (ctx, rr::kBlock);
        }
        for (int s = 0; s < rr::kBlock; ++s)
        {
            const double pos = ctx.pos16 + s * inc;
            const float t = ot >= 0 ? seq.out[ot][s] : 0.0f;
            const bool trig = t > 0.01f, gate = og >= 0 ? seq.out[og][s] > 0.5f : trig;
            const bool start = ot >= 0 ? (trig && ! trigWas) : (gate && ! gateWas);
            if (! found.empty() && found.back().end < 0 && (start || (! gate && gateWas)))
                found.back().end = pos;
            if (start)
            {
                Onset o;
                o.pos = pos;
                o.end = og >= 0 ? -1 : pos + 0.5;
                o.note = op >= 0 ? juce::jlimit (0, 127, (int) std::lround (seq.out[op][s] * 12.0f)) : fixed;
                if (ov >= 0 && seq.out[ov][s] > 0)
                    o.vel = juce::jlimit (1, 127, (int) (seq.out[ov][s] * 127));
                else if (oa >= 0)
                    o.vel = seq.out[oa][s] > 0.5f ? 122 : 96;
                else
                    o.vel = juce::jlimit (1, 127, (int) (std::min (1.0f, t) * 127));
                found.push_back (o);
            }
            if (os >= 0 && gate && ! found.empty())
                found.back().slide = seq.out[os][s] > 0.5f;
            gateWas = gate;
            trigWas = trig;
        }
    }
    if (! found.empty() && found.back().end < 0)
        found.back().end = length16;
    return found;
}

Pattern toPattern (const std::vector<Onset>& notes, double heard16, juce::StringArray& report)
{
    Pattern best;
    best.length = 16;
    if (notes.empty())
        return best;
    // plus petite periode, en pas entiers
    int period = 0;
    for (int p = 1; p <= 64 && period == 0; ++p)
    {
        bool same = true;
        size_t j = 0;
        for (size_t i = 0; i < notes.size() && same; ++i)
        {
            const double want = notes[i].pos + p;
            if (want > heard16 - 0.5)
                break;
            while (j < notes.size() && notes[j].pos < want - 0.02)
                ++j;
            same = j < notes.size() && std::abs (notes[j].pos - want) < 0.02 && notes[j].note == notes[i].note
                   && std::abs (notes[j].vel - notes[i].vel) < 3;
        }
        // et rien de plus dans les tours suivants
        if (same)
        {
            int first = 0, second = 0;
            for (auto& n : notes)
            {
                if (n.pos < p - 0.02)
                    ++first;
                else if (n.pos < 2 * p - 0.02)
                    ++second;
            }
            same = first == second && first > 0;
        }
        if (same)
            period = p;
    }
    int length = period > 0 ? period : 64;
    while (length < 16)
        length += period;
    if (period == 0)
        report.addIfNotAlreadyThere (U8 ("Motif plus long que 64 pas : les 4 premières mesures sont reprises."));
    best.length = length;
    for (size_t i = 0; i < notes.size(); ++i)
    {
        const auto& n = notes[i];
        if (n.pos >= length - 0.02)
            break;
        const int idx = (int) std::floor (n.pos + 0.02);
        auto& st = best.steps[(size_t) idx];
        if (st.on)
        {
            st.retrig = std::min (8, st.retrig + 1); // roulement dans le pas
            continue;
        }
        st.on = true;
        st.note = n.note;
        st.vel = n.vel;
        st.micro = juce::jlimit (0, 23, (int) std::lround ((n.pos - idx) * 24));
        const double dur = std::max (0.05, n.end - n.pos);
        st.len = juce::jlimit (1, 64, (int) std::ceil (dur - 0.1));
        st.gate = juce::jlimit (5, 100, (int) std::lround (dur / st.len * 100));
        st.slide = n.slide;
    }
    return best;
}

void readPatterns (Construction& c)
{
    auto& m = c.rx.p->model;
    auto& pt = m.parts[0];
    c.driven = pt.midiIn;
    c.transpose.clear();
    c.harmonyBars = 0;
    if (m.harmonyModule >= 0)
    {
        const auto& h = m.modules[(size_t) m.harmonyModule];
        if (h.data.size() >= 2)
            c.harmonyBars = juce::jlimit (0, 16, (int) (h.data[0] * h.data[1]));
        bool follows = false;
        for (auto& cb : m.cables)
            follows |= cb.src == m.harmonyModule && cb.dst == pt.noteModule;
        if (follows && c.harmonyBars > 0)
        {
            auto mod = rr::Runtime::makeModule (h, h.p, 48000);
            rr::Ctx ctx;
            ctx.playing = true;
            ctx.root = m.root;
            ctx.scale = rr::Scale::byIndex (m.scale);
            const int o = mod->desc->out ("TRANS");
            for (int b = 0; b < c.harmonyBars; ++b)
            {
                for (double q : { 0.0, 1.0 })
                {
                    ctx.pos16 = b * 16 + q;
                    mod->process (ctx, rr::kBlock);
                }
                c.transpose.push_back ((int) std::lround (mod->out[o][rr::kBlock - 1] * 12.0f));
            }
        }
    }
    if (! c.driven)
    {
        c.sheet.notes.addIfNotAlreadyThere (U8 ("Son tenu par son module d'origine : pas de notes à éditer."));
        return;
    }
    const auto* d = rr::findModule (m.modules[(size_t) pt.noteModule].type);
    const int alive = d->param ("ALIVE"), chance = d->param ("CHANCE");
    for (int v = 0; v < kVariants; ++v)
    {
        c.patterns[(size_t) v] = toPattern (listen (m, v, 192), 192, c.sheet.notes);
        c.patterns[(size_t) v].seed = (int) ((c.sheet.trackSeed * 31u + (juce::uint32) v * 977u) % 1000000u) + 1;
        for (size_t k = 0; k < pt.modules.size(); ++k)
            if (pt.modules[k] == pt.noteModule && chance >= 0 && k < pt.slots[(size_t) v].p.size())
                c.patterns[(size_t) v].prob =
                    juce::jlimit (0, 100, (int) std::lround (pt.slots[(size_t) v].p[k][(size_t) chance] * 100));
    }
    if (alive >= 0 && m.modules[(size_t) pt.noteModule].p[(size_t) alive] > 0.01f)
        c.sheet.notes.addIfNotAlreadyThere (U8 (
            "Le motif écrit est repris ; les petites retouches improvisées de RANDOMIZER X (Liberté) ne le sont pas."));
}

std::unique_ptr<Construction> makeConstruction (const rr::Model& m, int pi, const std::vector<int>& partTrack)
{
    auto c = std::make_unique<Construction>();
    const auto& pt = m.parts[(size_t) pi];
    c->role = String (pt.role);
    c->source = SourceKind::Rx;
    c->rx = isolate (m, pi, partTrack);
    auto& s = c->sheet;
    s.style = String (m.styleId);
    s.styleName = accented (U8 (m.styleName.c_str()));
    s.variante = U8 (m.variante.c_str());
    s.ouverture = m.ouverture;
    s.seed = m.seed;
    s.trackSeed = pt.seed;
    s.surprise = U8 (pt.surprise.c_str());
    s.description = U8 (pt.desc.c_str());
    readPatterns (*c);
    static const char* const names[4] = { "DENSITÉ", "ÉVOLUTION", "ESPACE", "MIX" };
    for (int i = 0; i < 4; ++i)
        c->macros[(size_t) i].name = U8 (names[i]);
    for (int i = 4; i < kMacros; ++i)
        c->macros[(size_t) i].name = "MACRO " + String (i + 1);
    return c;
}

void fillTrack (Project& p, int t, const rr::Model& m, int pi, const std::vector<int>& partTrack)
{
    Track n;
    n.c = makeConstruction (m, pi, partTrack);
    n.part = pi;
    n.name = roleName (n.c->role);
    if (const int o = m.parts[(size_t) pi].outModule; o >= 0)
    {
        n.sendA = m.getParam (o, "SENDA");
        n.sendB = m.getParam (o, "SENDB");
    }
    p.tracks[(size_t) t] = std::move (n);
}

std::vector<int> trackOfPart (const Project& p, size_t parts)
{
    std::vector<int> v (parts, -1);
    for (int t = 0; t < kTracks; ++t)
        if (const int k = p.tracks[(size_t) t].part; k >= 0 && k < (int) parts)
            v[(size_t) k] = t;
    return v;
}

rr::Recipe tuned (const DrawOptions& o)
{
    rr::Recipe r = recipeOf (o.styleId);
    if (o.openness >= 0)
        r.j.set ("ouverture", (double) o.openness);
    if (o.surprises >= 0)
    {
        auto s = r.j.get ("surprises");
        if (! s.isObject())
            s = rr::Json::object();
        s.set ("max", o.surprises);
        if (o.surprises > 0)
            s.set ("chance", 1.0);
        r.j.set ("surprises", s);
    }
    return r;
}
} // namespace

void drawSong (Project& p, const DrawOptions& o)
{
    const auto recipe = tuned (o);
    rr::Model keep;
    std::vector<std::pair<int, int>> locked; // partie, piste
    if (p.song)
    {
        keep = p.song->model;
        for (auto& pt : keep.parts)
        {
            pt.locked = false;
            pt.notesFixed = false;
        }
        for (int t = 0; t < kTracks; ++t)
        {
            auto& tr = p.tracks[(size_t) t];
            if (tr.locked && tr.part >= 0 && tr.part < (int) keep.parts.size())
            {
                keep.parts[(size_t) tr.part].locked = true;
                locked.emplace_back (tr.part, t);
            }
        }
        std::sort (locked.begin(), locked.end());
    }
    auto m = rr::Generator::random (recipe, o.seed, locked.empty() ? nullptr : &keep);
    p.styleId = o.styleId;
    p.bpm = std::round (m.tempo * 10) / 10;
    p.root = m.root;
    p.scale = m.scale;
    std::vector<int> partTrack (m.parts.size(), -1);
    for (size_t k = 0; k < locked.size() && k < partTrack.size(); ++k)
        partTrack[k] = locked[k].second;
    int next = 0;
    for (size_t k = locked.size(); k < m.parts.size(); ++k)
    {
        while (next < kTracks && p.tracks[(size_t) next].locked)
            ++next;
        if (next < kTracks)
            partTrack[k] = next++;
    }
    for (int t = 0; t < kTracks; ++t)
        if (! p.tracks[(size_t) t].locked)
        {
            p.tracks[(size_t) t] = Track();
        }
        else
            p.tracks[(size_t) t].part = -1;
    for (size_t k = 0; k < m.parts.size(); ++k)
    {
        if (partTrack[k] < 0)
            continue;
        if (k < locked.size())
            p.tracks[(size_t) partTrack[k]].part = (int) k;
        else
            fillTrack (p, partTrack[k], m, (int) k, partTrack);
    }
    for (size_t b = 0; b < 2; ++b)
    {
        p.buses[b].type = String (m.buses[b].type);
        p.buses[b].p = m.buses[b].p;
        p.buses[b].db = m.busDb[b];
    }
    p.links.clear();
    for (auto& l : m.links)
        if (partTrack[(size_t) l.from] >= 0 && partTrack[(size_t) l.to] >= 0)
            p.links.push_back ({ partTrack[(size_t) l.from], partTrack[(size_t) l.to], l.kind, l.amount });
    p.song = std::make_shared<RxSong> (RxSong { std::move (m) });
    structureAuto (p, o.seed);
}

bool redrawTrack (Project& p, int t, const DrawOptions& o)
{
    auto& tr = p.tracks[(size_t) t];
    if (! p.song || tr.part < 0 || tr.part >= (int) p.song->model.parts.size())
        return false;
    auto song = std::make_shared<RxSong> (*p.song);
    auto recipe = tuned (o);
    rr::Generator::rerollTrack (song->model, recipe, tr.part, o.seed);
    const auto map = trackOfPart (p, song->model.parts.size());
    const auto old = tr;
    fillTrack (p, t, song->model, tr.part, map);
    auto& n = p.tracks[(size_t) t];
    n.gainDb = old.gainDb;
    n.pan = old.pan;
    n.mute = old.mute;
    n.solo = old.solo;
    n.blocks = old.blocks;
    n.variant = old.variant;
    p.song = song;
    p.touch (t);
    return true;
}

int addRole (Project& p, const String& role, const DrawOptions& o)
{
    int t = 0;
    while (t < kTracks && p.tracks[(size_t) t].c)
        ++t;
    if (t >= kTracks)
        return -1;
    auto song = p.song ? std::make_shared<RxSong> (*p.song) : std::make_shared<RxSong>();
    auto recipe = tuned (o);
    if (! p.song)
    {
        song->model = rr::Generator::fromRoles (recipe, o.seed, { role.toStdString() });
    }
    else if ((int) song->model.parts.size() >= rr::kMaxTracks)
        return -1;
    const int pi = p.song ? rr::Generator::addTrack (song->model, recipe, role.toStdString(), o.seed) : 0;
    if (pi < 0 || pi >= (int) song->model.parts.size())
        return -1;
    auto map = trackOfPart (p, song->model.parts.size());
    map[(size_t) pi] = t;
    fillTrack (p, t, song->model, pi, map);
    if (! p.song)
    {
        p.bpm = std::round (song->model.tempo * 10) / 10;
        for (size_t b = 0; b < 2; ++b)
        {
            p.buses[b].type = String (song->model.buses[b].type);
            p.buses[b].p = song->model.buses[b].p;
            p.buses[b].db = song->model.busDb[b];
        }
    }
    p.song = song;
    return t;
}

void structureAuto (Project& p, juce::uint32 seed)
{
    rr::Model m;
    std::vector<int> where;
    m.song.length = p.length;
    for (int t = 0; t < kTracks; ++t)
        if (p.tracks[(size_t) t].c)
        {
            rr::Part pt;
            pt.role = p.tracks[(size_t) t].c->role.toStdString();
            m.parts.push_back (pt);
            where.push_back (t);
        }
    rr::SongGen::structureAuto (m, seed, recipeOf (p.styleId).family());
    p.sections.clear();
    for (auto& s : m.song.sections)
        p.sections.push_back ({ s.start, s.len, U8 (s.name.c_str()) });
    p.movement = m.song.movement;
    for (size_t k = 0; k < where.size(); ++k)
    {
        auto& b = p.tracks[(size_t) where[k]].blocks;
        b.clear();
        for (auto& x : m.parts[k].blocks)
            b.push_back ({ x.start, x.len, x.slot, x.transition });
    }
}

juce::File& badDrawsFile()
{
    static juce::File f;
    return f;
}

void loadBadDraws (const juce::File& f)
{
    badDrawsFile() = f;
    auto& b = rr::badStore();
    b.clear();
    if (const auto v = juce::JSON::parse (f); v.isArray())
        for (auto& k : *v.getArray())
            b[k.toString().toStdString()]++;
}

void reportBadDraw (const Project& p)
{
    if (! p.song)
        return;
    const auto& m = p.song->model;
    const std::string pre = m.styleId + "|" + m.variante;
    std::vector<std::string> keys { pre };
    for (auto& pt : m.parts)
        if (! pt.surprise.empty())
            keys.push_back (pre + "|" + pt.surprise);
    for (auto& k : keys)
        rr::badStore()[k]++;
    juce::Array<juce::var> all;
    for (auto& [k, n] : rr::badStore())
        for (int i = 0; i < n; ++i)
            all.add (String (k));
    badDrawsFile().getParentDirectory().createDirectory();
    badDrawsFile().replaceWithText (juce::JSON::toString (juce::var (all)));
}

// ====================================================================== sous-rack RX d'une construction
std::vector<RxBlock> rxBlocks (const Construction& c)
{
    std::vector<RxBlock> v;
    if (! c.rx)
        return v;
    const auto& m = c.rx.p->model;
    auto mods = m.parts[0].modules;
    std::sort (mods.begin(), mods.end());
    for (int i : mods)
    {
        const auto& ms = m.modules[(size_t) i];
        const auto* d = rr::findModule (ms.type);
        if (! d || d->category == "Sequenceurs")
            continue;
        RxBlock b;
        b.id = kRxBlock + i;
        b.type = "rx." + String (ms.type);
        b.name = String (ms.type);
        b.label = U8 (ms.label.c_str()).fromLastOccurrenceOf (U8 ("· "), false, false);
        b.info = findInfo (b.type);
        v.push_back (b);
    }
    return v;
}

static int slotModule (const rr::Model& m, int module)
{
    const auto& l = m.parts[0].modules;
    const auto it = std::find (l.begin(), l.end(), module);
    return it == l.end() ? -1 : (int) (it - l.begin());
}

float rxGet (const Construction& c, int block, int param, int variant)
{
    if (! c.rx)
        return 0;
    const auto& m = c.rx.p->model;
    const int mi = block - kRxBlock;
    if (mi < 0 || mi >= (int) m.modules.size())
        return 0;
    const int k = slotModule (m, mi);
    const auto& s = m.parts[0].slots[(size_t) variant];
    const auto& p = k >= 0 && (size_t) k < s.p.size() ? s.p[(size_t) k] : m.modules[(size_t) mi].p;
    return param >= 0 && param < (int) p.size() ? p[(size_t) param] : 0;
}

void rxSet (Construction& c, int block, int param, float value, int variant)
{
    if (! c.rx)
        return;
    auto& m = c.rx.p->model;
    const int mi = block - kRxBlock;
    if (mi < 0 || mi >= (int) m.modules.size() || param < 0 || param >= (int) m.modules[(size_t) mi].p.size())
        return;
    const auto* d = rr::findModule (m.modules[(size_t) mi].type);
    const int k = slotModule (m, mi);
    const bool varies = d && d->params[(size_t) param].varies;
    m.modules[(size_t) mi].p[(size_t) param] = value;
    for (int s = 0; s < kVariants; ++s)
        if (! varies || s == variant)
            if (auto& sp = m.parts[0].slots[(size_t) s].p; k >= 0 && (size_t) k < sp.size())
                sp[(size_t) k][(size_t) param] = value;
}

bool rxVaries (const Construction& c, int block, int param)
{
    if (! c.rx)
        return false;
    const auto& m = c.rx.p->model;
    const int mi = block - kRxBlock;
    if (mi < 0 || mi >= (int) m.modules.size() || param < 0 || param >= (int) m.modules[(size_t) mi].p.size())
        return false;
    const auto* d = rr::findModule (m.modules[(size_t) mi].type);
    return d && d->params[(size_t) param].varies && slotModule (m, mi) >= 0;
}

std::vector<int> rxHelpers (const Construction& c)
{
    return c.rx ? c.rx.p->helperTracks : std::vector<int> {};
}

String rxToJson (const RxPatchPtr& r)
{
    if (! r)
        return {};
    auto j = rr::Json::object();
    j.set ("model", r.p->model.toJson());
    auto h = rr::Json::array();
    for (int t : r.p->helperTracks)
        h.push (t);
    j.set ("helpers", h);
    return U8 (j.dump().c_str());
}

RxPatchPtr rxFromJson (const String& s)
{
    RxPatchPtr r;
    if (s.isEmpty())
        return r;
    ensureEngines();
    std::string err;
    const auto j = rr::Json::parse (s.toStdString(), &err);
    if (! err.empty())
        return r;
    auto x = std::make_shared<RxPatch>();
    x->model = rr::Model::fromJson (j.get ("model"));
    if (x->model.parts.empty())
        return r; // module inconnu : signale par l'appelant
    for (auto& b : x->model.buses)
    {
        b.type.clear();
        b.p.clear();
        b.range.clear();
    }
    x->model.autoLevel = false;
    const auto& h = j.get ("helpers");
    for (size_t i = 0; i < h.size(); ++i)
        x->helperTracks.push_back ((int) h[i].num());
    r.p = x;
    return r;
}

String songToJson (const std::shared_ptr<const RxSong>& s)
{
    return s ? U8 (s->model.toJson().dump().c_str()) : String();
}

std::shared_ptr<const RxSong> songFromJson (const String& s)
{
    if (s.isEmpty())
        return nullptr;
    ensureEngines();
    std::string err;
    const auto j = rr::Json::parse (s.toStdString(), &err);
    if (! err.empty())
        return nullptr;
    return std::make_shared<RxSong> (RxSong { rr::Model::fromJson (j) });
}

String rxNoteType (const Construction& c)
{
    if (! c.rx)
        return {};
    const auto& m = c.rx.p->model;
    const int n = m.parts[0].noteModule;
    return n >= 0 ? String (m.modules[(size_t) n].type) : String ("-");
}

float rxReferenceDb (const Project& p, int part, int variant, double len16, int& onsets)
{
    auto m = p.song->model;
    for (auto& b : m.buses)
        b.type.clear();
    const auto* d = rr::findModule ("OUT");
    const int trim = d->param ("TRIM");
    for (auto& ms : m.modules)
        if (ms.type == "OUT")
            ms.p[(size_t) trim] = 0;
    for (auto& pt : m.parts)
        for (size_t k = 0; k < pt.modules.size(); ++k)
            if (pt.modules[k] == pt.outModule)
                for (auto& s : pt.slots)
                    if (k < s.p.size())
                        s.p[k][(size_t) trim] = 0;
    constexpr double sr = 48000;
    rr::Runtime rt (m, sr);
    rt.liberty = 0;
    rt.surprises = false;
    rt.recordNotes = true;
    std::vector<std::vector<float>> buf (rr::Runtime::kNumChannels, std::vector<float> (512));
    std::vector<float*> outs;
    for (auto& b : buf)
        outs.push_back (b.data());
    int want[rr::kMaxTracks] {};
    want[part] = variant;
    const double inc = p.bpm / 15.0 / sr;
    const juce::int64 total = (juce::int64) (len16 / inc), pre = (juce::int64) (32 / inc);
    double sum = 0;
    juce::int64 counted = 0;
    for (juce::int64 k = 0; k < total + pre; k += 512)
    {
        rt.process ((double) k * inc, p.bpm, true, 512, outs.data(), true, want);
        if (k < pre)
            continue;
        for (int i = 0; i < 512; ++i)
            sum += 0.5
                   * ((double) buf[(size_t) (2 + 2 * part)][(size_t) i] * buf[(size_t) (2 + 2 * part)][(size_t) i]
                       + (double) buf[(size_t) (3 + 2 * part)][(size_t) i] * buf[(size_t) (3 + 2 * part)][(size_t) i]);
        counted += 512;
    }
    onsets = 0;
    for (auto& e : rt.capture[(size_t) part])
        if (e.on && e.pos16 < 64)
            ++onsets;
    return (float) (10.0 * std::log10 (sum / (double) counted + 1e-12));
}

// ====================================================================== la voix en marche
struct RxSource::Impl
{
    Impl (const rr::Model& m, double s) : rt (m, s), sr (s) {}

    rr::Runtime rt;
    double sr;
    int variant = 0;
    float bufs[4][rr::kBlock] {};
    float* outs[rr::Runtime::kNumChannels] {};
    int desired[rr::kMaxTracks] {};
};

RxSource::RxSource (const Construction& c, double sr, int variant) : impl (std::make_unique<Impl> (c.rx.p->model, sr))
{
    auto& s = *impl;
    s.outs[0] = s.bufs[0];
    s.outs[1] = s.bufs[1];
    s.outs[2] = s.bufs[2];
    s.outs[3] = s.bufs[3];
    s.rt.liberty = 0;
    s.rt.surprises = false;
    float gains[rr::kMaxTracks], glides[rr::kMaxTracks] {};
    std::fill (gains, gains + rr::kMaxTracks, 1.0f);
    s.rt.setSong (gains, glides);
    setVariant (variant, 0);
}

RxSource::~RxSource() = default;

void RxSource::note (const NoteEv& e)
{
    impl->rt.addMidi (e.offset, 1, e.note, e.vel, e.on);
}

void RxSource::helperNote (int h, const NoteEv& e)
{
    impl->rt.addMidi (e.offset, 2 + h, e.note, e.vel, e.on);
}

void RxSource::setVariant (int v, float glideBars)
{
    auto& s = *impl;
    s.variant = v;
    s.desired[0] = v;
    float gains[rr::kMaxTracks], glides[rr::kMaxTracks] {};
    std::fill (gains, gains + rr::kMaxTracks, 1.0f);
    glides[0] = glideBars;
    s.rt.setSong (gains, glides);
}

void RxSource::setParam (int block, int param, float v)
{
    impl->rt.setParam (block - kRxBlock, param, v, true);
}

void RxSource::process (float* l, float* r, int n, const BlockCtx& c)
{
    auto& s = *impl;
    s.rt.process (c.pos16, c.bpm, c.playing, n, s.outs, true, s.desired);
    std::copy (s.bufs[2], s.bufs[2] + n, l);
    std::copy (s.bufs[3], s.bufs[3] + n, r);
}
} // namespace proteon
