// PROTEON - ANKS Labs
// L'ecran de la table de mixage : ou se place chaque piste, du grave a l'aigu, et ce qui sort.
#include "Spectrum.h"

namespace proteon::ui
{
Spectrum::Spectrum (Lab& l) : lab (l)
{
    whole.fill (-90);
    setInterceptsMouseClicks (false, false);
}

// work contient kSize echantillons ; ajoute leur puissance par bande
void Spectrum::add (Bands& to, double rate)
{
    window.multiplyWithWindowingTable (work.data(), (size_t) kSize);
    std::fill (work.begin() + kSize, work.end(), 0.0f);
    fft.performFrequencyOnlyForwardTransform (work.data(), true);
    for (int b = 0; b < kBands; ++b)
    {
        const float step = (float) (rate / kSize), lo = hz (b) * 0.972f, hi = hz (b) * 1.029f;
        const int i0 = juce::jlimit (1, kSize / 2, (int) std::floor (lo / step)),
                  i1 = juce::jlimit (i0, kSize / 2, (int) std::ceil (hi / step));
        float top = 0;
        for (int i = i0; i <= i1; ++i)
            top = std::max (top, work[(size_t) i]);
        if (const float p = hz (b) / step; p < 40) // dans le grave, entre deux mesures : on relie
        {
            const auto i = (size_t) p;
            top = work[i] + (work[i + 1] - work[i]) * (p - (float) i);
        }
        to[(size_t) b] += top * top;
    }
}

const Spectrum::Bands& Spectrum::average (const AudioAsset& a)
{
    if (const auto it = cache.find (a.key); it != cache.end())
        return it->second;
    if (cache.size() > 160)
        cache.clear();
    Bands sum {};
    const int n = a.audio.getNumSamples(), frames = 24;
    for (int f = 0; f < frames; ++f)
    {
        const int from = (int) ((juce::int64) std::max (0, n - kSize) * f / frames);
        for (int i = 0; i < kSize; ++i)
            work[(size_t) i] =
                from + i < n ? 0.5f * (a.audio.getSample (0, from + i) + a.audio.getSample (1, from + i)) : 0;
        add (sum, a.rate);
    }
    for (auto& x : sum)
        x = 10 * std::log10 (x / (float) frames + 1e-9f) - 20 * std::log10 ((float) kSize / 4);
    return cache[a.key] = sum;
}

void Spectrum::refresh()
{
    curves.clear();
    for (int t = 0; t < kTracks; ++t)
    {
        const auto& tr = lab.project.tracks[(size_t) t];
        const int v = lab.core.sounding[(size_t) t];
        if (! tr.c || v < 0 || ! tr.assets[(size_t) v] || ! lab.core.mix[(size_t) t].audible)
            continue;
        static const juce::uint32 shades[] = { 0xffffb347, 0xfff0c890, 0xfffff3df, 0xffd8b070, 0xffff6670, 0xffc98a3a,
            0xffe08a5a, 0xffff9a80 };
        Curve c { tr.name, juce::Colour (shades[t % 8]), average (*tr.assets[(size_t) v]) };
        const auto& a = *tr.assets[(size_t) v];
        // la forme vient de la boucle entiere, la hauteur du niveau entendu en ce moment
        const float now = juce::Decibels::gainToDecibels (
            std::max (lab.core.peaks[(size_t) t * 2].load(), lab.core.peaks[(size_t) t * 2 + 1].load()), -90.0f);
        const float shift = now - a.peakDb;
        for (auto& x : c.v)
            x += shift;
        curves.push_back (std::move (c));
    }
    int at = lab.core.scopeAt.load (std::memory_order_acquire) - kSize;
    for (int i = 0; i < kSize; ++i)
        work[(size_t) i] = lab.core.scope[(size_t) ((at + i + AudioCore::kScope) % AudioCore::kScope)].load (
            std::memory_order_relaxed);
    Bands sum {};
    add (sum, 48000);
    for (size_t b = 0; b < kBands; ++b)
    {
        const float db = 10 * std::log10 (sum[b] + 1e-9f) - 20 * std::log10 ((float) kSize / 4);
        whole[b] = std::max (db, whole[b] - 3);
    }
    repaint();
}

void Spectrum::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    glass (g, r);
    const auto in = r.withTrimmedTop (22).withTrimmedBottom (24).reduced (10, 0);
    auto x = [&] (float f) { return in.getX() + in.getWidth() * std::log (f / 30) / std::log (600.0f); };
    auto y = [&] (float db) { return in.getBottom() - in.getHeight() * juce::jlimit (0.0f, 1.0f, (db + 78) / 74); };
    g.setFont (mono (12));
    for (auto [f, s] : { std::pair { 50.0f, "50" }, { 100.0f, "100" }, { 200.0f, "200" }, { 500.0f, "500" },
             { 1000.0f, "1 k" }, { 2000.0f, "2 k" }, { 5000.0f, "5 k" }, { 10000.0f, "10 k" } })
    {
        g.setColour (juce::Colour (0xff3a2b14));
        g.fillRect (x (f), in.getY() - 4, 1.0f, in.getHeight() + 4);
        g.setColour (col::glassTab);
        g.drawText (s, juce::Rectangle<float> (x (f) - 25, in.getBottom() + 4, 50, 16), juce::Justification::centred);
    }
    auto trace = [&] (const Bands& v)
    {
        juce::Path p;
        for (int b = 0; b < kBands; ++b)
            if (b == 0)
                p.startNewSubPath (x (hz (b)), y (v[0]));
            else
                p.lineTo (x (hz (b)), y (v[(size_t) b]));
        return p;
    };
    const juce::Graphics::ScopedSaveState s (g);
    g.reduceClipRegion (in.expanded (0, 20).toNearestInt());
    std::vector<juce::Rectangle<float>> taken;
    for (auto& c : curves)
    {
        auto p = trace (c.v);
        auto fill = p;
        fill.lineTo (in.getRight(), in.getBottom());
        fill.lineTo (in.getX(), in.getBottom());
        fill.closeSubPath();
        g.setColour (c.colour.withAlpha (0.10f));
        g.fillPath (fill);
        g.setColour (c.colour.withAlpha (0.9f));
        g.strokePath (p, juce::PathStrokeType (1.4f));
        const int top = (int) (std::max_element (c.v.begin(), c.v.end()) - c.v.begin());
        if (c.v[(size_t) top] < -72)
            continue;
        juce::Rectangle<float> tag (x (hz (top)) - 40, y (c.v[(size_t) top]) - 17, 80, 15);
        for (int tries = 0; tries < 6; ++tries)
            for (auto& o : taken)
                if (o.intersects (tag))
                    tag.translate (0, tag.getY() > in.getY() + 4 ? -14.0f : 40.0f);
        taken.push_back (tag);
        g.setFont (mono (13));
        g.drawText (
            c.name, tag.withX (juce::jlimit (in.getX(), in.getRight() - 80, tag.getX())), juce::Justification::centred);
    }
    g.setColour (col::hot.withAlpha (0.35f));
    g.strokePath (trace (whole), juce::PathStrokeType (1));
    if (curves.empty())
    {
        g.setColour (col::glassTab);
        g.setFont (mono (14));
        g.drawText (U8 ("Lance la lecture pour voir où se place chaque piste."), in, juce::Justification::centred);
    }
}
} // namespace proteon::ui
