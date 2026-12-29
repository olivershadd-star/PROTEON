#include "Console.h"
#include <map>

namespace proteon
{
// ====================================================================== filtre
static double warp (double hz, double sr)
{
    return std::tan (juce::MathConstants<double>::pi * std::min (hz, sr * 0.45) / sr);
}

void Svf::aim (double g, double k, double m0, double m1, double m2, bool neutralStart)
{
    const double a1 = 1 / (1 + g * (g + k));
    goal = { a1, g * a1, g * g * a1, m0, m1, m2 };
    if (! fresh)
        return;
    fresh = false;
    now = goal;
    if (neutralStart) // une bande part du son intact
    {
        now[3] = 1;
        now[4] = now[5] = 0;
    }
}

void Svf::glide (int samples)
{
    for (size_t i = 0; i < now.size(); ++i)
        step[i] = (goal[i] - now[i]) / samples;
}

void Svf::cut (bool high, double hz, double q, double sr)
{
    const double k = 1 / q;
    aim (warp (hz, sr), k, high ? 1 : 0, high ? -k : 0, high ? -1 : 1, false);
}

void Svf::bell (double hz, double q, double db, double sr)
{
    const double a = std::pow (10.0, db / 40), k = 1 / (q * a);
    aim (warp (hz, sr), k, 1, k * (a * a - 1), 0, true);
}

void Svf::shelf (bool high, double hz, double db, double sr)
{
    const double a = std::pow (10.0, db / 40), k = 1 / 0.7071;
    if (high)
        aim (warp (hz, sr) * std::sqrt (a), k, a * a, k * (1 - a) * a, 1 - a * a, true);
    else
        aim (warp (hz, sr) / std::sqrt (a), k, 1, k * (a - 1), a * a - 1, true);
}

// ====================================================================== tranche
void ToneFilter::prepare (double s)
{
    *this = {};
    sr = s;
}

void ToneFilter::process (float* l, float* r, int n, const Tone& wanted)
{
    for (int d = 0; d < n; d += kStep)
        block (l + d, r + d, std::min (kStep, n - d), wanted);
}

void ToneFilter::block (float* l, float* r, int n, const Tone& w)
{
    if (w == Tone() && now == Tone() && lowWet <= 0 && highWet <= 0)
        return;
    // 12 ms pour rejoindre un nouveau reglage ; les frequences glissent en octaves
    const float k = 1 - std::exp (-(float) n / (0.012f * (float) sr));
    auto slide = [k] (float& x, float to)
    {
        x += k * (to - x);
        if (std::abs (x - to) < 0.004f)
            x = to;
    };
    slide (now.low, w.low);
    slide (now.mid, w.mid);
    slide (now.high, w.high);
    auto glide = [k] (float& hz, float to)
    {
        hz *= std::pow (to / hz, k);
        if (std::abs (hz / to - 1) < 0.001f)
            hz = to;
    };
    glide (now.lowCut, w.lowCut);
    glide (now.highCut, w.highCut);

    static constexpr double q[2] = { 0.5412, 1.3066 }; // Butterworth d'ordre 4
    for (size_t i = 0; i < 2; ++i)
    {
        lowCut[i].cut (true, now.lowCut, q[i], sr);
        highCut[i].cut (false, now.highCut, q[i], sr);
    }
    runCut (lowCut, lowWet, w.cutsLow(), l, r, n);
    runCut (highCut, highWet, w.cutsHigh(), l, r, n);

    auto band = [&] (Svf& f, float db, auto tune)
    {
        if (db == 0)
        {
            f.reset();
            return;
        }
        tune();
        run (f, l, r, n);
    };
    band (low, now.low, [&] { low.shelf (false, 120, now.low, sr); });
    band (mid, now.mid, [&] { mid.bell (1100, 0.7, now.mid, sr); });
    band (high, now.high, [&] { high.shelf (true, 6000, now.high, sr); });
}

void ToneFilter::runCut (std::array<Svf, 2>& f, float& wet, bool on, float* l, float* r, int n) const
{
    if (! on && wet <= 0)
    {
        f[0].reset();
        f[1].reset();
        return;
    }
    f[0].glide (n);
    f[1].glide (n);
    const float step = (on ? 1.0f : -1.0f) / (0.01f * (float) sr);
    for (int i = 0; i < n; ++i)
    {
        wet = juce::jlimit (0.0f, 1.0f, wet + step);
        float a = l[i], b = r[i];
        f[0].next (a, b);
        f[1].next (a, b);
        l[i] += wet * (a - l[i]);
        r[i] += wet * (b - r[i]);
    }
}

void ToneFilter::run (Svf& f, float* l, float* r, int n)
{
    f.glide (n);
    for (int i = 0; i < n; ++i)
        f.next (l[i], r[i]);
}

// ====================================================================== limiteur
void Limiter::prepare (double s)
{
    sr = s;
    ahead = juce::roundToInt (0.005 * s);
    at = first = count = 0;
    clock = 0;
    dl.assign ((size_t) ahead, 0.0f);
    dr.assign ((size_t) ahead, 0.0f);
    smooth.assign ((size_t) ahead, 1.0);
    window.assign ((size_t) ahead + 2, {});
    sum = ahead;
    held = push = 1;
    ceiling = juce::Decibels::decibelsToGain (-1.0);
    shown = 0;
}

double Limiter::lowest (double need)
{
    const int size = (int) window.size();
    while (count > 0 && window[(size_t) ((first + count - 1) % size)].second >= need)
        --count;
    window[(size_t) ((first + count) % size)] = { clock, need };
    ++count;
    while (window[(size_t) first].first < clock - ahead)
    {
        first = (first + 1) % size;
        --count;
    }
    ++clock;
    return window[(size_t) first].second;
}

void Limiter::process (float* l, float* r, int n, const LimiterSettings& s)
{
    // FORT : 4 dB de plus a l'entree, et il relache quatre fois plus vite
    const double wantPush = s.on ? juce::Decibels::decibelsToGain ((double) s.pushDb + (s.loud ? 4 : 0)) : 1.0;
    const double wantCeiling = juce::Decibels::decibelsToGain ((double) s.ceilingDb);
    const double release = 1 - std::exp (-1 / ((s.loud ? 0.04 : 0.16) * sr)), slide = 1 - std::exp (-1 / (0.005 * sr));
    double least = 1;
    for (int i = 0; i < n; ++i)
    {
        push += slide * (wantPush - push);
        ceiling += slide * (wantCeiling - ceiling);
        const float a = (float) (l[i] * push), b = (float) (r[i] * push);
        const double peak = std::max (std::abs (a), std::abs (b));
        const double need = s.on && peak > ceiling ? ceiling / peak : 1.0;
        held = std::min (lowest (need), held + (1 - held) * release);
        // la moyenne sur la meme duree que l'avance : la baisse est finie juste quand le coup arrive
        sum += held - smooth[(size_t) at];
        smooth[(size_t) at] = held;
        const double gain = std::min (1.0, sum / ahead);
        l[i] = (float) (dl[(size_t) at] * gain);
        r[i] = (float) (dr[(size_t) at] * gain);
        dl[(size_t) at] = a;
        dr[(size_t) at] = b;
        at = (at + 1) % ahead;
        if (at == 0)
        {
            sum = 0; // pas d'erreur qui s'accumule sur des heures
            for (double x : smooth)
                sum += x;
        }
        least = std::min (least, gain);
    }
    const float red = (float) -juce::Decibels::gainToDecibels (least);
    shown = std::max (red < 0.05f ? 0.0f : red, shown * std::exp (-(float) n / (0.3f * (float) sr)));
}

// ====================================================================== colle
void Glue::prepare (double s)
{
    sr = s;
    held = 0;
    dose = shown = 0;
}

void Glue::process (float* l, float* r, int n, float amount)
{
    if (amount < 0.005f && dose < 0.0005f)
    {
        held = 0;
        dose = shown = 0;
        return;
    }
    const double attack = 1 - std::exp (-1 / (0.012 * sr)), release = 1 - std::exp (-1 / (0.18 * sr));
    const float slide = 1 - std::exp (-1 / (0.02f * (float) sr));
    double most = 0;
    for (int i = 0; i < n; ++i)
    {
        dose += slide * (amount - dose);
        // plus de colle : un seuil plus bas et une pente plus raide, avec un genou de 8 dB
        const double threshold = -9 - 13 * dose, slope = 0.35 + 0.3 * dose, knee = 8;
        const double level = 20 * std::log10 (std::max ({ std::abs (l[i]), std::abs (r[i]), 1e-6f }));
        const double over = level - threshold;
        double want = 0;
        if (over > knee / 2)
            want = over * slope;
        else if (over > -knee / 2)
            want = slope * (over + knee / 2) * (over + knee / 2) / (2 * knee);
        held += (want > held ? attack : release) * (want - held);
        most = std::max (most, held);
        // le niveau moyen est rendu, et la dose fondue : a zero il ne reste rien
        const float gain = (float) std::exp ((dose * 4.5 - held) * 0.11512925464970229);
        const float wet = std::min (1.0f, dose * 8);
        l[i] += wet * (l[i] * gain - l[i]);
        r[i] += wet * (r[i] * gain - r[i]);
    }
    shown = std::max ((float) most, shown * std::exp (-(float) n / (0.3f * (float) sr)));
}

// ====================================================================== niveau de depart
float autoLevel (const String& role, float rmsDb, float peakDb)
{
    // volumes moyens de RANDOMIZER X (ProcMixer) ; cymbales et effets, trop rares pour etre mesures, restent bas
    static const std::map<String, float> average { { "KICK", -11.f }, { "SNARE", -18.f }, { "CLAP", -18.f },
        { "HAT", -23.f }, { "PERC", -20.f }, { "BASS", -15.f }, { "LEAD", -20.f }, { "CHORD", -21.f }, { "PAD", -21.f },
        { "ATMOS", -25.f }, { "DRONE", -23.f } };
    const auto it = average.find (role);
    const float byAverage = (it == average.end() ? -26.0f : it->second) - rmsDb;
    // un son court a une moyenne basse mais des coups forts : c'est le coup qui decide
    static const std::map<String, float> reserve { { "KICK", -8.f }, { "BASS", -10.f }, { "SNARE", -10.f },
        { "CLAP", -10.f } };
    const auto top = reserve.find (role);
    const float byPeak = (top == reserve.end() ? -12.0f : top->second) - peakDb;
    return juce::jlimit (-30.0f, 24.0f, std::round (std::min (byAverage, byPeak) * 10) / 10);
}
} // namespace proteon
