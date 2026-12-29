// PROTEON - ANKS Labs
// Le petit dessin en haut a droite d'un module : il montre ce que fait l'effet, avec ses vrais reglages.
#include "Editor.h"

namespace proteon::ui
{
namespace
{
struct Look2 // les reglages utiles au dessin, 0 a 1
{
    float cut = 0.6f, peak = 0.2f, amount = 0.4f, rate = 0.4f, size = 0.5f;
};

Look2 readLook (const BlockView& b, const std::function<float (int)>& norm)
{
    Look2 l;
    std::array<bool, 5> found {};
    auto take = [&] (size_t slot, float& to, const String& n, int i, std::initializer_list<const char*> words)
    {
        if (found[slot])
            return;
        for (auto* w : words)
            if (n.contains (U8 (w)))
            {
                to = juce::jlimit (0.0f, 1.0f, norm (i));
                found[slot] = true;
                return;
            }
    };
    for (int i = 0; i < (int) b.params.size(); ++i)
    {
        const auto& p = b.params[(size_t) i];
        if (p.hidden || ! p.choices.isEmpty())
            continue;
        const auto n = p.shown().toLowerCase();
        take (0, l.cut, n, i, { "fréquence", "coupure", "centre", "ouverture" });
        take (1, l.peak, n, i, { "résonance", "retour" });
        take (2, l.amount, n, i, { "drive", "dose", "profondeur", "pousser", "réduction", "bits", "biais" });
        take (3, l.rate, n, i, { "vitesse", "lfo", "mouvement", "rotation" });
        take (4, l.size, n, i, { "durée", "déclin", "taille", "temps", "décroissance", "grain" });
    }
    return l;
}
} // namespace

void paintArt (juce::Graphics& g, juce::Rectangle<float> r, const BlockView& b, const std::function<float (int)>& norm)
{
    const auto* info = findInfo (b.type);
    const auto family = info ? info->family : String();
    const auto l = readLook (b, norm);
    const auto c = col::textOf (b.origin).withAlpha (b.on ? 1.0f : 0.35f);
    const float w = r.getWidth(), h = r.getHeight();
    juce::Path line;
    bool first = true;
    auto to = [&] (float x, float y)
    {
        y = juce::jlimit (1.0f, h - 1, y);
        if (first)
            line.startNewSubPath (r.getX() + x, r.getY() + y);
        else
            line.lineTo (r.getX() + x, r.getY() + y);
        first = false;
    };
    auto bar = [&] (float x, float height, float width)
    {
        height = juce::jlimit (1.0f, h, height);
        g.fillRect (r.getX() + x, r.getBottom() - height, width, height);
    };
    g.setColour (c);
    if (family == "Filtres")
    {
        for (int i = 0; i <= 64; ++i)
        {
            const float x = (float) i / 64, f = std::pow (10.0f, (x - (0.12f + 0.85f * l.cut)) * 2.6f);
            const float q = 0.6f + l.peak * 7, m = 1 / std::sqrt ((1 - f * f) * (1 - f * f) + f * f / (q * q));
            to (x * w, h * 0.42f - 20 * std::log10 (std::max (m, 1e-4f)) * h / 46);
        }
        auto fill = line;
        fill.lineTo (r.getBottomRight());
        fill.lineTo (r.getBottomLeft());
        fill.closeSubPath();
        g.setColour (c.withMultipliedAlpha (0.16f));
        g.fillPath (fill);
        g.setColour (c);
    }
    else if (family == U8 ("Résonance"))
    {
        const float fall = 1.5f + 9 * std::max (l.peak, l.size);
        for (int i = 1; i <= 12; ++i)
        {
            const float v = std::exp (-(float) i / fall);
            bar ((float) i * w / 13, 2 + v * (h - 4), 1.8f);
            bar ((float) i * w / 13 + 4, 2 + v * 0.7f * (h - 4), 1.8f);
        }
        return;
    }
    else if (family == "Distorsion")
    {
        const float push = 1 + 9 * l.amount;
        for (int i = 0; i <= 64; ++i)
        {
            const float x = (float) i / 64, s = std::sin (x * juce::MathConstants<float>::twoPi * 2);
            to (x * w, h / 2 - std::tanh (s * push) * h * 0.42f);
        }
    }
    else if (family == "Texture")
    {
        juce::Random k (7);
        for (int i = 0; i < (int) (w / 5); ++i)
        {
            const float v = k.nextFloat() * (0.35f + 0.65f * l.size), y = (h - v * h) * k.nextFloat();
            g.setColour (c.withMultipliedAlpha (0.35f + 0.65f * k.nextFloat()));
            g.fillRect (r.getX() + (float) i * 5, r.getY() + y, 3.0f, std::max (2.0f, v * h));
        }
        return;
    }
    else if (family == "Espace")
    {
        juce::Random k (4);
        const float fall = 6 + 50 * l.size;
        for (int i = 0; i < (int) (w / 3.2f); ++i)
            bar ((float) i * 3.2f, std::exp (-(float) i / fall) * (0.55f + 0.45f * k.nextFloat()) * (h - 2), 1.7f);
        return;
    }
    else if (family == "Rythme, niveau")
    {
        for (int i = 0; i < 16; ++i)
            if (i % 4 != 3 || l.amount > 0.5f)
                bar ((float) i * w / 16, h * (i % 4 == 0 ? 0.95f : 0.5f), w / 16 - 3);
        return;
    }
    else // modulation
        for (int i = 0; i <= 80; ++i)
        {
            const float x = (float) i / 80;
            to (x * w, h / 2
                           - std::sin (x * juce::MathConstants<float>::twoPi * (1 + 4 * l.rate)) * h
                                 * (0.12f + 0.32f * l.amount));
        }
    g.strokePath (line, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved));
}
} // namespace proteon::ui
