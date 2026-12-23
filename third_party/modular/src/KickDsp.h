#pragma once
#include "RackTypes.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
namespace anks {
// KICK (1.12.3) : fabrique un corps de kick a chaque note, comme un oscillateur, une enveloppe
// branchee sur sa hauteur et un VCA d'un modulaire. La note part plus haut (Balayage) et retombe
// sur sa hauteur en Temps de chute ; Courbe choisit une chute ronde ou seche. Le corps est mono.
// Accord 0 = deux octaves sous la note jouee (Do4 -> Do2, 65 Hz).
// Mix au maximum = corps seul ; en le baissant, le son qui arrive se pose sur le corps.
class KickDsp {
public:
    static constexpr double octavesBelow = 24;
    void prepare(double sr) {
        rate = sr;
        slew = 1 - std::exp(-1 / (sr * .01));
        clickCoef = std::exp(-1 / (sr * .0008));
        clickSamples = int(sr * .005);
        reset();
    }
    // Debut de note : la chute repart du haut.
    void reset() {
        phase = 0;
        age = 0;
        amp = 1;
        clickEnv = 1;
        noise = 0x2545f491u;
        wet = 0;
    }
    // Velocite, niveau d'entree et coupe du mode Coupe (Engine.h).
    void setStrike(double value) { strike = value; }
    void configure(const RackParameters& r, double hz, bool first) {
        if (first)
            reset();
        enabled = r.on;
        const auto& l = r.life;
        base = std::clamp(hz * std::exp2((l[kk_tune] - octavesBelow) / 12), 5., rate * .2);
        sweep = std::clamp(l[kk_sweep], 0., 48.);
        sweepSamples = std::max(1., std::clamp(l[kk_time], 5., 200.) * .001 * rate);
        // Courbe 0 = chute ronde (droite en demi-tons), 1 = chute seche (tombe vite, puis glisse).
        power = std::exp2(3 * std::clamp(l[kk_curve], 0., 1.));
        decayCoef = std::exp(std::log(1e-3) / (std::clamp(l[kk_decay], 50., 2000.) * .001 * rate));
        click = std::clamp(l[kk_click], 0., 1.);
        mixTarget = std::clamp(r.mix, 0., 1.);
        levelTarget = std::pow(10., r.level / 20);
        if (first) {
            mix = mixTarget;
            level = levelTarget;
            wet = enabled ? 1 : 0;
        }
    }
    Stereo next(Stereo x) {
        wet += slew * ((enabled ? 1. : 0.) - wet);
        if (!enabled && wet < 1e-7) {
            wet = 0;
            return x;
        }
        mix += slew * (mixTarget - mix);
        level += slew * (levelTarget - level);
        const double body = nextBody() * strike;
        const double keep = 1 - mix;
        const double left = level * (body + keep * x.left), right = level * (body + keep * x.right);
        return {x.left + wet * (left - x.left), x.right + wet * (right - x.right)};
    }
    // Duree audible du coup, pour la queue de la voix (RackDsp.h).
    static double tailSeconds(const RackParameters& r) {
        return std::clamp(r.life[kk_decay], 50., 2000.) * .0015 + .02;
    }

private:
    double nextBody() {
        if (amp < 1e-5)
            return 0;
        double semis = 0;
        if (age < sweepSamples)
            semis = sweep * std::pow(1 - age / sweepSamples, power);
        phase += base * std::exp2(semis / 12) / rate;
        phase -= std::floor(phase);
        double y = std::sin(6.283185307179586 * phase) * amp;
        if (click > 0 && age < clickSamples) {
            noise ^= noise << 13;
            noise ^= noise >> 17;
            noise ^= noise << 5;
            y += click * .6 * clickEnv * (double(noise) / 4294967295.0 * 2 - 1);
            clickEnv *= clickCoef;
        }
        amp *= decayCoef;
        ++age;
        return .5 * y;
    }
    double rate = 48000, slew = .002, base = 65, sweep = 30, sweepSamples = 2160, power = 2.8,
           decayCoef = .999, click = .2, clickCoef = .97, mix = .8, mixTarget = .8, level = 1,
           levelTarget = 1, wet = 0, strike = 1, phase = 0, age = 0, amp = 1, clickEnv = 1;
    int clickSamples = 240;
    uint32_t noise = 0x2545f491u;
    bool enabled = true;
};
} // namespace anks
