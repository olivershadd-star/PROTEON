#pragma once
// 1.16.0 : tables d'onde du type Table d'onde. Treize tables calculees par formule, construites une seule
// fois hors du calcul du son : la table classique de MODULAR (sinus > triangle > scie > carre) et les douze
// tables de RMC7 (Aniki Shad / ANKS Labs, AGPL, third_party/rmc/DSP/Wavetables.cpp), recalculees ici en
// double precision. Chaque table : 16 images de 1024 points, 8 versions de plus en plus douces selon la
// hauteur (pas de repliement dans l'aigu). La table de l'utilisateur (Ma table) a la meme forme.
#include "OscCommon.h"
#include <complex>
#include <vector>
namespace anks::osc {
inline constexpr int tablePoints = 1024, tableFrames = 16, tableMips = 8;
inline constexpr std::array<int, tableMips> mipHarmonics{{480, 240, 120, 60, 30, 15, 7, 3}};
// Transformee de Fourier rapide (taille puissance de 2), utilisee seulement a la construction.
inline void fft(std::vector<std::complex<double>>& a, bool inverse) {
    const size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; ++i) {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1)
            j ^= bit;
        j ^= bit;
        if (i < j)
            std::swap(a[i], a[j]);
    }
    for (size_t len = 2; len <= n; len <<= 1) {
        const double angle = (inverse ? tau : -tau) / double(len);
        const std::complex<double> step(std::cos(angle), std::sin(angle));
        for (size_t i = 0; i < n; i += len) {
            std::complex<double> w(1);
            for (size_t k = 0; k < len / 2; ++k) {
                const auto u = a[i + k];
                const auto v = a[i + k + len / 2] * w;
                a[i + k] = u + v;
                a[i + k + len / 2] = u - v;
                w *= step;
            }
        }
    }
    if (inverse)
        for (auto& x : a)
            x /= double(n);
}
// Une ou plusieurs tables : [table][mip][image][point], 1025 points par image (le dernier = le premier).
class WaveBank {
public:
    static constexpr int stride = tablePoints + 1;
    int tables = 0, frames = tableFrames;
    std::vector<float> data;
    void allocate(int count, int frameCount) {
        tables = count;
        frames = std::clamp(frameCount, 1, tableFrames);
        data.assign(size_t(tables) * tableMips * tableFrames * stride, 0.f);
    }
    // Pose une image a partir d'un cycle echantillonne (n points, n puissance de 2 >= 2048 conseille).
    void setFrame(int table, int frame, const std::vector<double>& cycle) {
        std::vector<std::complex<double>> spectrum(cycle.begin(), cycle.end());
        fft(spectrum, false);
        const size_t n = spectrum.size();
        double peak = 1e-9;
        for (int mip = 0; mip < tableMips; ++mip) {
            std::vector<std::complex<double>> part(tablePoints);
            const int limit = std::min(mipHarmonics[size_t(mip)], tablePoints / 2 - 1);
            for (int h = 1; h <= limit && size_t(h) < n / 2; ++h) {
                const auto c = spectrum[size_t(h)] * (double(tablePoints) / double(n));
                part[size_t(h)] = c;
                part[size_t(tablePoints - h)] = std::conj(c);
            }
            fft(part, true);
            if (mip == 0)
                for (const auto& v : part)
                    peak = std::max(peak, std::abs(v.real()));
            float* out = frameData(table, mip, frame);
            for (int i = 0; i < tablePoints; ++i)
                out[i] = float(part[size_t(i)].real() / peak);
            out[tablePoints] = out[0];
        }
    }
    // Lecture : position 0..1 dans les images, phase en cycles ;
    // stepped = sans glisser d'une image a l'autre.
    double read(int table, double position, double phase, int mip, bool stepped) const {
        const double fp = std::clamp(position, 0., 1.) * double(frames - 1);
        int f0 = std::min(int(fp), std::max(0, frames - 2));
        double ff = frames > 1 ? fp - f0 : 0;
        if (stepped) {
            f0 = std::min(int(fp + .5), frames - 1);
            ff = 0;
        }
        const double x = wrap(phase) * tablePoints;
        const int i = int(x);
        const double fr = x - i;
        const float* a = frameData(table, mip, f0);
        const double va = a[i] + fr * (a[i + 1] - a[i]);
        if (ff <= 0)
            return va;
        const float* b = frameData(table, mip, f0 + 1);
        const double vb = b[i] + fr * (b[i + 1] - b[i]);
        return va + ff * (vb - va);
    }
    static int mipFor(double hz, double rate) {
        int m = 0;
        while (m < tableMips - 1 && double(mipHarmonics[size_t(m)]) * hz > rate * .48)
            ++m;
        return m;
    }

private:
    float* frameData(int table, int mip, int frame) {
        return data.data() +
               ((size_t(table) * tableMips + size_t(mip)) * tableFrames + size_t(frame)) * stride;
    }
    const float* frameData(int table, int mip, int frame) const {
        return data.data() +
               ((size_t(table) * tableMips + size_t(mip)) * tableFrames + size_t(frame)) * stride;
    }
};
// Formes des tables (t = image 0..1, x = phase 0..1), d'apres RMC7.
inline double tableShape(int table, double t, double x, const std::vector<double>& noise) {
    switch (table) {
        case 0: {
            const double sinus = std::sin(tau * x);
            const double tri = x < .25 ? 4 * x : x < .75 ? 2 - 4 * x : 4 * x - 4;
            const double saw = x < .5 ? 2 * x : 2 * x - 2;
            const double sqr = x < .5 ? 1. : -1.;
            const double shapes[] = {sinus, tri, saw, sqr};
            const double pos = t * 3;
            const int seg = std::min(2, int(pos));
            return shapes[seg] + (pos - seg) * (shapes[seg + 1] - shapes[seg]);
        }
        case 1:
            return (1 - 2 * x) * (1 - t) + (x < .5 ? 1. : -1.) * t;
        case 2:
            return x < .5 - .47 * t ? 1. : -1.;
        case 3:
            return 1 - 2 * wrap(x * (1 + 6 * t));
        case 4:
            return std::sin((1 + 7 * t) * std::sin(tau * x) * 1.5707963267948966);
        case 5:
            return std::sin(tau * x * (2 + 14 * t)) * (1 - x) * (1 - x) * 1.6;
        case 6:
            return std::sin(tau * x + (.5 + 5.5 * t) * std::sin(tau * 2 * x + t * 3));
        case 7: {
            static constexpr int h[] = {1, 7, 11, 13, 17, 19, 23};
            double v = 0;
            for (int k = 0; k < 7; ++k)
                v += std::sin(tau * x * h[k]) * (k == 0 ? 1 - .7 * t : t * (.9 - .08 * k));
            return v * .6;
        }
        case 8: {
            const double steps = std::round(32 - 29 * t);
            return std::round(std::sin(tau * x) * steps) / steps;
        }
        case 9: {
            double v = 0;
            for (int k = 1; k < 40; k += 2)
                v += std::sin(tau * x * k) * std::pow(double(k), -(2 - 1.2 * t)) * (k % 4 == 1 ? 1. : -1.);
            return v * 1.1;
        }
        case 10: {
            const double q = std::round(64 - 61 * t);
            return std::sin(tau * std::floor(x * q) / q);
        }
        case 11:
            return (1 - x) * std::sin(tau * x * (1 + 15 * t)) * 1.2;
        default: {
            double v = 0;
            for (int k = 1; k <= 96; ++k) {
                const double keep = noise[size_t(k - 1)] > t * .9 ? 1. : 0.;
                v += keep * std::sin(tau * x * k + noise[size_t((k * 7) % 96)] * tau) / std::sqrt(double(k));
            }
            return v * .25;
        }
    }
}
// Les 13 tables integrees, construites une fois (premier appel, hors du calcul du son).
inline const WaveBank& builtInTables() {
    static const WaveBank bank = [] {
        WaveBank b;
        b.allocate(13, tableFrames);
        Random r;
        r.seed(777);
        std::vector<double> noise(96);
        for (auto& v : noise)
            v = r.next();
        std::vector<double> cycle(4096);
        for (int table = 0; table < 13; ++table)
            for (int f = 0; f < tableFrames; ++f) {
                const double t = double(f) / (tableFrames - 1);
                for (size_t i = 0; i < cycle.size(); ++i)
                    cycle[i] = tableShape(table, t, double(i) / double(cycle.size()), noise);
                b.setFrame(table, f, cycle);
            }
        return b;
    }();
    return bank;
}
} // namespace anks::osc
