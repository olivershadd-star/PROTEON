#pragma once
#include "OscEngine.h"
namespace anks::osc {
// 1.16.0, type Bruit : blanc, rose, brun, crepitement, metal (6 carres inharmoniques facon cymbale 808 qui
// suivent la note), d'apres le bruit de RMC7. Bruit echantillonne (horloge), correlation, filtre qui peut
// suivre la note, coupe-bas et coupe-haut.
class NoiseOsc {
public:
    void prepare(double sr) { rate = sr; }
    void start(const OscStart& s) {
        random.seed(s.seed * 2654435761u + 101);
        filter.reset();
        clock = 1;
        held = smooth = brown = crackle = 0;
        pink.fill(0);
        motion.reset(0);
        if (!s.keepPhase)
            metal.fill(0);
    }
    void configure(const OscValues& k, double hz) {
        baseHz = hz;
        color = std::clamp(int(k[0] + .5), 0, 4);
        center = k[1];
        width = k[2];
        resonance = k[3];
        follow = k[4];
        clockAmount = k[5];
        correlation = k[6];
        density = k[7];
        metalHeight = k[8];
        stretch = k[9];
        envFilter = k[10];
        motionRate = k[11] / rate;
        motionAmount = k[12];
        lowCut.set(k[13], rate);
        if (k[14] >= 19999)
            highCut.open();
        else
            highCut.set(k[14], rate);
        gain = dbToGain(k[15]);
    }
    double next(const OscIn& in) {
        const double hz = baseHz * in.pitchRatio;
        const double track = std::pow(std::max(1., hz) / 261.63, follow);
        double x = source(hz);
        if (clockAmount > 0) {
            clock += std::min(1., 20 * std::exp2(clockAmount * 11) * track / rate);
            if (clock >= 1) {
                clock -= std::floor(clock);
                held = x;
            }
            x = held;
        }
        if (correlation > 0) {
            smooth += (1 - correlation * .995) * (x - smooth);
            x = smooth;
        }
        if (width < .999 || resonance > 0) {
            double fc = center * track * std::exp2(envFilter * 4 * in.env + in.shapeMod * 2);
            if (motionAmount > 0)
                fc *= std::exp2(motionAmount * 2 * motion.triangle(motionRate));
            filter.set(fc, .7 + resonance * 20, rate);
            const auto out = filter.next(x);
            const double open = std::clamp(width + in.widthMod * .5, 0., 1.);
            x = open * x + (1 - open) * out.band * (1 + resonance * 2);
        }
        x = highCut.low(lowCut.high(x));
        return x * gain * .25;
    }
    double peek(double) const { return 0; }
    void setPhase(double) {}
    const PhaseCore& phaseCore() const { return core; }

private:
    PhaseCore core;
    Random random;
    Svf filter;
    OnePole lowCut, highCut;
    Motion motion;
    std::array<double, 3> pink{};
    std::array<double, 6> metal{};
    double rate = 48000, baseHz = 220, center = 2000, width = 1, resonance = 0, follow = 0;
    double clockAmount = 0, correlation = 0, density = .3, metalHeight = 1, stretch = 0, envFilter = 0;
    double motionRate = 0, motionAmount = 0, gain = 1, clock = 1, held = 0, smooth = 0, brown = 0;
    double crackle = 0;
    int color = 0;
    double source(double hz) {
        const double w = random.bipolar();
        switch (color) {
            case 1:
                pink[0] = .99765 * pink[0] + w * .099046;
                pink[1] = .963 * pink[1] + w * .2965164;
                pink[2] = .57 * pink[2] + w * 1.0526913;
                return (pink[0] + pink[1] + pink[2] + w * .1848) * .3;
            case 2:
                brown = (brown + .02 * w) / 1.02;
                return brown * 3.5;
            case 3:
                if (random.next() < .0005 + density * .01)
                    crackle = random.bipolar();
                crackle *= .93;
                return crackle * 1.5;
            case 4:
                return metallic(hz);
            default:
                return w;
        }
    }
    double metallic(double hz) {
        static constexpr double ratios[6] = {1.0, 1.4471, 1.6170, 1.9265, 2.5028, 2.6637};
        double sum = 0;
        for (size_t k = 0; k < 6; ++k) {
            const double r = std::pow(ratios[k], 1 + stretch * .5);
            metal[k] = wrap(metal[k] + std::min(.45, hz * metalHeight * r / rate));
            sum += metal[k] < .5 ? 1. : -1.;
        }
        return sum / 6;
    }
};
} // namespace anks::osc
