#include "Render.h"

namespace proteon
{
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
