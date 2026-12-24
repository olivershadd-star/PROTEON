#include "Audio.h"

namespace proteon
{
AudioCore::AudioCore ()
{
    for (auto& w : wanted)
        w = -1;
    for (auto& s : sounding)
        s = -1;
    for (auto& p : peaks)
        p = 0.0f;
    for (auto& p : masterPeak)
        p = 0.0f;
    armed.fill (-1);
}

void AudioCore::prepare (double s)
{
    sr = s;
    master.prepare (s);
}

// ---------------------------------------------------------------------- interface
void AudioCore::setLive (std::unique_ptr<ConstructionEngine> e, int track, int variant)
{
    if (! e)
    {
        stopLive = true;
        return;
    }
    stopLive = false;
    nextLive = track;
    nextLiveVariant = variant;
    live.publish (e.release());
}

void AudioCore::liveParam (Target t, float v)
{
    const auto s = fifo.write (1);
    if (s.blockSize1 > 0)
        cmds[(size_t) s.startIndex1] = { 0, t.block, t.param, v };
}

void AudioCore::uiKey (int note, float vel, bool on)
{
    const auto s = fifo.write (1);
    if (s.blockSize1 > 0)
        cmds[(size_t) s.startIndex1] = { on ? 1 : 2, note, 0, vel };
}

void AudioCore::livePattern (int v, const Pattern& p)
{
    const juce::SpinLock::ScopedLockType g (patternLock);
    patternIn = p;
    patternVariant = v;
}

void AudioCore::collect ()
{
    plan.collect();
    buses.collect();
    live.collect();
}

// ---------------------------------------------------------------------- fil audio
void AudioCore::keyboard (int note, float vel, bool on)
{
    played (note, vel, on);
    if (auto* e = live.current())
        e->keyboard (note, vel, on);
}

void AudioCore::played (int note, float vel, bool on)
{
    if (! recording || ! wasPlaying)
        return;
    const auto s = recFifo.write (1);
    if (s.blockSize1 > 0)
        recs[(size_t) s.startIndex1] = { note, vel, on, position };
}

bool AudioCore::popPlayed (Played& p)
{
    const auto s = recFifo.read (1);
    if (s.blockSize1 == 0)
        return false;
    p = recs[(size_t) s.startIndex1];
    return true;
}

const AudioAsset* AudioCore::clipOf (int t, int v) const
{
    const auto* p = plan.current();
    if (! p || v < 0)
        return nullptr;
    const auto* f = fillNow ? p->fills[(size_t) t][(size_t) v].get() : nullptr;
    return f ? f : p->clips[(size_t) t][(size_t) v].get();
}

void AudioCore::start (int t, const AudioAsset* a, int variant, double origin)
{
    auto& v = voices[(size_t) t];
    if (v[0].a == a && v[0].goal > 0 && v[0].origin == origin)
        return;
    if (v[0].g > 0)
        std::swap (v[0], v[1]);
    v[1].goal = 0;
    v[0] = {};
    if (a && a->audio.getNumSamples() > 0)
    {
        v[0].a = a;
        v[0].goal = 1;
        v[0].variant = variant;
        v[0].origin = origin;
    }
}

void AudioCore::barChange (juce::int64 bar)
{
    const auto* p = plan.current();
    if (arrangement)
        for (int t = 0; t < kTracks; ++t)
        {
            int want = -1;
            const AudioAsset* a = nullptr;
            double origin = 0;
            if (p && bar >= 0 && bar < (juce::int64) p->bars[(size_t) t].size())
            {
                want = p->bars[(size_t) t][(size_t) bar];
                if (want >= 0)
                    a = clipOf (t, want);
                for (auto& x : p->transitions[(size_t) t])
                    if (x.asset && bar >= x.bar && bar < x.bar + x.len)
                    {
                        a = x.asset.get();
                        origin = x.bar * 16.0;
                    }
            }
            armed[(size_t) t] = want;
            start (t, a, want, origin);
            if (t == liveNow && want >= 0 && want != liveVariant)
                if (auto* e = live.current())
                {
                    liveVariant = want;
                    e->setVariant (want);
                }
        }
    else
        for (int t = 0; t < kTracks; ++t)
        {
            armed[(size_t) t] = wanted[(size_t) t].load();
            const int v = armed[(size_t) t];
            start (t, clipOf (t, v), v, 0);
        }
}

void AudioCore::playVoice (Voice& v, float* l, float* r, int n, double pos, double tempo)
{
    if (! v.a)
        return;
    const auto& b = v.a->audio;
    const int frames = b.getNumSamples();
    const double perSample = tempo / (15.0 * sr);
    const double inc = perSample / v.a->len16 * frames;
    double at = (pos - v.origin) / v.a->len16;
    at = (at - std::floor (at)) * frames;
    const float step = 1.0f / (0.005f * (float) sr);
    const float *sl = b.getReadPointer (0), *srr = b.getReadPointer (1);
    const bool exact = std::abs (inc - 1.0) < 1e-4;
    if (v.cursor < 0 || std::abs (v.cursor - at) > 2.0)
        v.cursor = exact ? std::floor (at + 0.5) : at;
    for (int i = 0; i < n; ++i)
    {
        v.g += juce::jlimit (-step, step, v.goal - v.g);
        while (v.cursor >= frames)
            v.cursor -= frames;
        const int i1 = (int) v.cursor;
        if (exact)
        {
            l[i] += sl[i1] * v.g;
            r[i] += srr[i1] * v.g;
        }
        else
        {
            // tempo different de celui du rendu : lecture a vitesse variable en attendant le nouveau rendu
            const float f = (float) (v.cursor - i1);
            const int i0 = (i1 + frames - 1) % frames, i2 = (i1 + 1) % frames, i3 = (i1 + 2) % frames;
            auto h = [f, i0, i1, i2, i3] (const float* s)
            {
                const float c1 = 0.5f * (s[i2] - s[i0]), c2 = s[i0] - 2.5f * s[i1] + 2 * s[i2] - 0.5f * s[i3],
                            c3 = 0.5f * (s[i3] - s[i0]) + 1.5f * (s[i1] - s[i2]);
                return ((c3 * f + c2) * f + c1) * f + s[i1];
            };
            l[i] += h (sl) * v.g;
            r[i] += h (srr) * v.g;
        }
        v.cursor += exact ? 1.0 : inc;
    }
    if (v.goal == 0 && v.g <= 0)
        v = {};
}

void AudioCore::process (float* l, float* r, int n)
{
    const auto t0 = juce::Time::getHighResolutionTicks();
    std::fill (l, l + n, 0.0f);
    std::fill (r, r + n, 0.0f);
    if (plan.poll())
    {
        const auto* p = plan.current();
        // les clips remplaces passent en fondu ; les anciens restent en memoire tant que l'interface n'a pas vu ce numero
        for (int t = 0; t < kTracks; ++t)
        {
            auto& v = voices[(size_t) t][0];
            if (v.origin != 0)
                continue;
            const int want = armed[(size_t) t];
            const auto* a = clipOf (t, want);
            if (a != v.a && wasPlaying)
                start (t, a, want, 0);
        }
        seenPlan = p->serial;
    }
    if (const bool f = fill.load(); f != fillNow)
    {
        // FILL : chaque piste passe aussitot sur sa boucle de fill, a la meme place dans la mesure
        fillNow = f;
        for (int t = 0; t < kTracks; ++t)
            if (wasPlaying && voices[(size_t) t][0].a && voices[(size_t) t][0].origin == 0 && armed[(size_t) t] >= 0)
                start (t, clipOf (t, armed[(size_t) t]), armed[(size_t) t], 0);
    }
    buses.poll();
    if (live.poll())
    {
        liveNow = nextLive.load();
        liveVariant = nextLiveVariant.load();
        liveTailL += liveLastL;
        liveTailR += liveLastR;
        liveTrack = liveNow;
    }
    if (stopLive.exchange (false))
    {
        live.drop();
        liveTailL += liveLastL;
        liveTailR += liveLastR;
        liveLastL = liveLastR = 0;
        liveNow = -1;
        liveTrack = -1;
    }
    {
        const auto s = fifo.read (fifo.getNumReady());
        auto run = [this] (const Cmd& c)
        {
            auto* e = live.current();
            if (! e)
                return;
            if (c.kind == 0)
                e->setParam ({ c.a, c.b }, c.v);
            else
            {
                played (c.a, c.v, c.kind == 1);
                e->keyboard (c.a, c.v, c.kind == 1);
            }
        };
        for (int i = 0; i < s.blockSize1; ++i)
            run (cmds[(size_t) (s.startIndex1 + i)]);
        for (int i = 0; i < s.blockSize2; ++i)
            run (cmds[(size_t) (s.startIndex2 + i)]);
    }
    {
        const juce::SpinLock::ScopedTryLockType g (patternLock);
        if (g.isLocked() && patternVariant >= 0)
        {
            if (auto* e = live.current())
                e->setPattern (patternVariant, patternIn);
            patternVariant = -1;
        }
    }
    if (const double s = seekTo.exchange (-1); s >= 0)
    {
        position = s;
        lastBar = -1;
        for (auto& t : voices)
            for (auto& v : t)
                if (v.a)
                    v.goal = 0;
    }

    const bool play = playing.load();
    if (play && ! wasPlaying)
        lastBar = -1;
    if (! play && wasPlaying)
        for (auto& t : voices)
            for (auto& v : t)
                v.goal = 0;
    wasPlaying = play;

    int done = 0;
    while (done < n)
    {
        int k = std::min (kChunk, n - done);
        if (play)
        {
            const double per = bpm.load() / (15.0 * sr);
            juce::int64 bar = (juce::int64) std::floor (position / 16.0 + 1e-7);
            if (arrangement)
            {
                const auto* p = plan.current();
                const int len = p ? p->length : 64;
                const int a = loopStart.load(), b = loopEnd.load();
                const int from = b > a ? a : 0, to = b > a ? std::min (b, len) : len;
                if (bar >= to || bar < from)
                {
                    position = from * 16.0;
                    bar = from;
                    lastBar = -1;
                }
            }
            if (bar != lastBar)
            {
                lastBar = bar;
                barChange (bar);
            }
            const double left = ((double) (bar + 1) * 16.0 - position) / per;
            k = std::max (1, std::min (k, (int) std::ceil (left - 1e-6)));
        }
        chunk (l + done, r + done, k);
        if (play)
            position += k * bpm.load() / (15.0 * sr);
        done += k;
    }
    pos16 = position;
    for (int t = 0; t < kTracks; ++t)
    {
        const auto& v = voices[(size_t) t][0];
        sounding[(size_t) t] = play ? (t == liveNow ? liveVariant : (v.a ? v.variant : -1)) : -1;
    }
    const double used = juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - t0) * sr / n;
    cpu = cpu.load() * 0.95f + 0.05f * (float) used;
    cpuMax = std::max (cpuMax.load() * 0.9995f, (float) used);
}

