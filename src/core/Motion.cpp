#include "Motion.h"

namespace proteon
{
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

// ====================================================================== dessin
void Drawing::fill (float y)
{
    v.assign ((size_t) (bars * kPerBar), juce::jlimit (0.0f, 1.0f, y));
}

void Drawing::setBars (int n)
{
    n = juce::jlimit (1, kMaxBars, n);
    const auto old = v;
    bars = n;
    if (old.empty())
        return;
    v.resize ((size_t) (n * kPerBar));
    for (size_t i = 0; i < v.size(); ++i)
        v[i] = old[i % old.size()];
}

void Drawing::setStep (int step, float y)
{
    if (v.empty())
        fill (0);
    for (int i = 0; i < kPerStep; ++i)
        setPoint (step * kPerStep + i, y);
}

void Drawing::setPoint (int i, float y)
{
    if (v.empty())
        fill (0);
    if (i >= 0 && i < (int) v.size())
        v[(size_t) i] = juce::jlimit (0.0f, 1.0f, y);
}

float Drawing::at (double x) const
{
    if (v.empty())
        return 0;
    x -= std::floor (x);
    const int n = (int) v.size();
    if (shape == Free)
    {
        const double p = x * n;
        const int i = std::min (n - 1, (int) p);
        const float a = v[(size_t) i], b = v[(size_t) ((i + 1) % n)];
        return a + (b - a) * (float) (p - i);
    }
    const int steps = n / kPerStep;
    const double p = x * steps;
    if (shape == Steps)
        return v[(size_t) (std::min (steps - 1, (int) p) * kPerStep)];
    // la courbe passe par le milieu de chaque pas
    const double c = std::fmod (p - 0.5 + steps, (double) steps);
    const int i = std::min (steps - 1, (int) c);
    const float a = v[(size_t) (i * kPerStep)], b = v[(size_t) ((i + 1) % steps * kPerStep)];
    return a + (b - a) * (float) (0.5 - 0.5 * std::cos (juce::MathConstants<double>::pi * (c - i)));
}

void Drawing::smooth()
{
    if (v.empty())
        return;
    if (shape == Steps)
    {
        shape = Curve;
        return;
    }
    const int gap = shape == Curve ? kPerStep : 1, n = (int) v.size();
    for (int pass = 0; pass < (shape == Curve ? 1 : 4); ++pass)
    {
        const auto old = v;
        for (int i = 0; i < n; ++i)
            v[(size_t) i] = 0.25f * old[(size_t) ((i + n - gap) % n)] + 0.5f * old[(size_t) i]
                            + 0.25f * old[(size_t) ((i + gap) % n)];
    }
}

void Drawing::invert()
{
    for (auto& y : v)
        y = 1 - y;
}

void Drawing::vary (float amount, juce::Random& r)
{
    if (v.empty())
        return;
    const int gap = shape == Free ? kPerStep * 2 : kPerStep, n = (int) v.size();
    std::vector<float> by ((size_t) (n / gap));
    for (auto& b : by)
        b = (r.nextFloat() * 2 - 1) * amount;
    for (int i = 0; i < n; ++i)
    {
        const size_t k = (size_t) (i / gap);
        const float f = shape == Free ? (float) (i % gap) / (float) gap : 0;
        v[(size_t) i] = juce::jlimit (0.0f, 1.0f, v[(size_t) i] + by[k] + (by[(k + 1) % by.size()] - by[k]) * f);
    }
}

void Drawing::wave (int kind, int turns)
{
    fill (0);
    const int n = (int) v.size(), gap = shape == Free ? 1 : kPerStep;
    for (int i = 0; i < n; ++i)
    {
        const double x = ((double) (i / gap * gap) + (gap - 1) * 0.5) / n;
        v[(size_t) i] = 0.5f + 0.5f * lfoWave (kind, x * turns);
    }
}

Drawing drawingFrom (const std::vector<juce::Point<float>>& p, int bars)
{
    Drawing d;
    d.bars = juce::jlimit (1, Drawing::kMaxBars, bars);
    d.shape = Drawing::Free;
    if (p.empty())
        return d;
    d.fill (0);
    const float n = (float) d.v.size();
    size_t k = 0;
    for (size_t i = 0; i < d.v.size(); ++i)
    {
        const float x = (float) i / n;
        while (k < p.size() && p[k].x <= x)
            ++k;
        if (k == 0 || k == p.size())
            d.v[i] = k == 0 ? p.front().y : p.back().y;
        else
            d.v[i] = p[k - 1].y + (p[k].y - p[k - 1].y) * (x - p[k - 1].x) / std::max (1e-6f, p[k].x - p[k - 1].x);
    }
    return d;
}

// ====================================================================== macros
juce::StringArray macroCycles()
{
    return { "1/4 de mesure", "1/2 mesure", "1 mesure", "2 mesures", "4 mesures", "8 mesures", "16 mesures" };
}

double macroCycle16 (int c)
{
    return 4.0 * (double) (1 << juce::jlimit (0, 6, c));
}

bool Macro::moves() const
{
    return move == Move::Lfo || (move == Move::Drawing && ! drawing.empty())
           || (move == Move::Gesture && ! gesture.empty());
}

double Macro::period16() const
{
    if (! moves())
        return 0;
    if (move == Move::Lfo)
        return macroCycle16 (cycle);
    return move == Move::Drawing ? drawing.length16() : gesture.length16();
}

float Macro::at (double pos16) const
{
    if (! moves())
        return value;
    const double x = std::max (0.0, pos16) / period16();
    if (move == Move::Lfo)
    {
        // la vague ne se cogne jamais aux bords : tout en bas, elle part du bas et monte de « depth »
        const float half = 0.5f * depth;
        return juce::jlimit (half, 1 - half, value) + half * lfoWave (wave, x);
    }
    return move == Move::Drawing ? drawing.at (x) : gesture.at (x);
}

// ====================================================================== la Vie
juce::StringArray lifeCharacters()
{
    return { "Lent", "Cible", "Retour" };
}

static juce::uint32 scramble (juce::uint32 x)
{
    x ^= x >> 16;
    x *= 0x7feb352du;
    x ^= x >> 15;
    x *= 0x846ca68bu;
    return x ^ (x >> 16);
}

static double chance (juce::uint32 seed, int i)
{
    return scramble (seed ^ scramble ((juce::uint32) i + 0x9e3779b9u)) / 2147483647.5 - 1;
}

// D'une hauteur au hasard a la suivante, en douceur. La derniere rejoint la premiere
static double glide (juce::uint32 seed, double x, int turns)
{
    const double p = x * turns;
    const int i = (int) std::floor (p);
    double t = p - i;
    t = t * t * (3 - 2 * t);
    const double a = chance (seed, i % turns), b = chance (seed, (i + 1) % turns);
    return a + (b - a) * t;
}

double lifeValue (int character, juce::uint32 seed, double x, int turns)
{
    x -= std::floor (x);
    turns = std::max (2, turns);
    if (character == 0)
        return std::sin ((x * std::max (1, turns / 2) + chance (seed, -7)) * juce::MathConstants<double>::twoPi);
    if (character == 1)
        return glide (seed, x, turns);
    return 0.6 * glide (seed, x, turns) + 0.3 * glide (seed ^ 0x51ed27u, x, turns * 2)
           + 0.1 * glide (seed ^ 0x2c1b3c6du, x, turns * 4);
}

float lifeWeight (const ParamInfo& p)
{
    if (p.hidden || p.rebuild || ! p.choices.isEmpty() || p.step >= 1)
        return 0;
    const auto n = p.name.toLowerCase();
    auto has = [&n] (std::initializer_list<const char*> words)
    {
        for (auto* w : words)
            if (n.contains (U8 (w)))
                return true;
        return false;
    };
    if (has ({ "sortie", "niveau", "gain", "volume", "level", "output", "mélange", "mix", "vie", "pano" }))
        return 0;
    if (has ({ "accord", "hauteur", "pitch", "tune", "octave", "note", "decalage", "décalage", "offset", "coarse" }))
        return 0.05f;
    if (has ({ "retour", "feedback", "résonance", "resonance", "déclin", "declin", "decay", "seuil", "threshold" }))
        return 0.3f;
    return 1;
}
} // namespace proteon
