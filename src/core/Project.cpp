#include "Project.h"
#include "../engines/ModularBridge.h"
#include "../engines/RxBridge.h"
#include <atomic>

namespace proteon
{
using juce::var;

juce::uint64 nextRevision()
{
    static std::atomic<juce::uint64> n { 1 };
    return ++n;
}

String roleName (const String& role)
{
    static const std::map<String, const char*> t { { "KICK", "KICK" }, { "SNARE", "CAISSE" }, { "CLAP", "CLAP" },
        { "HAT", "HATS" }, { "CYMBAL", "CYMBALE" }, { "PERC", "PERC" }, { "BASS", "BASSE" }, { "LEAD", "LEAD" },
        { "CHORD", "ACCORDS" }, { "PAD", "NAPPE" }, { "ATMOS", "ATMOS" }, { "DRONE", "DRONE" }, { "FX", "FX" } };
    const auto it = t.find (role);
    return it == t.end() ? role : U8 (it->second);
}

float Lane::at (float x) const
{
    if (points.empty())
        return 0;
    if (x <= points.front().x)
        return points.front().y;
    for (size_t i = 1; i < points.size(); ++i)
        if (x < points[i].x)
        {
            const auto a = points[i - 1], b = points[i];
            return a.y + (b.y - a.y) * (x - a.x) / std::max (1e-6f, b.x - a.x);
        }
    return points.back().y;
}

ModuleInst* Construction::find (int id)
{
    return const_cast<ModuleInst*> (std::as_const (*this).find (id));
}

const ModuleInst* Construction::find (int id) const
{
    for (auto& m : chain)
    {
        if (m.id == id)
            return &m;
        for (auto& k : m.kids)
            if (k.id == id)
                return &k;
    }
    return nullptr;
}

double Construction::loopLen16 (int variant) const
{
    const double one = patterns[(size_t) variant].lengthIn16();
    const double len = patterns[(size_t) variant].baseLen16();
    const double bars = harmonyBars * 16.0;
    if (bars > len)
    {
        // la progression entiere, sans couper le motif
        for (double t = bars; t <= 256.0; t += bars)
            if (std::abs (t / one - std::round (t / one)) < 1e-6)
                return t;
        return std::max (len, bars);
    }
    return std::min (256.0, len);
}

double Construction::clipLen16 (int variant, const Neighbours* above) const
{
    const double clip = clipLength (patterns[(size_t) variant], loopLen16 (variant), above);
    bool moving = life.active();
    for (auto& m : macros)
        moving |= m.moves() && ! m.targets.empty();
    if (! moving)
        return clip;
    // assez longue pour que chaque mouvement fasse des tours entiers, 16 mesures au plus
    const double least = life.active() ? 128 : 0;
    double best = clip;
    for (double len = clip; len <= 256 + 1e-6; len += clip)
    {
        best = len;
        bool ok = len >= least - 1e-6;
        for (auto& m : macros)
            if (m.moves() && ! m.targets.empty())
            {
                const double turns = len / m.period16();
                ok = ok && std::abs (turns - std::round (turns)) < 1e-6;
            }
        if (ok)
            break;
    }
    return best;
}

Track::Track (const Track& o)
{
    *this = o;
}

Track& Track::operator= (const Track& o)
{
    if (this == &o)
        return *this;
    c = o.c ? std::make_unique<Construction> (*o.c) : nullptr;
    name = o.name;
    gainDb = o.gainDb;
    pan = o.pan;
    sendA = o.sendA;
    sendB = o.sendB;
    tone = o.tone;
    mute = o.mute;
    solo = o.solo;
    locked = o.locked;
    blocks = o.blocks;
    assets = o.assets;
    fills = o.fills;
    kept = o.kept;
    transitions = o.transitions;
    revision = o.revision;
    patternRevision = o.patternRevision;
    autoTrim = o.autoTrim;
    variant = o.variant;
    part = o.part;
    return *this;
}

std::vector<int> Project::aboveTracks (int track, int variant) const
{
    // la voisine est la piste occupee juste avant ; la premiere ecoute la derniere, comme dans KINETAKT
    std::vector<int> v;
    int t = track;
    while ((int) v.size() < kTracks && tracks[(size_t) t].c
           && tracks[(size_t) t].c->patterns[(size_t) variant].uses (condNei, condNotNei))
    {
        int n = t;
        do
            n = (n + kTracks - 1) % kTracks;
        while (n != t && ! (tracks[(size_t) n].c && tracks[(size_t) n].c->driven));
        if (n == t)
            break;
        v.push_back (n);
        t = n;
        if (n == track)
            break;
    }
    return v;
}

Neighbours Project::above (int track, int variant) const
{
    // de la plus lointaine a la plus proche : la duree d'une piste depend de celle qu'elle ecoute
    const auto list = aboveTracks (track, variant);
    Neighbours v;
    for (auto it = list.rbegin(); it != list.rend(); ++it)
    {
        const auto& c = *tracks[(size_t) *it].c;
        v.insert (v.begin(), { c.patterns[(size_t) variant], c.clipLen16 (variant, &v) });
    }
    return v;
}

bool Project::usesFill (int track, int variant) const
{
    if (! tracks[(size_t) track].c)
        return false;
    if (tracks[(size_t) track].c->patterns[(size_t) variant].uses (condFill, condNotFill))
        return true;
    for (int t : aboveTracks (track, variant))
        if (tracks[(size_t) t].c->patterns[(size_t) variant].uses (condFill, condNotFill))
            return true;
    return false;
}

juce::uint64 Project::assetKey (int track, int variant, double sr, bool fill) const
{
    const auto& t = tracks[(size_t) track];
    juce::uint64 h = 1469598103934665603ull;
    auto mix = [&h] (juce::uint64 v)
    {
        h = (h ^ v) * 1099511628211ull;
        h ^= h >> 29;
    };
    mix (t.revision);
    mix (t.patternRevision[(size_t) variant]);
    mix ((juce::uint64) std::llround (bpm * 1000));
    mix ((juce::uint64) sr);
    if (t.c)
        for (int o : rxHelpers (*t.c))
            if (o >= 0 && tracks[(size_t) o].c)
                mix (tracks[(size_t) o].patternRevision[0] + 7);
    if (t.c)
        for (int o : aboveTracks (track, variant))
        {
            // NEI : le motif de la voisine, et la duree de sa boucle qui depend aussi de son harmonie
            const auto& n = tracks[(size_t) o];
            mix (n.patternRevision[(size_t) variant] + 13);
            mix ((juce::uint64) std::llround (n.c->clipLen16 (variant) * 1000));
        }
    if (fill)
        mix (99991);
    return h == 0 ? 1 : h;
}

int Project::blockAt (int track, int bar) const
{
    const auto& b = tracks[(size_t) track].blocks;
    for (int i = (int) b.size() - 1; i >= 0; --i)
        if (bar >= b[(size_t) i].from && bar < b[(size_t) i].from + b[(size_t) i].len)
            return i;
    return -1;
}

bool Project::transitionAt (int track, int k, int& from) const
{
    const auto& b = tracks[(size_t) track].blocks;
    if (k < 0 || k >= (int) b.size() || ! b[(size_t) k].transition)
        return false;
    const int prev = blockAt (track, b[(size_t) k].from - 1);
    if (prev < 0 || b[(size_t) prev].slot == b[(size_t) k].slot)
        return false;
    from = b[(size_t) prev].slot;
    return true;
}

// ====================================================================== sauvegarde
namespace
{
var floats (const std::vector<float>& v)
{
    juce::Array<var> a;
    for (float f : v)
        a.add (f);
    return a;
}

std::vector<float> toFloats (const var& v)
{
    std::vector<float> r;
    if (auto* a = v.getArray())
        for (auto& x : *a)
            r.push_back ((float) (double) x);
    return r;
}

struct Obj
{
    juce::DynamicObject::Ptr o = new juce::DynamicObject();

