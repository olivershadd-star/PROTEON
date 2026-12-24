#include "Project.h"
#include "../engines/ModularBridge.h"
#include "../engines/RxBridge.h"
#include <atomic>
#include <numeric>

namespace proteon
{
using juce::var;

juce::uint64 nextRevision ()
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
    double len = one * std::max (1.0, std::ceil (64.0 / one - 1e-9)); // au moins 4 mesures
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

// ====================================================================== sequence
bool Step::setLock (Target t, float v)
{
    int i = findLock (t);
    if (i < 0)
    {
        if (locks >= kMaxLocks)
            return false;
        i = locks++;
    }
    lock[(size_t) i] = { t, juce::jlimit (0.0f, 1.0f, v) };
    return true;
}

void Step::removeLock (Target t)
{
    const int i = findLock (t);
    if (i < 0)
        return;
    for (int k = i; k + 1 < locks; ++k)
        lock[(size_t) k] = lock[(size_t) k + 1];
    lock[(size_t) --locks] = {};
}

double Pattern::lengthIn16 () const
{
    return juce::jlimit (1, kMaxSteps, length) / speedFactor (speed);
}

bool Pattern::hasChance () const
{
    for (int i = 0; i < length; ++i)
        if (const auto& s = steps[(size_t) i]; s.on && s.prob * prob / 100 < 100)
            return true;
    return arp.mode == 4;
}

bool Pattern::uses (int a, int b) const
{
    for (int i = 0; i < length; ++i)
        if (const auto& s = steps[(size_t) i]; s.on && (s.cond == a || s.cond == b))
            return true;
    return false;
}

double clipLength (const Pattern& p, double base, const std::vector<Pattern>* above)
{
    constexpr double top = 256; // 16 mesures au plus
    const double one = p.lengthIn16();
    juce::int64 turns = 1; // le motif doit faire un multiple de ce nombre de tours
    for (int i = 0; i < p.length; ++i)
    {
        int a = 0, b = 0;
        if (const auto& s = p.steps[(size_t) i]; s.on && conditionCycle (s.cond, a, b))
            turns = std::lcm (turns, (juce::int64) b);
    }
    std::vector<double> fit; // et sa duree un multiple de celles-ci
    if (p.lfo.active() && p.lfo.mode == 0)
        fit.push_back (lfoSteps (p.lfo.cycle) / speedFactor (p.speed));
    double least = p.hasChance() ? 128 : 0;
    if (above && ! above->empty() && p.uses (condNei, condNotNei))
    {
        const std::vector<Pattern> next (above->begin() + 1, above->end());
        const auto& q = above->front();
        fit.push_back (
            clipLength (q, q.lengthIn16() * std::max (1.0, std::ceil (64.0 / q.lengthIn16() - 1e-9)), &next));
    }
    auto whole = [] (double x) { return std::abs (x - std::round (x)) < 1e-6; };
    double best = std::min (top, base);
    for (double len = base; len <= top + 1e-6; len += base)
    {
        best = len;
        bool ok = len >= least - 1e-6 && (turns == 1 || whole (len / one / (double) turns));
        for (double f : fit)
            ok = ok && whole (len / f);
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

std::vector<Pattern> Project::above (int track, int variant) const
{
    std::vector<Pattern> v;
    for (int t : aboveTracks (track, variant))
        v.push_back (tracks[(size_t) t].c->patterns[(size_t) variant]);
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
            mix (tracks[(size_t) o].patternRevision[(size_t) variant] + 13);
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

    operator var () const { return var (o.get()); }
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
    {
        juce::Array<var> t;
        for (auto& x : m.targets)
        {
            juce::Array<var> a { x.t.block, x.t.param, x.lo, x.hi };
            t.add (a);
        }
        macros.add (Obj().set ("nom", m.name).set ("valeur", m.value).set ("cibles", t));
    }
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
        for (int i = 0; i < std::min (4, a->size()); ++i)
        {
            auto& m = c->macros[(size_t) i];
            m.name = (*a)[i]["nom"].toString();
            m.value = (float) (double) (*a)[i]["valeur"];
            if (auto* t = (*a)[i]["cibles"].getArray())
                for (auto& x : *t)
                    m.targets.push_back ({ { (int) x[0], (int) x[1] }, (float) (double) x[2], (float) (double) x[3] });
        }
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
    return c;
}
} // namespace

var Project::toVar () const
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
        bs.add (Obj().set ("type", b.type).set ("p", floats (b.p)).set ("db", b.db));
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
        .set ("limiteur", limiter)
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
    p.limiter = v["limiteur"];
    p.nextId = v["prochainId"];
    if (auto* a = v["sections"].getArray())
        for (auto& s : *a)
            p.sections.push_back ({ (int) s[0], (int) s[1], s[2].toString() });
    if (auto* a = v["bus"].getArray())
        for (int i = 0; i < std::min (2, a->size()); ++i)
            p.buses[(size_t) i] = { (*a)[i]["type"].toString(), toFloats ((*a)[i]["p"]),
                (float) (double) (*a)[i]["db"] };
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
