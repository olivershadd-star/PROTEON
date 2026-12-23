#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
namespace anks {
// 1.14.0 : bruit du chassis, du blanc (brillant) au rose (plus doux, filtre de Paul Kellet).
class ChassisNoise {
public:
    void reset(uint32_t seed) {
        state = seed ? seed : 0x9e3779b9u;
        b0 = b1 = b2 = b3 = b4 = b5 = b6 = 0;
    }
    double next(double color) {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        const double white = double(state) / 4294967295.0 * 2 - 1;
        if (color <= 0)
            return white;
        b0 = .99886 * b0 + white * .0555179;
        b1 = .99332 * b1 + white * .0750759;
        b2 = .96900 * b2 + white * .1538520;
        b3 = .86650 * b3 + white * .3104856;
        b4 = .55000 * b4 + white * .5329522;
        b5 = -.7616 * b5 - white * .0168980;
        const double pink = (b0 + b1 + b2 + b3 + b4 + b5 + b6 + white * .5362) * .11;
        b6 = white * .115926;
        return white + color * (pink - white);
    }

private:
    uint32_t state = 0x9e3779b9u;
    double b0 = 0, b1 = 0, b2 = 0, b3 = 0, b4 = 0, b5 = 0, b6 = 0;
};
// Sous-oscillateur : carre une octave sous l'oscillateur A, bords adoucis (pas de repliement dur).
class SubOscillator {
public:
    void reset(double start) { phase = start - std::floor(start); }
    void setIncrement(double value) { increment = std::clamp(value, 0., .45); }
    // 1.16.0 : forme (0 sinus, 1 carre = forme d'avant, 2 impulsion etroite a 25 %).
    void setShape(int value) { shape = std::clamp(value, 0, 2); }
    double next() {
        if (shape != 1)
            return nextShaped();
        double y = phase < .5 ? 1. : -1.;
        y += blep(phase);
        y -= blep(std::fmod(phase + .5, 1.));
        phase += increment;
        phase -= std::floor(phase);
        return y * .25;
    }

private:
    double phase = 0, increment = 0;
    int shape = 1;
    double nextShaped() {
        double y = 0;
        if (shape == 0)
            y = std::sin(6.283185307179586 * phase);
        else {
            y = phase < .25 ? 1. : -1.;
            y += blep(phase);
            y -= blep(std::fmod(phase + .75, 1.));
            y += .5;
        }
        phase += increment;
        phase -= std::floor(phase);
        return y * .25;
    }
    double blep(double t) const {
        if (increment <= 0)
            return 0;
        if (t < increment) {
            t /= increment;
            return t + t - t * t - 1;
        }
        if (t > 1 - increment) {
            t = (t - 1) / increment;
            return t * t + t + t + 1;
        }
        return 0;
    }
};
} // namespace anks
