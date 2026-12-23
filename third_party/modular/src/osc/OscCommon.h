#pragma once
// 1.16.0 : petites pieces communes aux types d'oscillateur. Rien n'est reserve en memoire pendant le
// calcul du son ; tout est pose a la preparation.
// Les fonctions de correction des sauts (ThisBlep, NextBlep, integrees) viennent de stmlib/dsp/polyblep.h,
// Emilie Gillet, licence MIT (voir third_party/plaits/LICENSE).
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
namespace anks::osc {
inline constexpr double tau = 6.283185307179586476925;
inline double wrap(double p) {
    return p - std::floor(p);
}
// Correction d'un saut de valeur survenu a la fraction t d'echantillon (0..1), sur deux echantillons.
inline double thisBlep(double t) {
    return .5 * t * t;
}
inline double nextBlep(double t) {
    const double u = 1 - t;
    return -.5 * u * u;
}
// Correction d'un saut de pente (coin d'un triangle).
inline double nextIntegratedBlep(double t) {
    const double t1 = .5 * t;
    const double t2 = t1 * t1;
    return .1875 - t1 + 1.5 * t2 - t2 * t2;
}
inline double thisIntegratedBlep(double t) {
    return nextIntegratedBlep(1 - t);
}
// Correction polynomiale d'un saut place a la phase 0 (scie, carre) : increment dt par echantillon.
inline double polyBlep(double t, double dt) {
    if (dt <= 0)
        return 0;
    if (t < dt) {
        t /= dt;
        return t + t - t * t - 1;
    }
    if (t > 1 - dt) {
        t = (t - 1) / dt;
        return t * t + t + t + 1;
    }
    return 0;
}
// Sinus par table (phase en cycles), partagee entre toutes les voix, construite une fois.
class SineTable {
public:
    static constexpr int size = 4096;
    static const SineTable& shared() {
        static const SineTable table;
        return table;
    }
    double at(double phase) const {
        const double p = wrap(phase) * size;
        const int i = int(p);
        const double f = p - i;
        return data[size_t(i)] + f * (data[size_t(i + 1)] - data[size_t(i)]);
    }

private:
    std::array<double, size + 1> data{};
    SineTable() {
        for (int i = 0; i <= size; ++i)
            data[size_t(i)] = std::sin(tau * i / size);
    }
};
inline double sine(double phase) {
    return SineTable::shared().at(phase);
}
// Hasard rapide et reproductible (graine par note).
struct Random {
    uint32_t state = 0x9e3779b9u;
    void seed(uint32_t s) { state = s ? s : 0x9e3779b9u; }
    double next() {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return double(state) / 4294967295.0;
    }
    double bipolar() { return next() * 2 - 1; }
};
// Hasard doux : une nouvelle cible au hasard a chaque periode, atteinte en glissant (-1..1).
struct SoftRandom {
    double value = 0, target = 0, phase = 0;
    double next(double increment, Random& r) {
        phase += increment;
        if (phase >= 1) {
            phase -= std::floor(phase);
            target = r.bipolar();
        }
        value += std::min(1., increment * 4) * (target - value);
        return value;
    }
};
// Mouvement lent : sinus ou triangle (0..1 de melange vers le hasard doux).
struct Motion {
    double phase = 0;
    SoftRandom soft;
    void reset(double start) {
        phase = start;
        soft = {};
    }
    double triangle(double increment) {
        phase = wrap(phase + increment);
        return 1 - 4 * std::abs(phase - .5);
    }
    double sinus(double increment) {
        phase = wrap(phase + increment);
        return sine(phase);
    }
};
// Filtre passe-bas a un pole (brillance) ; coefficient calcule hors de la boucle.
struct OnePole {
    double state = 0, coefficient = 1;
    void set(double hz, double rate) {
        coefficient = 1 - std::exp(-tau * std::clamp(hz, 5., rate * .49) / rate);
    }
    void open() { coefficient = 1; }
    double low(double x) {
        state += coefficient * (x - state);
        return state;
    }
    double high(double x) { return x - low(x); }
};
// Brillance 0..1 -> frequence de coupure (1 = filtre ouvert).
inline void setBrightness(OnePole& f, double amount, double rate) {
    if (amount >= .999)
        f.open();
    else
        f.set(80 * std::pow(rate * .45 / 80, std::clamp(amount, 0., 1.)), rate);
}
// Bloqueur de continu (5 Hz).
struct DcBlock {
    double x1 = 0, y1 = 0, r = .9995;
    void prepare(double rate) { r = 1 - tau * 5 / rate; }
    double next(double x) {
        const double y = x - x1 + r * y1;
        x1 = x;
        y1 = y;
        return y;
    }
};
// Filtre a variables d'etat (forme Cytomic / TPT) : passe-bas, passe-bande, passe-haut en meme temps.
struct Svf {
    double ic1 = 0, ic2 = 0, g = .1, k = 1.4, a1 = 1, a2 = 0, a3 = 0;
    void set(double hz, double q, double rate) {
        g = std::tan(3.141592653589793 * std::clamp(hz, 10., rate * .45) / rate);
        k = 1 / std::max(.5, q);
        a1 = 1 / (1 + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }
    struct Out {
        double low, band, high;
    };
    Out next(double x) {
        const double v3 = x - ic2;
        const double v1 = a1 * ic1 + a2 * v3;
        const double v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2 * v1 - ic1;
        ic2 = 2 * v2 - ic2;
        return {v2, v1, x - k * v1 - v2};
    }
    void reset() { ic1 = ic2 = 0; }
};
// Repli d'onde doux (sinus) ; amount 0 = signal intact.
inline double fold(double x, double amount) {
    if (amount <= 0)
        return x;
    const double folded = std::sin(x * (1 + amount * 6) * 1.5707963267948966);
    return x + std::min(1., amount * 4) * (folded - x);
}
// Saturation douce normalisee ; amount 0 = signal intact.
inline double saturate(double x, double amount) {
    if (amount <= 0)
        return x;
    const double drive = 1 + amount * 5;
    return std::tanh(x * drive) / std::tanh(drive);
}
// Ecarts d'accord de l'unisson (en fraction de l'ecart total) pour 1 a 4 voix.
inline double unisonOffset(int voices, int index) {
    static constexpr double two[] = {-.5, .5};
    static constexpr double three[] = {-.5, 0, .5};
    static constexpr double four[] = {-.5, -.1667, .1667, .5};
    // 1.16.2 : les voix au-dela du nombre choisi ne jouent pas (on ne lit plus au-dela des tables).
    if (index < 0 || index >= voices)
        return 0;
    if (voices == 2)
        return two[index];
    if (voices == 3)
        return three[index];
    if (voices == 4)
        return four[index];
    return 0;
}
inline double dbToGain(double db) {
    return std::pow(10., db / 20);
}
} // namespace anks::osc