    Obj& set (const char* k, const var& v)
    {
        o->setProperty (k, v);
        return *this;
    }

    operator var() const { return var (o.get()); }
};

var saveModule (const ModuleInst& m)
{
    juce::Array<var> kids, face;
    for (auto& k : m.kids)
        kids.add (saveModule (k));
    for (auto& f : m.face)
    {
        face.add (f.first);
        face.add (f.second);
    }
    return Obj()
        .set ("id", m.id)
        .set ("type", m.type)
        .set ("nom", m.name)
        .set ("p", floats (m.p))
        .set ("actif", m.on)
        .set ("contenu", kids)
        .set ("face", face);
}

bool loadModule (const var& v, ModuleInst& m, String& error)
{
    m.id = v["id"];
    m.type = v["type"].toString();
    m.name = v["nom"].toString();
    m.p = toFloats (v["p"]);
    m.on = v["actif"];
    if (auto* a = v["contenu"].getArray())
        for (auto& k : *a)
        {
            ModuleInst c;
            if (! loadModule (k, c, error))
                return false;
            m.kids.push_back (c);
        }
    if (auto* a = v["face"].getArray())
        for (int i = 0; i + 1 < a->size(); i += 2)
            m.face.emplace_back ((int) (*a)[i], (int) (*a)[i + 1]);
    if (m.type != "rack")
    {
        const auto* info = findInfo (m.type);
        if (info == nullptr)
        {
            error = U8 ("Module introuvable dans cette version : ") + m.type;
            return false;
        }
        while (m.p.size() < info->params.size())
            m.p.push_back (info->params[m.p.size()].def);
        m.p.resize (info->params.size());
    }
    return true;
}

var savePattern (const Pattern& p)
{
    juce::Array<var> steps;
    for (int i = 0; i < kMaxSteps; ++i)
    {
        const auto& s = p.steps[(size_t) i];
        if (s == Step())
            continue;
        juce::Array<var> a { i, s.on, s.note, s.vel, s.len, s.gate, s.prob, s.cond, s.micro, s.retrig, s.slide };
        for (int k = 0; k < s.locks; ++k)
        {
            const auto& l = s.lock[(size_t) k];
            a.add (l.t.block);
            a.add (l.t.param);
            a.add (l.v);
        }
        steps.add (a);
    }
    juce::Array<var> lfo { p.lfo.wave, p.lfo.cycle, p.lfo.mode, p.lfo.depth, p.lfo.dest.block, p.lfo.dest.param };
    juce::Array<var> arp { p.arp.mode, p.arp.speed, p.arp.octaves, p.arp.gate, p.arp.hold, p.arp.notes[0],
        p.arp.notes[1], p.arp.notes[2] };
    return Obj()
        .set ("chance", p.seed)
        .set ("lfo", lfo)
        .set ("arpege", arp)
        .set ("longueur", p.length)
        .set ("vitesse", p.speed)
        .set ("swing", p.swing)
        .set ("porte", p.gate)
        .set ("proba", p.prob)
        .set ("pas", steps);
}

Pattern loadPattern (const var& v)
{
    Pattern p;
    p.length = juce::jlimit (1, kMaxSteps, (int) v["longueur"]);
    p.speed = v["vitesse"];
    p.swing = v["swing"];
    p.gate = v["porte"];
    p.prob = v["proba"];
    if (auto* a = v["pas"].getArray())
        for (auto& e : *a)
        {
            if (e.size() < 11 || (int) e[0] < 0 || (int) e[0] >= kMaxSteps)
                continue;
            auto& s = p.steps[(size_t) (int) e[0]];
            s.on = e[1];
            s.note = e[2];
            s.vel = e[3];
            s.len = e[4];
            s.gate = e[5];
            s.prob = e[6];
            s.cond = e[7];
            s.micro = e[8];
            s.retrig = e[9];
            s.slide = e[10];
            for (int k = 11; k + 2 < e.size(); k += 3)
                s.setLock ({ (int) e[k], (int) e[k + 1] }, (float) (double) e[k + 2]);
        }
    if (v.hasProperty ("chance"))
        p.seed = v["chance"];
    if (const auto& l = v["lfo"]; l.size() == 6)
    {
        p.lfo = { juce::jlimit (0, 5, (int) l[0]), juce::jlimit (0, 9, (int) l[1]), juce::jlimit (0, 2, (int) l[2]),
            juce::jlimit (-100, 100, (int) l[3]), { (int) l[4], (int) l[5] } };
    }
    if (const auto& a = v["arpege"]; a.size() == 8)
    {
        p.arp = { juce::jlimit (0, 5, (int) a[0]), juce::jlimit (0, 5, (int) a[1]), juce::jlimit (1, 4, (int) a[2]),
            juce::jlimit (5, 100, (int) a[3]), (bool) a[4], { (int) a[5], (int) a[6], (int) a[7] } };
    }
    return p;
}

var saveDrawing (const Drawing& d)
{
    return Obj().set ("mesures", d.bars).set ("forme", d.shape).set ("v", floats (d.v));
}

Drawing loadDrawing (const var& v)
{
    Drawing d;
    if (! v.isObject())
        return d;
    d.bars = juce::jlimit (1, Drawing::kMaxBars, (int) v["mesures"]);
    d.shape = juce::jlimit (0, 2, (int) v["forme"]);
    d.v = toFloats (v["v"]);
    if (! d.v.empty())
        d.v.resize ((size_t) (d.bars * Drawing::kPerBar), 0.0f);
    for (auto& y : d.v)
        y = juce::jlimit (0.0f, 1.0f, y);
    return d;
}

var saveMacro (const Macro& m)
{
    juce::Array<var> t;
    for (auto& x : m.targets)
    {
        juce::Array<var> a { x.t.block, x.t.param, x.lo, x.hi };
        t.add (a);
    }
    Obj o;
    o.set ("nom", m.name).set ("valeur", m.value).set ("cibles", t).set ("mouvement", (int) m.move);
    o.set ("onde", m.wave).set ("cycle", m.cycle).set ("amplitude", m.depth);
    if (! m.drawing.empty())
        o.set ("dessin", saveDrawing (m.drawing));
    if (! m.gesture.empty())
        o.set ("geste", saveDrawing (m.gesture));
    return o;
}

Macro loadMacro (const var& v)
{
    Macro m;
    m.name = v["nom"].toString();
    m.value = juce::jlimit (0.0f, 1.0f, (float) (double) v["valeur"]);
    if (auto* t = v["cibles"].getArray())
        for (auto& x : *t)
            m.targets.push_back ({ { (int) x[0], (int) x[1] }, (float) (double) x[2], (float) (double) x[3] });
    if (! v.hasProperty ("mouvement"))
        return m; // projet d'avant la 0.4.0
    m.move = (Move) juce::jlimit (0, 3, (int) v["mouvement"]);
    m.wave = juce::jlimit (0, 5, (int) v["onde"]);
    m.cycle = juce::jlimit (0, 6, (int) v["cycle"]);
    m.depth = juce::jlimit (0.0f, 1.0f, (float) (double) v["amplitude"]);
    m.drawing = loadDrawing (v["dessin"]);
    m.gesture = loadDrawing (v["geste"]);
    return m;
}

// Avant la 0.4.0, un macro se dessinait comme une automation : c'est maintenant son dessin
void adoptMacroLanes (Construction& c)
{
    const double bars = c.loopLen16 (0) / 16;
    bool same = std::abs (bars - std::round (bars)) < 1e-6 && bars <= Drawing::kMaxBars;
    for (int v = 1; v < kVariants; ++v)
        same = same && c.loopLen16 (v) == c.loopLen16 (0);
    if (! same)
        return; // sa duree change avec les variantes : l'ancienne courbe continue telle quelle
    for (size_t i = c.lanes.size(); i-- > 0;)
    {
        const auto t = c.lanes[i].target;
        if (t.block != kMacroBlock || t.param < 0 || t.param >= kMacros)
            continue;
        auto& m = c.macros[(size_t) t.param];
        m.drawing = drawingFrom (c.lanes[i].points, (int) std::lround (bars));
        m.move = m.drawing.empty() ? Move::Hand : Move::Drawing;
        c.lanes.erase (c.lanes.begin() + (long) i);
    }
}

var saveConstruction (const Construction& c)
{
    const auto& s = c.sheet;
    juce::Array<var> notes, chain, patterns, macros, lanes, trans;
    for (auto& n : s.notes)
        notes.add (n);
    for (auto& m : c.chain)
        chain.add (saveModule (m));
    for (auto& p : c.patterns)
        patterns.add (savePattern (p));
    for (int t : c.transpose)
        trans.add (t);
    for (auto& m : c.macros)
        macros.add (saveMacro (m));
    juce::Array<var> life { c.life.on, c.life.character, c.life.amount, c.life.seconds, c.life.source, c.life.modules };
    for (auto& l : c.lanes)
    {
        std::vector<float> xy;
        for (auto& p : l.points)
        {
            xy.push_back (p.x);
            xy.push_back (p.y);
        }
        lanes.add (Obj().set ("bloc", l.target.block).set ("reglage", l.target.param).set ("points", floats (xy)));
    }
    var fiche = Obj()
                    .set ("style", s.style)
                    .set ("nomStyle", s.styleName)
                    .set ("variante", s.variante)
                    .set ("surprise", s.surprise)
                    .set ("description", s.description)
                    .set ("ouverture", s.ouverture)
                    .set ("graine", (juce::int64) s.seed)
                    .set ("grainePiste", (juce::int64) s.trackSeed)
                    .set ("notes", notes);
    return Obj()
        .set ("role", c.role)
        .set ("fiche", fiche)
        .set ("source", (int) c.source)
        .set ("rx", rxToJson (c.rx))
        .set ("osc", floats (c.osc))
        .set ("zcr", floats (c.zcr))
        .set ("wave", floats (c.wave))
        .set ("fichierWave", c.waveFile)
        .set ("chaine", chain)
        .set ("motifs", patterns)
        .set ("macros", macros)
        .set ("automations", lanes)
        .set ("niveau", c.trimDb)
        .set ("pilote", c.driven)
        .set ("transposition", c.tune)
        .set ("vie", life)
        .set ("transpositions", trans)
        .set ("mesuresHarmonie", c.harmonyBars);
}

std::unique_ptr<Construction> loadConstruction (const var& v, String& error)
{
    auto c = std::make_unique<Construction>();
    c->role = v["role"].toString();
    const auto& f = v["fiche"];
    auto& s = c->sheet;
    s.style = f["style"].toString();
    s.styleName = f["nomStyle"].toString();
    s.variante = f["variante"].toString();
    s.surprise = f["surprise"].toString();
    s.description = f["description"].toString();
    s.ouverture = (float) (double) f["ouverture"];
    s.seed = (juce::uint32) (juce::int64) f["graine"];
    s.trackSeed = (juce::uint32) (juce::int64) f["grainePiste"];
    if (auto* a = f["notes"].getArray())
        for (auto& n : *a)
            s.notes.add (n.toString());
    c->source = (SourceKind) (int) v["source"];
    c->rx = rxFromJson (v["rx"].toString());
    if (c->source == SourceKind::Rx && ! c->rx)
    {
        error = U8 ("Construction RANDOMIZER X illisible (module absent de cette version).");
        return nullptr;
    }
    c->osc = toFloats (v["osc"]);
    c->zcr = toFloats (v["zcr"]);
    c->wave = toFloats (v["wave"]);
    c->waveFile = v["fichierWave"].toString();
    if (auto* a = v["chaine"].getArray())
        for (auto& m : *a)
        {
            ModuleInst x;
            if (! loadModule (m, x, error))
                return nullptr;
            c->chain.push_back (std::move (x));
        }
    if (auto* a = v["motifs"].getArray())
        for (int i = 0; i < std::min (kVariants, a->size()); ++i)
            c->patterns[(size_t) i] = loadPattern ((*a)[i]);
    if (auto* a = v["macros"].getArray())
        for (int i = 0; i < std::min (kMacros, a->size()); ++i)
            c->macros[(size_t) i] = loadMacro ((*a)[i]);
    if (auto* a = v["automations"].getArray())
        for (auto& x : *a)
        {
            Lane l;
            l.target = { (int) x["bloc"], (int) x["reglage"] };
            const auto xy = toFloats (x["points"]);
            for (size_t i = 0; i + 1 < xy.size(); i += 2)
                l.points.emplace_back (xy[i], xy[i + 1]);
            c->lanes.push_back (l);
        }
    c->trimDb = (float) (double) v["niveau"];
    c->driven = v["pilote"];
    c->harmonyBars = v["mesuresHarmonie"];
    if (auto* a = v["transpositions"].getArray())
        for (auto& t : *a)
            c->transpose.push_back ((int) t);
    c->tune = juce::jlimit (-24, 24, (int) v["transposition"]);
    if (const auto& l = v["vie"]; l.size() == 6)
        c->life = { (bool) l[0], juce::jlimit (0, 2, (int) l[1]), juce::jlimit (0.0f, 1.0f, (float) (double) l[2]),
            juce::jlimit (0.5f, 30.0f, (float) (double) l[3]), juce::jlimit (0.0f, 1.0f, (float) (double) l[4]),
            juce::jlimit (0.0f, 1.0f, (float) (double) l[5]) };
    adoptMacroLanes (*c);
    return c;
}

var saveTone (const Tone& t)
{
    juce::Array<var> a { t.lowCut, t.highCut, t.low, t.mid, t.high };
    return a;
}

Tone loadTone (const var& v) // absent des projets d'avant la 0.3.0 : a plat
{
    if (v.size() != 5)
        return {};
    auto in = [&v] (int i, float lo, float hi) { return juce::jlimit (lo, hi, (float) (double) v[i]); };
    return { in (0, Tone::kLowest, 1000), in (1, 1000, Tone::kHighest), in (2, -15, 15), in (3, -15, 15),
        in (4, -15, 15) };
}
} // namespace

var Project::soundToVar (const Construction& c, const String& name)
{
    return Obj().set ("format", "son PROTEON").set ("nom", name).set ("construction", saveConstruction (c));
}

std::unique_ptr<Construction> Project::soundFromVar (const var& v, String& name, String& error)
{
    if (v["format"].toString() != "son PROTEON")
    {
        error = U8 ("Ce fichier n'est pas un son PROTEON.");
        return nullptr;
    }
    name = v["nom"].toString();
    return loadConstruction (v["construction"], error);
}

var Project::toVar() const
{
    juce::Array<var> ts, ss, bs, ls;
    for (auto& t : tracks)
    {
        juce::Array<var> blocks;
        for (auto& b : t.blocks)
        {
            juce::Array<var> a { b.from, b.len, b.slot, b.transition };
            blocks.add (a);
        }
        Obj o;
        o.set ("nom", t.name)
            .set ("gain", t.gainDb)
            .set ("pan", t.pan)
            .set ("envoiA", t.sendA)
            .set ("envoiB", t.sendB)
            .set ("filtres", saveTone (t.tone))
            .set ("muet", t.mute)
            .set ("solo", t.solo)
            .set ("verrou", t.locked)
            .set ("variante", t.variant)
            .set ("partie", t.part)
            .set ("blocs", blocks)
            .set ("miseANiveau", t.autoTrim)
            .set ("gardees", t.kept);
        if (t.c)
            o.set ("construction", saveConstruction (*t.c));
        ts.add (o);
    }
    for (auto& s : sections)
    {
        juce::Array<var> a { s.from, s.len, s.name };
        ss.add (a);
    }
    for (auto& b : buses)
        bs.add (Obj().set ("type", b.type).set ("p", floats (b.p)).set ("db", b.db).set ("filtres", saveTone (b.tone)));
    for (auto& l : links)
    {
        juce::Array<var> a { l.from, l.to, l.kind, l.amount };
        ls.add (a);
    }
    return Obj()
        .set ("format", 1)
        .set ("programme", "PROTEON " PROTEON_VERSION)
        .set ("modular", "1.16.8")
        .set ("randomizerX", "0.2.1")
        .set ("nom", name)
        .set ("style", styleId)
        .set ("bpm", bpm)
        .set ("tonique", root)
        .set ("gamme", scale)
        .set ("mesures", length)
        .set ("sections", ss)
        .set ("pistes", ts)
        .set ("bus", bs)
        .set ("liens", ls)
        .set ("master", masterDb)
        .set ("filtresMaster", saveTone (masterTone))
        .set ("colle", glue)
        .set ("limiteur", limiter)
        .set ("limiteurFort", limiterLoud)
        .set ("plafond", ceilingDb)
        .set ("pousser", pushDb)
        .set ("prochainId", nextId)
        .set ("morceauRX", songToJson (song));
}

bool Project::fromVar (const var& v, String& error)
{
    if ((int) v["format"] != 1)
    {
        error = U8 ("Ce fichier n'est pas un projet PROTEON lisible par cette version.");
        return false;
    }
    Project p;
    p.name = v["nom"].toString();
    p.styleId = v["style"].toString();
    p.bpm = juce::jlimit (40.0, 250.0, (double) v["bpm"]);
    p.root = v["tonique"];
    p.scale = v["gamme"];
    p.length = juce::jlimit (4, 512, (int) v["mesures"]);
    p.masterDb = (float) (double) v["master"];
    p.masterTone = loadTone (v["filtresMaster"]);
    p.glue = juce::jlimit (0.0f, 1.0f, (float) (double) v["colle"]);
    p.limiter = v["limiteur"];
    p.limiterLoud = v["limiteurFort"];
    if (v.hasProperty ("plafond"))
        p.ceilingDb = juce::jlimit (-6.0f, -0.1f, (float) (double) v["plafond"]);
    p.pushDb = juce::jlimit (0.0f, 12.0f, (float) (double) v["pousser"]);
    p.nextId = v["prochainId"];
    if (auto* a = v["sections"].getArray())
        for (auto& s : *a)
            p.sections.push_back ({ (int) s[0], (int) s[1], s[2].toString() });
    if (auto* a = v["bus"].getArray())
        for (int i = 0; i < std::min (2, a->size()); ++i)
            p.buses[(size_t) i] = { (*a)[i]["type"].toString(), toFloats ((*a)[i]["p"]), (float) (double) (*a)[i]["db"],
                loadTone ((*a)[i]["filtres"]) };
    if (auto* a = v["liens"].getArray())
        for (auto& l : *a)
            p.links.push_back ({ (int) l[0], (int) l[1], (int) l[2], (float) (double) l[3] });
    if (auto* a = v["pistes"].getArray())
        for (int i = 0; i < std::min (kTracks, a->size()); ++i)
        {
            const auto& o = (*a)[i];
            auto& t = p.tracks[(size_t) i];
            t.name = o["nom"].toString();
            t.gainDb = (float) (double) o["gain"];
            t.pan = (float) (double) o["pan"];
            t.sendA = (float) (double) o["envoiA"];
            t.sendB = (float) (double) o["envoiB"];
            t.tone = loadTone (o["filtres"]);
            t.mute = o["muet"];
            t.solo = o["solo"];
            t.locked = o["verrou"];
            t.variant = juce::jlimit (0, 7, (int) o["variante"]);
            t.part = o["partie"];
            t.autoTrim = o["miseANiveau"];
            t.kept = o["gardees"];
            if (auto* b = o["blocs"].getArray())
                for (auto& x : *b)
                    t.blocks.push_back ({ (int) x[0], (int) x[1], juce::jlimit (0, 7, (int) x[2]), (bool) x[3] });
            if (o.hasProperty ("construction"))
            {
                t.c = loadConstruction (o["construction"], error);
                if (! t.c)
                    return false;
            }
        }
    p.song = songFromJson (v["morceauRX"].toString());
    *this = std::move (p);
    return true;
}
} // namespace proteon
