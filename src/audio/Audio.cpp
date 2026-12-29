#include "Audio.h"

namespace proteon
{
AudioCore::AudioCore()
{
    for (auto& w : wanted)
        w = -1;
    for (auto& s : sounding)
        s = -1;
    for (auto& p : peaks)
        p = 0.0f;
    for (auto& p : masterPeak)
        p = 0.0f;
    for (auto& p : returnPeaks)
        p = 0.0f;
    for (auto& x : scope)
        x = 0.0f;
    clearHolds();
    armed.fill (-1);
}

void AudioCore::prepare (double s)
{
    sr = s;
    master.prepare (s);
    wholeTone.prepare (s);
    glueFx.prepare (s);
    for (auto& t : tones)
        t.prepare (s);
    for (auto& t : returnTones)
        t.prepare (s);
}

// ---------------------------------------------------------------------- reglages de la table
void AudioCore::Mix::setTone (const Tone& t)
{
    lowCut = t.lowCut;
    highCut = t.highCut;
    low = t.low;
    mid = t.mid;
    high = t.high;
}

Tone AudioCore::Mix::tone() const
{
    return { lowCut, highCut, low, mid, high };
}

void AudioCore::Mix::copy (const Mix& o)
{
    gain = o.gain.load();
    fader = o.fader.load();
    pan = o.pan.load();
    sendA = o.sendA.load();
    sendB = o.sendB.load();
    audible = o.audible.load();
    setTone (o.tone());
}

void AudioCore::copyConsole (const AudioCore& o)
{
    for (size_t t = 0; t < kTracks; ++t)
        mix[t].copy (o.mix[t]);
    for (size_t k = 0; k < 2; ++k)
        returns[k].copy (o.returns[k]);
    whole.copy (o.whole);
    glue = o.glue.load();
    masterGain = o.masterGain.load();
    limiter = o.limiter.load();
    limiterLoud = o.limiterLoud.load();
    ceilingDb = o.ceilingDb.load();
    pushDb = o.pushDb.load();
}

void AudioCore::clearHolds()
{
    for (auto& h : hold)
        h = 0.0f;
    for (auto& h : returnHold)
        h = 0.0f;
    masterHold = 0.0f;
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

void AudioCore::collect()
{
    plan.collect();
    buses.collect();
    live.collect();
    preview.collect();
}

void AudioCore::setPreview (std::unique_ptr<Preview> p)
{
    stopPreview = p == nullptr;
    if (p)
        preview.publish (p.release());
}

void AudioCore::controller (int cc, int channel, float value)
{
    const auto s = ccFifo.write (1);
    if (s.blockSize1 > 0)
        ccs[(size_t) s.startIndex1] = { cc, channel, value };
}

bool AudioCore::popTurned (Turned& x)
{
    const auto s = ccFifo.read (1);
    if (s.blockSize1 == 0)
        return false;
    x = ccs[(size_t) s.startIndex1];
    return true;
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

// ====================================================================== un bloc audio
void AudioCore::process (float* l, float* r, int n)
{
    const auto t0 = juce::Time::getHighResolutionTicks();
    std::fill (l, l + n, 0.0f);
    std::fill (r, r + n, 0.0f);
    takePlan();
    takeFill();
    buses.poll();
    takeLive();
    takeCommands();
    takePattern();
    takeTransport();
    for (int done = 0; done < n;)
    {
        const int k = untilBarEnd (std::min (kChunk, n - done));
        chunk (l + done, r + done, k);
        if (wasPlaying)
            position += k * bpm.load() / (15.0 * sr);
        done += k;
    }
    report (n, juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - t0));
}

void AudioCore::takePlan()
{
    if (! plan.poll())
        return;
    // les clips remplaces passent en fondu ; les anciens restent en memoire tant que l'interface n'a pas vu ce numero
    for (int t = 0; t < kTracks; ++t)
    {
        const auto& v = voices[(size_t) t][0];
        if (v.origin != 0)
            continue;
        const int want = armed[(size_t) t];
        const auto* a = clipOf (t, want);
        if (a != v.a && wasPlaying)
            start (t, a, want, 0);
    }
    seenPlan = plan.current()->serial;
}

void AudioCore::takeFill()
{
    const bool f = fill.load();
    if (f == fillNow)
        return;
    // chaque piste passe aussitot sur sa boucle de fill, a la meme place dans la mesure
    fillNow = f;
    if (! wasPlaying)
        return;
    for (int t = 0; t < kTracks; ++t)
    {
        const auto& v = voices[(size_t) t][0];
        const int now = armed[(size_t) t];
        if (v.a && v.origin == 0 && now >= 0)
            start (t, clipOf (t, now), now, 0);
    }
}

void AudioCore::takeLive()
{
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
}

void AudioCore::takeCommands()
{
    const auto s = fifo.read (fifo.getNumReady());
    auto run = [this] (const Cmd& c)
    {
        auto* e = live.current();
        if (! e)
            return;
        if (c.kind == 0)
        {
            e->setParam ({ c.a, c.b }, c.v);
            return;
        }
        played (c.a, c.v, c.kind == 1);
        e->keyboard (c.a, c.v, c.kind == 1);
    };
    for (int i = 0; i < s.blockSize1; ++i)
        run (cmds[(size_t) (s.startIndex1 + i)]);
    for (int i = 0; i < s.blockSize2; ++i)
        run (cmds[(size_t) (s.startIndex2 + i)]);
}

void AudioCore::takePattern()
{
    const juce::SpinLock::ScopedTryLockType g (patternLock);
    if (! g.isLocked() || patternVariant < 0)
        return;
    if (auto* e = live.current())
        e->setPattern (patternVariant, patternIn);
    patternVariant = -1;
}

void AudioCore::takeTransport()
{
    auto fadeAll = [this] (bool onlySounding)
    {
        for (auto& t : voices)
            for (auto& v : t)
                if (v.a || ! onlySounding)
                    v.goal = 0;
    };
    if (const double s = seekTo.exchange (-1); s >= 0)
    {
        position = s;
        lastBar = -1;
        fadeAll (true);
    }
    const bool play = playing.load();
    if (play && ! wasPlaying)
        lastBar = -1;
    if (! play && wasPlaying)
        fadeAll (false);
    wasPlaying = play;
}

int AudioCore::untilBarEnd (int n)
{
    if (! wasPlaying)
        return n;
    auto bar = (juce::int64) std::floor (position / 16.0 + 1e-7);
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
    const double left = ((double) (bar + 1) * 16.0 - position) / (bpm.load() / (15.0 * sr));
    return std::max (1, std::min (n, (int) std::ceil (left - 1e-6)));
}

void AudioCore::report (int n, double seconds)
{
    pos16 = position;
    for (int t = 0; t < kTracks; ++t)
    {
        const auto& v = voices[(size_t) t][0];
        int now = v.a ? v.variant : -1;
        if (t == liveNow)
            now = liveVariant;
        sounding[(size_t) t] = wasPlaying ? now : -1;
    }
    const double used = seconds * sr / n;
    cpu = cpu.load() * 0.95f + 0.05f * (float) used;
    cpuMax = std::max (cpuMax.load() * 0.9995f, (float) used);
}

// ====================================================================== le melange
void AudioCore::chunk (float* l, float* r, int n)
{
    for (int b = 0; b < 2; ++b)
    {
        std::fill (bl[b], bl[b] + n, 0.0f);
        std::fill (br[b], br[b] + n, 0.0f);
    }
    const float smooth = 1.0f - std::exp (-1.0f / (0.006f * (float) sr));
    for (int t = 0; t < kTracks; ++t)
        mixTrack (t, l, r, n, smooth);
    mixLiveTail (l, r, n);
    mixBuses (l, r, n);

    wholeTone.process (l, r, n, whole.tone());
    glueFx.process (l, r, n, glue);
    glued = glueFx.reductionDb();
    playPreview (l, r, n);
    const float want = (float) masterGain.load();
    for (int i = 0; i < n; ++i)
    {
        mg += smooth * (want - mg);
        l[i] *= mg;
        r[i] *= mg;
    }
    master.process (l, r, n, { limiter, limiterLoud, ceilingDb, pushDb });
    reduction = master.reductionDb();
    if (metronome && wasPlaying)
        click (l, r, n);

    float pl = 0, pr = 0;
    int at = scopeAt.load (std::memory_order_relaxed);
    for (int i = 0; i < n; ++i)
    {
        pl = std::max (pl, std::abs (l[i]));
        pr = std::max (pr, std::abs (r[i]));
        scope[(size_t) at].store (0.5f * (l[i] + r[i]), std::memory_order_relaxed);
        at = (at + 1) % kScope;
    }
    scopeAt.store (at, std::memory_order_release);
    const float fall = std::exp (-(float) n / (0.25f * (float) sr));
    masterPeak[0] = std::max (pl, masterPeak[0].load() * fall);
    masterPeak[1] = std::max (pr, masterPeak[1].load() * fall);
    masterHold = std::max (masterHold.load(), std::max (pl, pr));
}

void AudioCore::mixTrack (int t, float* l, float* r, int n, float smooth)
{
    const auto k = (size_t) t;
    auto& v = voices[k];
    const double tempo = bpm.load();
    const bool isLive = t == liveNow && live.current() != nullptr;
    const bool asleep = ! v[0].a && ! v[1].a && ! isLive && peaks[k * 2].load() < 1e-5f;
    if (asleep && ! (std::abs (liveTailL) > 1e-6f))
        return;
    std::fill (tl, tl + n, 0.0f);
    std::fill (tr, tr + n, 0.0f);
    if (isLive)
    {
        for (auto& x : v)
            x.goal = 0; // le clip laisse sa place a la construction en direct
        live.current()->setFill (fillNow);
        live.current()->process (tl, tr, n, position, tempo, wasPlaying);
    }
    else if (wasPlaying && armed[k] >= 0 && v[0].a && v[0].goal == 0)
        v[0].goal = 1;
    for (auto& x : v)
        playVoice (x, tl, tr, n, position, tempo);

    if (isLive)
    {
        float top = livePeak;
        for (int i = 0; i < n; ++i)
            top = std::max ({ top, std::abs (tl[i]), std::abs (tr[i]) });
        livePeak = top;
    }
    const auto& m = mix[k];
    const float raw = m.gain;
    for (int i = 0; i < n; ++i)
    {
        gi[k] += smooth * (raw - gi[k]);
        tl[i] *= gi[k];
        tr[i] *= gi[k];
    }
    tones[k].process (tl, tr, n, m.tone());
    const float g = m.audible ? m.fader.load() : 0.0f, p = m.pan;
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
    if (isLive)
    {
        liveLastL = tl[n - 1] * gl[k];
        liveLastR = tr[n - 1] * gr[k];
    }
    const float fall = std::exp (-(float) n / (0.25f * (float) sr));
    peaks[k * 2] = std::max (pl, peaks[k * 2].load() * fall);
    peaks[k * 2 + 1] = std::max (pr, peaks[k * 2 + 1].load() * fall);
    hold[k] = std::max (hold[k].load(), std::max (pl, pr));
}

// Le dernier niveau du direct s'eteint en douceur quand il s'arrete : pas de clic
void AudioCore::mixLiveTail (float* l, float* r, int n)
{
    if (std::abs (liveTailL) + std::abs (liveTailR) <= 1e-6f)
    {
        liveTailL = liveTailR = 0;
        return;
    }
    const float tail = std::exp (-1.0f / (0.004f * (float) sr));
    for (int i = 0; i < n; ++i)
    {
        l[i] += liveTailL;
        r[i] += liveTailR;
        liveTailL *= tail;
        liveTailR *= tail;
    }
}

void AudioCore::mixBuses (float* l, float* r, int n)
{
    const float smooth = 1.0f - std::exp (-1.0f / (0.006f * (float) sr));
    const float fall = std::exp (-(float) n / (0.25f * (float) sr));
    auto* b = buses.current();
    if (! b)
        return;
    BlockCtx c;
    c.sr = sr;
    c.bpm = bpm.load();
    c.playing = wasPlaying;
    for (int k = 0; k < 2; ++k)
    {
        auto& fx = b->fx[(size_t) k];
        if (! fx)
            continue;
        for (int d = 0; d < n; d += kBlock)
        {
            c.pos16 = position + d * c.bpm / (15.0 * sr);
            fx->process (bl[k] + d, br[k] + d, std::min (kBlock, n - d), c);
        }
        const auto q = (size_t) k;
        returnTones[q].process (bl[k], br[k], n, returns[q].tone());
        const float want = returns[q].audible ? returns[q].fader.load() : 0.0f;
        float pl = 0, pr = 0;
        for (int i = 0; i < n; ++i)
        {
            returnGain[q] += smooth * (want - returnGain[q]);
            const float x = bl[k][i] * returnGain[q], y = br[k][i] * returnGain[q];
            pl = std::max (pl, std::abs (x));
            pr = std::max (pr, std::abs (y));
            l[i] += x;
            r[i] += y;
        }
        returnPeaks[q * 2] = std::max (pl, returnPeaks[q * 2].load() * fall);
        returnPeaks[q * 2 + 1] = std::max (pr, returnPeaks[q * 2 + 1].load() * fall);
        returnHold[q] = std::max (returnHold[q].load(), std::max (pl, pr));
    }
}

// Pre-ecoute de la bibliotheque : elle passe par le volume general et le limiteur, jamais par une piste
void AudioCore::playPreview (float* l, float* r, int n)
{
    if (preview.poll())
    {
        previewAt = 0;
        previewFade = 0;
    }
    const auto* p = preview.current();
    if (! p || ! p->audio || p->audio->getNumSamples() < 2)
    {
        previewing = false;
        return;
    }
    const auto& a = *p->audio;
    const int last = a.getNumSamples() - 1;
    const float *x = a.getReadPointer (0), *y = a.getReadPointer (a.getNumChannels() > 1 ? 1 : 0);
    const double step = p->rate / sr;
    const float slide = 1.0f / (0.005f * (float) sr);
    const bool stop = stopPreview.load();
    bool playing = false;
    for (int i = 0; i < n && previewAt < last; ++i)
    {
        previewFade = juce::jlimit (0.0f, 1.0f, previewFade + (stop ? -slide : slide));
        if (stop && previewFade <= 0)
        {
            previewAt = last;
            break;
        }
        const int k = (int) previewAt;
        const float f = (float) (previewAt - k), g = previewFade * p->gain;
        l[i] += g * (x[k] + (x[k + 1] - x[k]) * f);
        r[i] += g * (y[k] + (y[k + 1] - y[k]) * f);
        previewAt += step;
        playing = true;
    }
    previewing = playing;
}

void AudioCore::click (float* l, float* r, int n)
{
    const double per = bpm.load() / (15.0 * sr);
    for (int i = 0; i < n; ++i)
    {
        const double p = position + (i - master.latency()) * per; // en face du son, retarde par le limiteur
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
} // namespace proteon
