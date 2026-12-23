#include "Wavetables.h"

namespace mcr7::dsp
{
    namespace
    {
        constexpr double twoPi = juce::MathConstants<double>::twoPi;
        inline double frac (double x) { return x - std::floor (x); }

        // une valeur de l'onde (table, image 0-1, phase 0-1), dessinee dans le temps
        double shape (int table, double t, double x, juce::Random& rng, std::vector<double>& noiseSpec)
        {
            switch (table)
            {
                case 0:   // SAW > SQR
                {
                    const double saw = 1.0 - 2.0 * x;
                    const double sqr = x < 0.5 ? 1.0 : -1.0;
                    return saw * (1.0 - t) + sqr * t;
                }
                case 1:   // PULSE : largeur 50 % -> 3 %
                {
                    const double w = 0.5 - 0.47 * t;
                    return x < w ? 1.0 : -1.0;
                }
                case 2:   // SYNC : dent de scie synchronisee, rapport 1 -> 7
                {
                    const double r = 1.0 + 6.0 * t;
                    return 1.0 - 2.0 * frac (x * r);
                }
                case 3:   // FOLD : sinus replie de plus en plus
                {
                    const double g = 1.0 + 7.0 * t;
                    return std::sin (g * std::sin (twoPi * x) * juce::MathConstants<double>::halfPi);
                }
                case 4:   // FORMANT : salves resonantes, le formant monte
                {
                    const double f = 2.0 + 14.0 * t;
                    return std::sin (twoPi * x * f) * std::pow (1.0 - x, 2.0) * 1.6;
                }
                case 5:   // GROWL : modulation de phase qui grogne
                    return std::sin (twoPi * x + (0.5 + 5.5 * t) * std::sin (twoPi * 2.0 * x + t * 3.0));
                case 6:   // METAL : grappes d'harmoniques eloignees
                {
                    static const int h[] = { 1, 7, 11, 13, 17, 19, 23 };
                    double v = 0.0;
                    for (int k = 0; k < 7; ++k)
                        v += std::sin (twoPi * x * h[k]) * (k == 0 ? 1.0 - 0.7 * t : t * (0.9 - 0.08 * k));
                    return v * 0.6;
                }
                case 7:   // DIGITAL : sinus en escalier, de 32 a 3 marches
                {
                    const double steps = std::round (32.0 - 29.0 * t);
                    return std::round (std::sin (twoPi * x) * steps) / steps;
                }
                case 8:   // HOLLOW : harmoniques impaires, de triangle a carre creux
                {
                    double v = 0.0;
                    for (int k = 1; k < 40; k += 2)
                        v += std::sin (twoPi * x * k) * std::pow ((double) k, -(2.0 - 1.2 * t)) * (k % 4 == 1 ? 1.0 : -1.0);
                    return v * 1.1;
                }
                case 9:   // CRUSH : phase ecrasee de 64 a 3 niveaux
                {
                    const double q = std::round (64.0 - 61.0 * t);
                    return std::sin (twoPi * std::floor (x * q) / q);
                }
                case 10:  // RESO : dent de scie fois sinus resonant (facon CZ)
                {
                    const double h = 1.0 + 15.0 * t;
                    return (1.0 - x) * std::sin (twoPi * x * h) * 1.2;
                }
                case 11:  // NOISE : spectre au hasard, de dense a clairseme
                default:
                {
                    if (noiseSpec.empty())
                        for (int k = 0; k < 96; ++k) noiseSpec.push_back (rng.nextDouble());
                    double v = 0.0;
                    for (int k = 1; k <= 96; ++k)
                    {
                        const double keep = noiseSpec[(size_t) (k - 1)] > t * 0.9 ? 1.0 : 0.0;
                        v += keep * std::sin (twoPi * x * k + noiseSpec[(size_t) ((k * 7) % 96)] * twoPi) / std::sqrt ((double) k);
                    }
                    return v * 0.25;
                }
            }
        }
    }

