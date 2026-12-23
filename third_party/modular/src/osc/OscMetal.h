#pragma once
#include "OscEngine.h"
namespace anks::osc {
// 1.16.1, type Metal : jusqu'a 8 resonances accordees selon un modele (cloche, gong, plaque, tuyau, barre,
// felee, fer-blanc, enclume) et frappees par un coup. Rapports et formules repris de RMC7 (meme auteur).
// Chaque resonance peut avoir une jumelle legerement desaccordee (battements). Les coefficients sont
// recalcules tous les 32 echantillons (derive lente, modulation), jamais de calcul lourd par echantillon.
class MetalOsc {
public:
    static constexpr int modes = 8;
    void prepare(double sr) {
        rate = sr;
        dc.prepare(sr);
    }
    void start(const OscStart& s) {
        random.seed(s.seed * 2166136261u + 13);
        for (int m = 0; m < modes; ++m) {
            auto& mode = table[size_t(m)];
            mode.spread = random.bipolar();
            mode.main = {};
            mode.twin = {};
            mode.drift = {};
        }
        const double v = std::clamp(s.velocity, 0., 1.);
        const double hard = std::clamp(hardness + velocityHard * (v - 1), 0., 1.);
        strikeTone.set(300 * std::exp2(hard * 6), rate);
        strikeTone.state = 0;
        strikeSamples = long(rate * (.012 - hard * .01));
        level = s.velocity;
        age = 0;
        countdown = 0;
        dc = {};
        dc.prepare(rate);
        lowCut.state = 0;
    }
    void configure(const OscValues& k, double hz) {
        baseHz = hz;
        model = std::clamp(int(k[0] + .5), 0, 7);
        decay = k[1];
        brightness = k[2];
        inharmonic = k[3];
        count = std::clamp(int(k[4] + .5), 2, modes);
        strike = std::clamp(int(k[5] + .5), 0, 2);
        hardness = k[6];
        damping = k[7];
        stretch = k[8];
        beating = k[9];
        velocityHard = k[10];
        sustain = k[11];
        position = k[12];
        driftAmount = k[13];
        saturation = k[14];
        lowCut.set(k[15], rate);
    }
    double next(const OscIn& in) {
        if (countdown-- <= 0)
            coefficients(in);
        double x = hit();
        if (sustain > 0)
            x += random.bipolar() * sustain * .02;
        double y = 0;
        for (int m = 0; m < count; ++m) {
            auto& mode = table[size_t(m)];
            y += mode.main.next(x, mode);
            if (beating > 0)
                y += mode.twin.next(x, mode, true);
        }
        core.advance(std::min(.45, baseHz * in.pitchRatio / rate));
        ++age;
        y = saturate(lowCut.high(dc.next(y)), saturation);
        return std::tanh(y * .5) * .45;
    }
    double peek(double) const { return 0; }
    void setPhase(double) {}
    const PhaseCore& phaseCore() const { return core; }

private:
    struct Mode;
    struct Pole {
        double y1 = 0, y2 = 0;
        double next(double x, const Mode& m, bool twin = false) {
            const double a1 = twin ? m.twinA1 : m.a1;
            const double y = a1 * y1 + m.a2 * y2 + m.gain * x;
            y2 = y1;
            y1 = y;
            return y;
        }
    };
    struct Mode {
        double a1 = 0, twinA1 = 0, a2 = 0, gain = 0, spread = 0;
        Pole main, twin;
        SoftRandom drift;
    };
    static constexpr double ratios[8][8] = {
        {1, 2, 2.4, 3, 4.5, 5.33, 6.75, 8.1},          {1, 1.52, 2, 2.61, 3.15, 3.97, 4.7, 5.88},
        {1, 1.59, 2.14, 2.3, 2.65, 2.92, 3.5, 4.15},   {1, 2.76, 5.4, 8.93, 13.3, 18.6, 24.8, 31.9},
        {1, 3.99, 9.85, 18.3, 29.2, 42.5, 58.3, 76.5}, {1, 1.13, 1.97, 2.31, 3.07, 3.71, 4.43, 5.79},
        {1, 1.41, 1.73, 2.23, 2.65, 3.16, 3.6, 4.12},  {1, 2.83, 3.71, 5.17, 6.62, 7.95, 9.12, 11.4}};
    static constexpr int block = 32;
    std::array<Mode, modes> table{};
    PhaseCore core;
    Random random;
    OnePole strikeTone, lowCut;
    DcBlock dc;
    double rate = 48000, baseHz = 220, decay = 1.5, brightness = .5, inharmonic = 0, hardness = .6;
    double damping = .3, stretch = 0, beating = 0, velocityHard = .3, sustain = 0, position = .3;
    double driftAmount = 0, saturation = 0, level = 1;
    int model = 0, count = 8, strike = 0, countdown = 0;
    long age = 0, strikeSamples = 200;
    double hit() {
        if (age >= strikeSamples)
            return 0;
        double x = 0;
        if (strike == 0)
            x = age == 0 ? 1. : 0.;
        else if (strike == 1)
            x = random.bipolar() * .5;
        else
            x = std::sin(3.141592653589793 * double(age) / double(std::max(1L, strikeSamples))) * .3;
        return strikeTone.low(x) * level;
    }
    // Frequence, duree et niveau de chaque resonance (formules de RMC7) ; la jumelle est un peu au-dessus.
    void coefficients(const OscIn& in) {
        countdown = block - 1;
        const double hz = baseHz * in.pitchRatio;
        const double bright = std::clamp(brightness + in.shapeMod * .5, 0., 1.);
        const double where = std::clamp(position + in.widthMod * .5, .01, .99);
        const double base = decay * (1 + in.env);
        for (int m = 0; m < count; ++m) {
            auto& mode = table[size_t(m)];
            double ratio = std::pow(ratios[model][m], 1 + stretch * .3);
            ratio *= 1 + inharmonic * .08 * mode.spread * (m > 0);
            if (driftAmount > 0)
                ratio *= 1 + driftAmount * .004 * mode.drift.next(.5 * block / rate, random);
            const double w = tau * hz * ratio / rate;
            if (w >= 3.0) {
                mode.gain = 0;
                continue;
            }
            const double seconds = base / (1 + m * (1.3 - (1 - damping)));
            const double r = std::exp(std::log(.001) / (rate * std::max(.01, seconds)));
            const double strikeWeight = .3 + .7 * std::abs(std::sin(3.141592653589793 * (m + 1) * where));
            mode.a1 = 2 * r * std::cos(w);
            mode.twinA1 = 2 * r * std::cos(std::min(3.0, w * (1 + beating * .004)));
            mode.a2 = -r * r;
            mode.gain = std::pow(.3 + .65 * bright, m) * std::sin(w) * strikeWeight;
        }
    }
};
} // namespace anks::osc
