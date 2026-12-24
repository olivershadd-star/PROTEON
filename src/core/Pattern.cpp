#include "Pattern.h"
#include <numeric>

namespace proteon
{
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

double Pattern::lengthIn16() const
{
    return juce::jlimit (1, kMaxSteps, length) / speedFactor (speed);
}

double Pattern::baseLen16() const
{
    const double one = lengthIn16();
    return one * std::max (1.0, std::ceil (64.0 / one - 1e-9));
}

bool Pattern::hasChance() const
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

double clipLength (const Pattern& p, double base, const Neighbours* above)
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
        fit.push_back (above->front().clip16);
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

} // namespace proteon