    WavetableBank::WavetableBank()
    {
        data.assign ((size_t) kNumWavetables * kMips * kFrames * kSize, 0.0f);
        static const int harm[kMips] = { 96, 32, 12, 4 };

        std::vector<double> sinT (kSize), cosT (kSize), wave (kSize);
        for (int i = 0; i < kSize; ++i) { sinT[(size_t) i] = std::sin (twoPi * i / kSize); cosT[(size_t) i] = std::cos (twoPi * i / kSize); }

        juce::Random rng (777);
        for (int tb = 0; tb < kNumWavetables; ++tb)
        {
            std::vector<double> noiseSpec;
            for (int f = 0; f < kFrames; ++f)
            {
                const double t = (double) f / (kFrames - 1);
                for (int i = 0; i < kSize; ++i)
                    wave[(size_t) i] = shape (tb, t, (double) i / kSize, rng, noiseSpec);

                // harmoniques (DFT directe) puis reconstruction limitee pour chaque mip
                std::vector<double> re (97, 0.0), im (97, 0.0);
                for (int k = 1; k <= 96; ++k)
                {
                    double a = 0.0, b = 0.0;
                    for (int i = 0; i < kSize; ++i)
                    {
                        const int idx = (int) (((long long) k * i) % kSize);
                        a += wave[(size_t) i] * cosT[(size_t) idx];
                        b += wave[(size_t) i] * sinT[(size_t) idx];
                    }
                    re[(size_t) k] = a * 2.0 / kSize;
                    im[(size_t) k] = b * 2.0 / kSize;
                }

                double peak = 1.0e-9;
                std::vector<double> full (kSize);
                for (int mip = 0; mip < kMips; ++mip)
                {
                    for (int i = 0; i < kSize; ++i)
                    {
                        double v = 0.0;
                        for (int k = 1; k <= harm[mip]; ++k)
                        {
                            const int idx = (int) (((long long) k * i) % kSize);
                            v += re[(size_t) k] * cosT[(size_t) idx] + im[(size_t) k] * sinT[(size_t) idx];
                        }
                        full[(size_t) i] = v;
                        if (mip == 0) peak = std::max (peak, std::abs (v));
                    }
                    // meme gain pour tous les mips (celui de la version la plus riche)
                    float* dst = data.data() + ((((size_t) tb * kMips + (size_t) mip) * kFrames + (size_t) f) * kSize);
                    for (int i = 0; i < kSize; ++i) dst[i] = (float) (full[(size_t) i] / peak);
                }
            }
        }
    }

    const WavetableBank& WavetableBank::get()
    {
        static const WavetableBank bank;
        return bank;
    }

    float WavetableBank::read (int table, float pos, double phase, float inc) const noexcept
    {
        table = juce::jlimit (0, kNumWavetables - 1, table);
        const float maxHarm = 0.5f / juce::jmax (1.0e-6f, inc);
        const int mip = maxHarm >= 96.0f ? 0 : (maxHarm >= 32.0f ? 1 : (maxHarm >= 12.0f ? 2 : 3));

        const float fp = juce::jlimit (0.0f, 1.0f, pos) * (float) (kFrames - 1);
        const int f0 = juce::jmin ((int) fp, kFrames - 2);
        const float ff = fp - (float) f0;

        const double ip = (phase - std::floor (phase)) * kSize;
        const int i0 = (int) ip & (kSize - 1);
        const int i1 = (i0 + 1) & (kSize - 1);
        const float fr = (float) (ip - std::floor (ip));

        const float* a = frame (table, mip, f0);
        const float* b = frame (table, mip, f0 + 1);
        const float va = a[i0] + fr * (a[i1] - a[i0]);
        const float vb = b[i0] + fr * (b[i1] - b[i0]);
        return va + ff * (vb - va);
    }

    float fastSin (double phase01) noexcept
    {
        static const std::vector<float> table = []
        {
            std::vector<float> t (4097);
            for (int i = 0; i <= 4096; ++i) t[(size_t) i] = (float) std::sin (twoPi * i / 4096.0);
            return t;
        }();
        const double p = (phase01 - std::floor (phase01)) * 4096.0;
        const int i = (int) p;
        const float fr = (float) (p - i);
        return table[(size_t) i] + fr * (table[(size_t) i + 1] - table[(size_t) i]);
    }
}

