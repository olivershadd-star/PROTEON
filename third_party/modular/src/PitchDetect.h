#pragma once
#include <algorithm>
#include <cmath>
#include <vector>
namespace anks {
// 1.14.0 : note d'un sample, pour la racine (methode YIN : on cherche le retard ou le son
// se repete le mieux).
// Renvoie la note MIDI arrondie, ou -1 si le son n'a pas de note nette (bruit, percussion).
// Appele hors du calcul du son, au chargement d'un WAV.
struct PitchResult {
    int note = -1;
    double hz = 0, clarity = 0;
};
inline PitchResult detectPitch(const std::vector<float>& x, double rate) {
    const int window = int(std::min(4096., rate * .1));
    const int minLag = std::max(2, int(rate / 2000)), maxLag = int(rate / 30);
    if (int(x.size()) < window + maxLag + 2)
        return {};
    // Fenetre la plus forte des premieres secondes : on evite le silence de debut.
    size_t start = 0;
    double best = -1;
    const size_t limit = std::min(x.size() - size_t(window + maxLag + 1), size_t(rate * 2));
    for (size_t s = 0; s <= limit; s += size_t(window / 2)) {
        double e = 0;
        for (int i = 0; i < window; i += 4)
            e += double(x[s + size_t(i)]) * x[s + size_t(i)];
        if (e > best) {
            best = e;
            start = s;
        }
    }
    if (best < 1e-6)
        return {};
    std::vector<double> d(size_t(maxLag + 1), 0.);
    for (int lag = 1; lag <= maxLag; ++lag) {
        double sum = 0;
        for (int i = 0; i < window; ++i) {
            const double diff = double(x[start + size_t(i)]) - x[start + size_t(i + lag)];
            sum += diff * diff;
        }
        d[size_t(lag)] = sum;
    }
    // Difference normalisee : sous 0,15, le son se repete nettement.
    double running = 0;
    d[0] = 1;
    for (int lag = 1; lag <= maxLag; ++lag) {
        running += d[size_t(lag)];
        d[size_t(lag)] = running > 0 ? d[size_t(lag)] * lag / running : 1;
    }
    int lag = -1;
    for (int t = minLag; t < maxLag; ++t)
        if (d[size_t(t)] < .15) {
            while (t + 1 < maxLag && d[size_t(t + 1)] < d[size_t(t)])
                ++t;
            lag = t;
            break;
        }
    if (lag < 0)
        return {};
    const double a = d[size_t(lag - 1)], b = d[size_t(lag)], c = d[size_t(lag + 1)];
    const double shift = (a - 2 * b + c) != 0 ? .5 * (a - c) / (a - 2 * b + c) : 0;
    PitchResult r;
    r.hz = rate / (lag + std::clamp(shift, -1., 1.));
    r.clarity = 1 - b;
    r.note = int(std::lround(69 + 12 * std::log2(r.hz / 440)));
    if (r.note < 0 || r.note > 127)
        return {};
    return r;
}
} // namespace anks