void AudioCore::chunk (float* l, float* r, int n)
{
    const double tempo = bpm.load();
    const bool play = wasPlaying;
    for (int b = 0; b < 2; ++b)
    {
        std::fill (bl[b], bl[b] + n, 0.0f);
        std::fill (br[b], br[b] + n, 0.0f);
    }
    const float smooth = 1.0f - std::exp (-1.0f / (0.006f * (float) sr));
    for (int t = 0; t < kTracks; ++t)
    {
        const auto k = (size_t) t;
        auto& v = voices[k];
        const bool isLive = t == liveNow && live.current() != nullptr;
        if (! v[0].a && ! v[1].a && ! isLive && peaks[k * 2].load() < 1e-5f && ! (std::abs (liveTailL) > 1e-6f))
            continue;
        std::fill (tl, tl + n, 0.0f);
        std::fill (tr, tr + n, 0.0f);
        if (isLive)
        {
            for (auto& x : v)
                x.goal = 0; // le clip laisse sa place a la construction en direct
            live.current()->setFill (fillNow);
            live.current()->process (tl, tr, n, position, tempo, play);
            liveLastL = tl[n - 1];
            liveLastR = tr[n - 1];
        }
        else if (play && armed[k] >= 0 && v[0].a && v[0].goal == 0)
            v[0].goal = 1;
        for (auto& x : v)
            playVoice (x, tl, tr, n, position, tempo);
        const auto& m = mix[k];
        const float g = m.audible ? m.gain.load() : 0.0f, p = m.pan;
        const float wl = g * (p > 0 ? 1 - p : 1), wr = g * (p < 0 ? 1 + p : 1), wa = m.sendA, wb = m.sendB;
        float pl = 0, pr = 0;
        for (int i = 0; i < n; ++i)
        {
            gl[k] += smooth * (wl - gl[k]);
            gr[k] += smooth * (wr - gr[k]);
            sa[k] += smooth * (wa - sa[k]);
            sb[k] += smooth * (wb - sb[k]);
            const float a = tl[i] * gl[k], b = tr[i] * gr[k];
            pl = std::max (pl, std::abs (a));
            pr = std::max (pr, std::abs (b));
            l[i] += a;
            r[i] += b;
            bl[0][i] += a * sa[k];
            br[0][i] += b * sa[k];
            bl[1][i] += a * sb[k];
            br[1][i] += b * sb[k];
        }
        const float fall = std::exp (-(float) n / (0.25f * (float) sr));
        peaks[k * 2] = std::max (pl, peaks[k * 2].load() * fall);
        peaks[k * 2 + 1] = std::max (pr, peaks[k * 2 + 1].load() * fall);
    }
    const float tail = std::exp (-1.0f / (0.004f * (float) sr));
    if (std::abs (liveTailL) + std::abs (liveTailR) > 1e-6f)
        for (int i = 0; i < n; ++i)
        {
            l[i] += liveTailL * 0.3f;
            r[i] += liveTailR * 0.3f;
            liveTailL *= tail;
            liveTailR *= tail;
        }
    else
        liveTailL = liveTailR = 0;
    if (auto* b = buses.current())
    {
        BlockCtx c;
        c.sr = sr;
        c.bpm = tempo;
        c.playing = play;
        for (int k = 0; k < 2; ++k)
        {
            if (! b->fx[(size_t) k])
                continue;
            for (int d = 0; d < n; d += kBlock)
            {
                c.pos16 = position + d * tempo / (15.0 * sr);
                b->fx[(size_t) k]->process (bl[k] + d, br[k] + d, std::min (kBlock, n - d), c);
            }
            const float g = b->gain[(size_t) k];
            for (int i = 0; i < n; ++i)
            {
                l[i] += bl[k][i] * g;
                r[i] += br[k][i] * g;
            }
        }
    }
    const float want = (float) masterGain.load();
    for (int i = 0; i < n; ++i)
    {
        mg += smooth * (want - mg);
        l[i] *= mg;
        r[i] *= mg;
    }
    master.process (l, r, n, limiter);
    reduction = master.reductionDb();
    if (metronome && play)
    {
        const double per = tempo / (15.0 * sr);
        for (int i = 0; i < n; ++i)
        {
            const double p = position + i * per;
            if (std::floor (p / 4.0) != std::floor ((p - per) / 4.0))
            {
                clickEnv = 0.25f;
                clickPhase = 0;
                clickHz = std::fmod (p, 16.0) < 1.0 ? 1600.0f : 1000.0f;
            }
            clickPhase += clickHz / (float) sr;
            const float s = std::sin (clickPhase * juce::MathConstants<float>::twoPi) * clickEnv;
            clickEnv *= std::exp (-1.0f / (0.012f * (float) sr));
            l[i] += s;
            r[i] += s;
        }
    }
    float pl = 0, pr = 0;
    for (int i = 0; i < n; ++i)
    {
        pl = std::max (pl, std::abs (l[i]));
        pr = std::max (pr, std::abs (r[i]));
    }
    const float fall = std::exp (-(float) n / (0.25f * (float) sr));
    masterPeak[0] = std::max (pl, masterPeak[0].load() * fall);
    masterPeak[1] = std::max (pr, masterPeak[1].load() * fall);
}
} // namespace proteon
