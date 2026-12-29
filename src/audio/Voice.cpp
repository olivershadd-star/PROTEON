#include "Voice.h"

namespace proteon
{
SeqContext contextOf (const Project& p, int track)
{
    SeqContext s;
    const auto& c = p.tracks[(size_t) track].c;
    if (! c)
        return s;
    for (int t : rxHelpers (*c))
    {
        Neighbour h;
        if (t >= 0 && t < kTracks && p.tracks[(size_t) t].c)
        {
            const auto& other = *p.tracks[(size_t) t].c;
            const auto listened = p.above (t, 0);
            h = { other.patterns[0], other.clipLen16 (0, &listened) };
        }
        s.helpers.push_back (std::move (h));
    }
    for (int v = 0; v < kVariants; ++v)
        s.above[(size_t) v] = p.above (track, v);
    return s;
}

// ====================================================================== moteur de la construction
ConstructionEngine::ConstructionEngine (const Construction& c, SeqContext ctx, double rate, int v, bool fill)
    : kind (c.source), sr (rate), context (std::move (ctx)), patterns (c.patterns), transpose (c.transpose),
      tune (c.tune), life (c.life), driven (c.driven || c.source != SourceKind::Rx), variant (v)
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
    for (size_t k = 0; k < kMacros; ++k)
    {
        macros[k].motion = c.macros[k];
        for (auto& t : c.macros[k].targets)
            if (const auto* i = paramInfo (views, t.t))
                macros[k].targets.emplace_back (t, *i);
    }
    // tout ce qu'un pas, un LFO ou la Vie peut bouger, macros d'abord
    auto follow = [&] (Target t, float drifting = 0)
    {
        for (auto& x : locks)
            if (x.t == t)
            {
                x.life = std::max (x.life, drifting);
                return;
            }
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
        x.life = drifting;
        x.seed = (juce::uint32) (t.block * 131 + t.param) * 2654435761u;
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
    if (life.active())
        for (auto& b : views)
        {
            if (b.id == kOutBlock || b.isRack || b.title == "SORTIE RX")
                continue;
            if (const auto* m = findInfo (b.type); m && m->category == U8 ("Séquenceur"))
                continue;
            const float reach = 0.16f * life.amount * (b.isSource ? life.source : life.modules);
            for (int k : b.face)
                if (const float w = reach * lifeWeight (b.params[(size_t) k]); w > 0)
                    follow ({ b.id, k }, w);
        }
    for (int k = 0; k < kVariants; ++k)
    {
        loops[(size_t) k] = c.loopLen16 (k);
        clips[(size_t) k] = c.clipLen16 (k, &context.above[(size_t) k]);
    }
    for (auto& h : context.helpers)
    {
        helperSeq.push_back (std::make_unique<SequencePlayer>());
        helperSeq.back()->setPattern (h.pattern, h.clip16);
    }
    sequence.setPattern (patterns[(size_t) v], clips[(size_t) v], &context.above[(size_t) v]);
    setFill (fill);
    loop16 = loops[(size_t) v];
    for (int k = 0; k < kMacros; ++k)
        if (c.macros[(size_t) k].value > 0)
            apply ({ kMacroBlock, k }, c.macros[(size_t) k].value);
}

ConstructionEngine::~ConstructionEngine() = default;

int ConstructionEngine::latency() const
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
        if (x.locked || moved || x.life > 0)
        {
            float n = x.locked ? x.value : x.info.toNorm (want);
            if (x.sliding)
                n = x.from
                    + (x.to - x.from)
                          * (float) juce::jlimit (0.0, 1.0, (pos16 - x.begin) / std::max (1e-6, x.end - x.begin));
            // un reglage pose a zero reste a zero : la Vie n'allume rien
            want = x.info.fromNorm (n + (moved ? wave : 0.0f) + (n > 0 ? x.drift : 0.0f));
        }
        if (want != x.last)
        {
            x.last = want;
            send (x.t, want);
        }
    }
}

// La Vie avance par pas de quatre blocs : ses mouvements durent des secondes
void ConstructionEngine::drift (double pos16, double bpm)
{
    if (! life.active() || lifeTick++ % 4 != 0)
        return;
    const double clip = clips[(size_t) variant], x = inClip (pos16) / clip;
    const int turns = std::max (2, (int) std::lround (clip * 15 / bpm / life.seconds));
    for (auto& l : locks)
        if (l.life > 0)
            l.drift = l.life * (float) lifeValue (life.character, l.seed, x, turns);
}

void ConstructionEngine::moveMacros (double pos16, bool playing)
{
    for (int k = 0; k < kMacros; ++k)
    {
        auto& m = macros[(size_t) k];
        if (m.targets.empty() || ! m.motion.moves())
            continue;
        if (playing)
            apply ({ kMacroBlock, k }, m.motion.at (inClip (pos16)));
        else if (m.moving)
            apply ({ kMacroBlock, k }, m.motion.value); // a l'arret, elle reprend son potard
        m.moving = playing;
    }
}

void ConstructionEngine::send (Target t, float value)
{
    if (t.block == kMacroBlock)
    {
        if (t.param < 0 || t.param >= kMacros)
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
    if (t.block == kMacroBlock && t.param >= 0 && t.param < kMacros)
    {
        // le potard d'un macro qui bouge : milieu de son LFO, ou valeur retrouvee a l'arret
        auto& m = macros[(size_t) t.param];
        m.motion.value = value;
        if (m.motion.moves() && m.moving)
            return;
    }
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
    note = juce::jlimit (0, 127, note + tune);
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
    moveMacros (pos16, playing);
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
        {
            drift (pos16, bpm);
            overlay (pos16);
        }
    }
    if ((! transpose.empty() || tune != 0) && count > 0)
    {
        // une note garde sa hauteur jusqu'a sa fin : on transpose le depart et on retrouve la fin
        const int bar = (int) std::floor (pos16 / 16.0 + 1e-6);
        const int many = (int) transpose.size();
        const int semis = tune + (many ? transpose[(size_t) (((bar % many) + many) % many)] : 0);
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

} // namespace proteon
