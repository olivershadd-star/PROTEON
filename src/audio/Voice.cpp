#include "Voice.h"

namespace proteon
{
// ====================================================================== blocs reglables
static std::vector<int> firstEight (const std::vector<ParamInfo>& p)
{
    std::vector<int> f;
    for (int pass = 0; pass < 2; ++pass)
        for (int i = 0; i < (int) p.size() && f.size() < 8; ++i)
            if (! p[(size_t) i].hidden && (pass == 1 || p[(size_t) i].choices.isEmpty())
                && std::find (f.begin(), f.end(), i) == f.end())
                f.push_back (i);
    std::sort (f.begin(), f.end());
    return f;
}

std::vector<BlockView> blocksOf (const Construction& c, bool openRacks)
{
    std::vector<BlockView> v;
    auto source = [&] (int id, const char* name, std::vector<ParamInfo> infos, Origin o)
    {
        BlockView b;
        b.id = id;
        b.title = U8 (name);
        b.params = std::move (infos);
        b.origin = o;
        b.isSource = true;
        b.face = firstEight (b.params);
        v.push_back (std::move (b));
    };
    if (c.source == SourceKind::Oscillators)
    {
        source (kOscBlock, "OSCILLATEURS A / B", oscInfos (c.osc), Origin::Modular);
        v.back().face = { opLevelA, opLevelB, kOscCommon, kOscCommon + 1, kOscCommon + 16, opAttack, opDecay,
            opRelease };
    }
    else if (c.source == SourceKind::Zcr)
        source (kZcrBlock, "ZCR", zcrInfos(), Origin::Modular);
    else if (c.source == SourceKind::Wave)
        source (kWaveBlock, "WAVE", waveInfos(), Origin::Modular);
    else
        for (auto& r : rxBlocks (c))
        {
            BlockView b;
            b.id = r.id;
            b.type = r.type;
            b.origin = Origin::RandomizerX;
            b.isSource = true;
            b.title = r.name == "OUT" ? String ("SORTIE RX") : r.name;
            if (r.info)
                b.params = r.info->params;
            b.face = firstEight (b.params);
            v.push_back (std::move (b));
        }
    auto module = [&] (const ModuleInst& m, int parent)
    {
        const auto* info = findInfo (m.type);
        if (! info)
            return;
        BlockView b;
        b.id = m.id;
        b.type = m.type;
        b.title = upper (info->name);
        b.origin = info->origin;
        b.params = info->params;
        b.on = m.on;
        b.parent = parent;
        b.face = firstEight (b.params);
        if (info->origin == Origin::Modular)
        {
            b.face.clear();
            for (int i = 0; i < std::min (8, (int) b.params.size()); ++i)
                b.face.push_back (i);
        }
        v.push_back (std::move (b));
    };
    for (auto& m : c.chain)
    {
        if (m.type != "rack")
        {
            module (m, 0);
            continue;
        }
        BlockView b;
        b.id = m.id;
        b.type = m.type;
        b.title = upper (m.name);
        b.origin = Origin::RandomizerX;
        b.on = m.on;
        b.isRack = true;
        for (auto& f : m.face)
            if (f.first < (int) m.kids.size())
                if (const auto* info = findInfo (m.kids[(size_t) f.first].type))
                {
                    auto p = info->params[(size_t) f.second];
                    p.name = String (f.first + 1) + U8 ("·") + p.name;
                    b.face.push_back ((int) b.params.size());
                    b.params.push_back (p);
                }
        v.push_back (std::move (b));
        if (openRacks)
            for (auto& k : m.kids)
                module (k, m.id);
    }
    BlockView out;
    out.id = kOutBlock;
    out.title = "SORTIE";
    ParamInfo t;
    t.name = U8 ("Niveau");
    t.min = -30;
    t.max = 30;
    t.def = 0;
    t.unit = "dB";
    out.params.push_back (t);
    out.face = { 0 };
    v.push_back (std::move (out));
    return v;
}

static const ModuleInst* rackKid (const Construction& c, Target t, int& param)
{
    const auto* m = c.find (t.block);
    if (! m || m->type != "rack" || t.param < 0 || t.param >= (int) m->face.size())
        return nullptr;
    const auto f = m->face[(size_t) t.param];
    param = f.second;
    return f.first < (int) m->kids.size() ? &m->kids[(size_t) f.first] : nullptr;
}

float getParam (const Construction& c, Target t, int variant)
{
    auto at = [&] (const std::vector<float>& v)
    { return t.param >= 0 && t.param < (int) v.size() ? v[(size_t) t.param] : 0.0f; };
    if (t.block == kOscBlock)
        return at (c.osc);
    if (t.block == kZcrBlock)
        return at (c.zcr);
    if (t.block == kWaveBlock)
        return at (c.wave);
    if (t.block == kOutBlock)
        return c.trimDb;
    if (t.block == kMacroBlock)
        return t.param >= 0 && t.param < 4 ? c.macros[(size_t) t.param].value : 0;
    if (t.block >= kRxBlock && t.block < kFirstInst)
        return rxGet (c, t.block, t.param, variant);
    int p = 0;
    if (const auto* k = rackKid (c, t, p))
        return k->p[(size_t) p];
    if (const auto* m = c.find (t.block))
        return at (m->p);
    return 0;
}

void setParam (Construction& c, Target t, float value, int variant)
{
    auto put = [&] (std::vector<float>& v)
    {
        if (t.param >= 0 && t.param < (int) v.size())
            v[(size_t) t.param] = value;
    };
    if (t.block == kOscBlock)
    {
        if (t.param == opTypeA || t.param == opTypeB)
        {
            setOscType (c.osc, t.param, (int) std::lround (value));
            return;
        }
        put (c.osc);
    }
    else if (t.block == kZcrBlock)
        put (c.zcr);
    else if (t.block == kWaveBlock)
        put (c.wave);
    else if (t.block == kOutBlock)
        c.trimDb = value;
    else if (t.block == kMacroBlock)
    {
        if (t.param >= 0 && t.param < 4)
            c.macros[(size_t) t.param].value = value;
    }
    else if (t.block >= kRxBlock && t.block < kFirstInst)
        rxSet (c, t.block, t.param, value, variant);
    else
    {
        int p = 0;
        if (const auto* k = rackKid (c, t, p))
            const_cast<ModuleInst*> (k)->p[(size_t) p] = value;
        else if (auto* m = c.find (t.block))
            put (m->p);
    }
}

const ParamInfo* paramInfo (const std::vector<BlockView>& blocks, Target t)
{
    static const ParamInfo macro = []
    {
        ParamInfo p;
        p.name = "Macro";
        return p;
    }();
    if (t.block == kMacroBlock)
        return &macro;
    for (auto& b : blocks)
        if (b.id == t.block && t.param >= 0 && t.param < (int) b.params.size())
            return &b.params[(size_t) t.param];
    return nullptr;
}

bool lockable (const ParamInfo& p, Target t)
{
    if (p.rebuild || t.block == kOutBlock)
        return false;
    return ! (t.block == kOscBlock && (t.param == opTypeA || t.param == opTypeB));
}

SeqContext contextOf (const Project& p, int track)
{
    SeqContext s;
    const auto& c = p.tracks[(size_t) track].c;
    if (! c)
        return s;
    for (int t : rxHelpers (*c))
    {
        const bool ok = t >= 0 && t < kTracks && p.tracks[(size_t) t].c;
        s.helpers.push_back (ok ? p.tracks[(size_t) t].c->patterns[0] : Pattern());
    }
    for (int v = 0; v < kVariants; ++v)
        s.above[(size_t) v] = p.above (track, v);
    return s;
}

ModuleInst makeInst (Project& p, const String& type)
{
    ModuleInst m;
    m.id = p.nextId++;
    m.type = type;
    if (const auto* i = findInfo (type))
    {
        m.name = i->name;
        m.p = defaultsOf (i->params);
    }
    return m;
}

ModuleInst makeRack (Project& p, const juce::StringArray& types, const String& name)
{
    ModuleInst r;
    r.id = p.nextId++;
    r.type = "rack";
    r.name = name;
    for (auto& t : types)
        r.kids.push_back (makeInst (p, t));
    // les 8 commandes : a tour de role dans chaque brique
    std::vector<std::vector<int>> faces;
    for (auto& k : r.kids)
        if (const auto* i = findInfo (k.type))
            faces.push_back (firstEight (i->params));
        else
            faces.emplace_back();
    for (size_t round = 0; round < 8 && r.face.size() < 8; ++round)
        for (size_t k = 0; k < faces.size() && r.face.size() < 8; ++k)
            if (round < faces[k].size())
                r.face.emplace_back ((int) k, faces[k][round]);
    std::stable_sort (r.face.begin(), r.face.end());
    return r;
}

float lfoWave (int wave, double turns)
{
    const double x = turns - std::floor (turns);
    switch (wave)
    {
        case 1: return (float) (1 - 4 * std::abs (x - 0.5));
        case 2: return (float) (x * 2 - 1);
        case 3: return (float) (1 - x * 2);
        case 4: return x < 0.5 ? 1.0f : -1.0f;
        case 5:
        {
            const double r = std::sin (std::floor (turns) * 127.1 + 311.7) * 43758.5453;
            return (float) ((r - std::floor (r)) * 2 - 1);
        }
        default: return (float) std::sin (x * juce::MathConstants<double>::twoPi);
    }
}

// ====================================================================== moteur de la construction
ConstructionEngine::ConstructionEngine (const Construction& c, SeqContext ctx, double rate, int v, bool fill)
    : kind (c.source), sr (rate), context (std::move (ctx)), patterns (c.patterns), transpose (c.transpose),
      driven (c.driven || c.source != SourceKind::Rx), variant (v)
{
    const auto views = blocksOf (c);
    if (kind == SourceKind::Rx)
        rx = std::make_unique<RxSource> (c, sr, v);
    else
        modular = std::make_unique<ModularSource> (c, sr);
    auto add = [&] (const ModuleInst& m, int rack, bool on)
    {
        auto dsp = createModule (m.type, m.p);
        jassert (dsp != nullptr);
        if (! dsp)
            return;
        dsp->setOn (on && m.on);
        dsp->prepare (sr);
        units.push_back ({ m.id, rack, std::move (dsp) });
    };
    for (auto& m : c.chain)
        if (m.type == "rack")
        {
            RackRt r { m.id, {} };
            for (auto& f : m.face)
                r.face.emplace_back (f.first < (int) m.kids.size() ? m.kids[(size_t) f.first].id : -1, f.second);
            racks.push_back (std::move (r));
            for (auto& k : m.kids)
                add (k, m.id, m.on);
        }
        else
            add (m, 0, true);
    for (auto& l : c.lanes)
        if (const auto* i = paramInfo (views, l.target); i && ! l.points.empty() && l.target.block != kOutBlock)
            lanes.push_back ({ l.target, *i, l.points });
    for (size_t k = 0; k < 4; ++k)
        for (auto& t : c.macros[k].targets)
            if (const auto* i = paramInfo (views, t.t))
                macros[k].targets.emplace_back (t, *i);
    auto follow = [&] (Target t) // tout ce qu'un pas ou un LFO peut bouger, macros d'abord
    {
        for (auto& x : locks)
            if (x.t == t)
                return;
        const auto* i = paramInfo (views, t);
        if (! i || ! lockable (*i, t))
            return;
        LockRt x;
        x.t = t;
        x.info = *i;
        x.varies = t.block >= kRxBlock && t.block < kFirstInst && rxVaries (c, t.block, t.param);
        for (int k = 0; k < kVariants; ++k)
            x.base[(size_t) k] = getParam (c, t, k);
        x.last = x.base[(size_t) v];
        locks.insert (t.block == kMacroBlock ? locks.begin() : locks.end(), std::move (x));
    };
    for (auto& p : patterns)
    {
        for (int i = 0; i < p.length; ++i)
            for (int k = 0; k < p.steps[(size_t) i].locks; ++k)
                follow (p.steps[(size_t) i].lock[(size_t) k].t);
        if (p.lfo.active())
            follow (p.lfo.dest);
    }
    for (int k = 0; k < kVariants; ++k)
    {
        loops[(size_t) k] = c.loopLen16 (k);
        clips[(size_t) k] = c.clipLen16 (k, &context.above[(size_t) k]);
    }
    for (auto& h : context.helpers)
    {
        helperSeq.push_back (std::make_unique<SequencePlayer>());
        helperSeq.back()->setPattern (
            h, clipLength (h, h.lengthIn16() * std::max (1.0, std::ceil (64.0 / h.lengthIn16() - 1e-9)), nullptr));
    }
    sequence.setPattern (patterns[(size_t) v], clips[(size_t) v], &context.above[(size_t) v]);
    setFill (fill);
    loop16 = loops[(size_t) v];
    for (int k = 0; k < 4; ++k)
        if (c.macros[(size_t) k].value > 0)
            apply ({ kMacroBlock, k }, c.macros[(size_t) k].value);
}

ConstructionEngine::~ConstructionEngine () = default;

int ConstructionEngine::latency () const
{
    int n = 0;
    for (auto& u : units)
        n += u.dsp->latency();
    return n;
}

void ConstructionEngine::setVariant (int v, float glide)
{
    if (v == variant && glide <= 0)
        return;
    variant = v;
    sequence.setPattern (patterns[(size_t) v], clips[(size_t) v], &context.above[(size_t) v]);
    loop16 = loops[(size_t) v];
    if (rx)
        rx->setVariant (v, glide);
    // la voix RX rejoint d'elle-meme les valeurs de la nouvelle variante
    for (auto& x : locks)
    {
        x.locked = x.sliding = false;
        if (x.varies)
            x.last = x.base[(size_t) v];
    }
}

void ConstructionEngine::setPattern (int v, const Pattern& p)
{
    patterns[(size_t) v] = p;
    if (v == variant)
        sequence.setPattern (p, clips[(size_t) v], &context.above[(size_t) v]);
}

void ConstructionEngine::setFill (bool f)
{
    sequence.setFill (f);
    for (auto& h : helperSeq)
        h->setFill (f);
}

void ConstructionEngine::apply (Target t, float value)
{
    for (auto& x : locks)
        if (x.t == t)
        {
            if (x.varies)
                x.base[(size_t) variant] = value;
            else
                x.base.fill (value);
            if (x.locked)
                return; // le pas verrouille garde la main
            x.last = value;
            break;
        }
    send (t, value);
}

void ConstructionEngine::onStep (const StepEv& e)
{
    const auto& p = patterns[(size_t) variant];
    const auto& s = p.steps[(size_t) e.step];
    if (s.on)
    {
        // une nouvelle note rend leur valeur aux reglages non verrouilles ; un glisse en route va jusqu'au bout
        for (auto& x : locks)
            if (! (x.sliding && e.at < x.end - 1e-6))
                x.locked = x.sliding = false;
        if (p.lfo.mode != 0)
            lfoStart = e.at;
    }
    const double unit = 1.0 / speedFactor (p.speed);
    for (int i = 0; i < s.locks; ++i)
        for (auto& x : locks)
        {
            const auto& l = s.lock[(size_t) i];
            if (! (x.t == l.t))
                continue;
            x.locked = true;
            x.sliding = false;
            x.value = l.v;
            if (s.slide)
                for (int k = 1; k < p.length; ++k)
                    if (const auto& next = p.steps[(size_t) ((e.step + k) % p.length)]; next.findLock (l.t) >= 0)
                    {
                        x.sliding = true;
                        x.from = l.v;
                        x.to = next.lock[(size_t) next.findLock (l.t)].v;
                        x.begin = e.at;
                        x.end = e.at + k * unit;
                        break;
                    }
            break;
        }
}

void ConstructionEngine::overlay (double pos16)
{
    const auto& p = patterns[(size_t) variant];
    float wave = 0;
    if (p.lfo.active())
    {
        const double clip = clips[(size_t) variant],
                     from = p.lfo.mode == 0 ? std::floor (pos16 / clip) * clip : lfoStart;
        const double turns = std::max (0.0, pos16 - from) * speedFactor (p.speed) / lfoSteps (p.lfo.cycle);
        if (! (p.lfo.mode == 2 && turns >= 1))
            wave = lfoWave (p.lfo.wave, turns) * (float) p.lfo.depth / 100.0f;
    }
    for (auto& x : locks)
    {
        const bool moved = p.lfo.active() && p.lfo.dest == x.t;
        float want = x.base[(size_t) variant];
        if (x.locked || moved)
        {
            float n = x.locked ? x.value : x.info.toNorm (want);
            if (x.sliding)
                n = x.from
                    + (x.to - x.from)
                          * (float) juce::jlimit (0.0, 1.0, (pos16 - x.begin) / std::max (1e-6, x.end - x.begin));
            want = x.info.fromNorm (n + (moved ? wave : 0.0f));
        }
        if (want != x.last)
        {
            x.last = want;
            send (x.t, want);
        }
    }
}

void ConstructionEngine::send (Target t, float value)
{
    if (t.block == kMacroBlock)
    {
        if (t.param < 0 || t.param > 3)
            return;
        for (auto& [m, info] : macros[(size_t) t.param].targets)
            if (m.t.block != kMacroBlock)
                apply (m.t, info.fromNorm (m.lo + (m.hi - m.lo) * value));
        return;
    }
    if (t.block >= kOscBlock && t.block <= kWaveBlock)
    {
        if (modular)
            modular->setParam (t.param, value);
        return;
    }
    if (t.block >= kRxBlock && t.block < kFirstInst)
    {
        if (rx)
            rx->setParam (t.block, t.param, value);
        return;
    }
    for (auto& r : racks)
        if (r.id == t.block)
        {
            if (t.param < 0 || t.param >= (int) r.face.size())
                return;
            t = { r.face[(size_t) t.param].first, r.face[(size_t) t.param].second };
            break;
        }
    for (auto& u : units)
        if (u.id == t.block)
        {
            u.dsp->setParam (t.param, value);
            return;
        }
}

void ConstructionEngine::setParam (Target t, float value)
{
    apply (t, value);
}

void ConstructionEngine::playNote (NoteEv e)
{
    if (e.on)
    {
        gate = true;
        strike = strike || ! e.legato;
        velocity = e.vel;
        lastNote = e.note;
        soundingNote = e.note;
    }
    else if (e.note == soundingNote)
    {
        gate = false;
        soundingNote = -1;
    }
    if (rx)
        rx->note (e);
    else
        modular->note (e);
}

void ConstructionEngine::keyboard (int note, float vel, bool on)
{
    // derniere note prioritaire ; la note d'avant reprend si elle est encore tenue
    int at = -1;
    for (int i = 0; i < numKeys; ++i)
        if (heldKeys[i] == note)
            at = i;
    if (at >= 0)
    {
        for (int i = at; i + 1 < numKeys; ++i)
            heldKeys[i] = heldKeys[i + 1];
        --numKeys;
    }
    if (on)
    {
        const int old = numKeys > 0 ? heldKeys[numKeys - 1] : -1;
        if (numKeys < 8)
            heldKeys[numKeys++] = note;
        playNote ({ 0, note, vel, true, old >= 0 });
    }
    else if (numKeys > 0 && soundingNote == note)
    {
        playNote ({ 0, heldKeys[numKeys - 1], velocity, true, true });
    }
    else
        playNote ({ 0, note, 0, false, false });
}

void ConstructionEngine::process (float* l, float* r, int n, double pos16, double bpm, bool playing)
{
    const double inc = playing ? bpm / (15.0 * sr) : 0.0;
    for (int done = 0; done < n; done += kBlock)
    {
        const int k = std::min (kBlock, n - done);
        block (l + done, r + done, k, pos16 + done * inc, bpm, playing);
    }
}

void ConstructionEngine::block (float* l, float* r, int n, double pos16, double bpm, bool playing)
{
    if (playing && ! lanes.empty())
    {
        const double x = pos16 / loop16;
        const float f = (float) (x - std::floor (x));
        for (auto& a : lanes)
        {
            float y = a.pts.back().y;
            if (f <= a.pts.front().x)
                y = a.pts.front().y;
            else
                for (size_t i = 1; i < a.pts.size(); ++i)
                    if (f < a.pts[i].x)
                    {
                        const auto p = a.pts[i - 1], q = a.pts[i];
                        y = p.y + (q.y - p.y) * (f - p.x) / std::max (1e-6f, q.x - p.x);
                        break;
                    }
            apply (a.t, a.info.fromNorm (y));
        }
    }
    strike = false;
    NoteEv ev[24];
    for (size_t h = 0; h < helperSeq.size(); ++h)
    {
        const int c = helperSeq[h]->process (pos16, n, sr, bpm, playing, ev, 24);
        for (int i = 0; i < c; ++i)
            if (rx)
                rx->helperNote ((int) h, ev[i]);
    }
    StepEv hits[16];
    int fired = 0;
    int count = sequence.process (pos16, n, sr, bpm, playing, ev, 24, hits, 16, &fired);
    if (! driven)
        count = 0; // son tenu par son module : les pas ne servent qu'aux locks et au LFO
    if (! locks.empty())
    {
        for (int i = 0; i < fired; ++i)
            onStep (hits[i]);
        if (playing)
            overlay (pos16);
    }
    if (! transpose.empty() && count > 0)
    {
        // une note garde sa hauteur jusqu'a sa fin : on transpose le depart et on retrouve la fin
        const int bar = (int) std::floor (pos16 / 16.0 + 1e-6);
        const int semis =
            transpose[(size_t) (((bar % (int) transpose.size()) + (int) transpose.size()) % (int) transpose.size())];
        for (int i = 0; i < count; ++i)
            if (ev[i].on)
                ev[i].note = juce::jlimit (0, 127, ev[i].note + semis);
            else
                ev[i].note = soundingNote >= 0 ? soundingNote : ev[i].note;
    }
    if (rx)
    {
        for (int i = 0; i < count; ++i)
            playNote (ev[i]);
    }
    else
    {
        int from = 0;
        for (int i = 0; i < count; ++i)
        {
            if (ev[i].offset > from)
            {
                modular->process (l + from, r + from, ev[i].offset - from, bpm);
                from = ev[i].offset;
            }
            playNote (ev[i]);
        }
        if (from < n)
            modular->process (l + from, r + from, n - from, bpm);
    }
    BlockCtx c;
    c.sr = sr;
    c.bpm = bpm;
    c.pos16 = pos16;
    c.playing = playing;
    c.gate = driven ? gate : playing;
    c.strike = strike;
    c.noteHz = 440.0 * std::exp2 ((lastNote - 69) / 12.0);
    c.velocity = velocity;
    if (rx)
        rx->process (l, r, n, c);
    for (auto& u : units)
        u.dsp->process (l, r, n, c);
    for (int i = 0; i < n; ++i)
    {
        fade = std::min (1.0f, fade + 1.0f / (0.004f * (float) sr));
        if (! std::isfinite (l[i]) || ! std::isfinite (r[i]))
            l[i] = r[i] = 0;
        l[i] = juce::jlimit (-8.0f, 8.0f, l[i]) * fade;
        r[i] = juce::jlimit (-8.0f, 8.0f, r[i]) * fade;
    }
}

// ====================================================================== rendu
float levelTarget (const String& role)
{
    // cibles de RANDOMIZER X (ProcMixer) ; cymbales et effets, trop rares pour etre mesures, restent bas
    static const std::map<String, float> t { { "KICK", -11.f }, { "SNARE", -18.f }, { "CLAP", -18.f }, { "HAT", -23.f },
        { "PERC", -20.f }, { "BASS", -15.f }, { "LEAD", -20.f }, { "CHORD", -21.f }, { "PAD", -21.f },
        { "ATMOS", -25.f }, { "DRONE", -23.f } };
    const auto it = t.find (role);
    return it == t.end() ? -26.0f : it->second;
}

AssetPtr renderAsset (const RenderRequest& q, const std::atomic<bool>& cancel)
{
    const double t0 = juce::Time::getMillisecondCounterHiRes();
    const bool transition = q.from >= 0;
    ConstructionEngine e (*q.c, q.context, q.sr, transition ? q.from : q.variant, q.fill);
    auto a = std::make_shared<AudioAsset>();
    a->rate = q.sr;
    a->bpm = q.bpm;
    a->key = q.key;
    a->len16 = transition ? q.glideBars * 16.0 : e.loopLen();
    const double perSample = q.bpm / (15.0 * q.sr);
    const int frames = (int) std::llround (a->len16 / perSample);
    const int xf = transition ? 0 : (int) (0.02 * q.sr);
    const int lat = e.latency();
    // mise en route : assez pour charger les queues d'effets et les filtres
    const double pre16 = transition ? 32.0 : std::min (a->len16, 32.0);
    const double at16 = transition ? 256.0 + (q.atBar % 16) * 16.0
                                   : std::max (16.0, a->len16) * std::ceil (pre16 / std::max (16.0, a->len16));
    const double start16 = at16 - pre16;
    float l[256], r[256];
    int left = (int) std::llround (pre16 / perSample);
    int done = 0;
    auto next = [&] (int n)
    {
        e.process (l, r, n, start16 + done * perSample, q.bpm, true);
        done += n;
    };
    while (left > 0)
    {
        if (cancel)
            return nullptr;
        const int n = std::min (256, left);
        next (n);
        left -= n;
    }
    if (transition)
        e.setVariant (q.variant, (float) q.glideBars);
    int skip = lat;
    while (skip > 0)
    {
        const int n = std::min (256, skip);
        next (n);
        skip -= n;
    }
    juce::AudioBuffer<float> buf (2, frames + xf);
    for (int w = 0; w < frames + xf;)
    {
        if (cancel)
            return nullptr;
        const int n = std::min (256, frames + xf - w);
        next (n);
        buf.copyFrom (0, w, l, n);
        buf.copyFrom (1, w, r, n);
        w += n;
    }
    // raccord de la boucle : la suite naturelle de la fin glisse vers le debut
    for (int ch = 0; ch < 2; ++ch)
    {
        float* d = buf.getWritePointer (ch);
        for (int i = 0; i < xf; ++i)
        {
            const float t = (float) i / (float) xf;
            d[i] = d[frames + i] * (1 - t) + d[i] * t;
        }
    }
    a->audio.setSize (2, frames);
    double sum = 0;
    float peak = 0;
    for (int ch = 0; ch < 2; ++ch)
    {
        a->audio.copyFrom (ch, 0, buf, ch, 0, frames);
        const float* d = a->audio.getReadPointer (ch);
        for (int i = 0; i < frames; ++i)
            sum += (double) d[i] * d[i];
        peak = std::max (peak, a->audio.getMagnitude (ch, 0, frames));
    }
    a->rmsDb = (float) (10.0 * std::log10 (sum / (2.0 * frames) + 1e-12));
    a->peakDb = juce::Decibels::gainToDecibels (peak, -120.0f);
    a->renderSeconds = (juce::Time::getMillisecondCounterHiRes() - t0) / 1000.0;
    return a;
}
} // namespace proteon
