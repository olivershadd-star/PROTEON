// PROTEON - ANKS Labs
// L'ecran de la table de mixage : ou se place chaque piste, du grave a l'aigu, et ce qui sort.
#pragma once
#include "Editor.h"
#include <juce_dsp/juce_dsp.h>

namespace proteon::ui
{
struct Spectrum final : juce::Component
{
    static constexpr int kBands = 110, kOrder = 12, kSize = 1 << kOrder;
    using Bands = std::array<float, kBands>;

    struct Curve
    {
        String name;
        juce::Colour colour;
        Bands v {};
    };

    Lab& lab;
    juce::dsp::FFT fft { kOrder };
    juce::dsp::WindowingFunction<float> window { kSize, juce::dsp::WindowingFunction<float>::hann };
    std::map<juce::uint64, Bands> cache; // spectre moyen d'une boucle, une fois pour toutes
    std::vector<Curve> curves;
    Bands whole {};
    std::vector<float> work = std::vector<float> ((size_t) kSize * 2);
    explicit Spectrum (Lab& l);

    static float hz (int band) { return 30 * std::pow (600.0f, (float) band / (kBands - 1)); } // 30 Hz a 18 kHz

    // work contient kSize echantillons ; ajoute leur puissance par bande
    void add (Bands& to, double rate);
    const Bands& average (const AudioAsset& a);
    void refresh();
    void paint (juce::Graphics& g) override;
};
} // namespace proteon::ui
