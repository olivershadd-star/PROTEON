#pragma once
#include "OscEngine.h"
namespace anks::osc {
// 1.16.0, type Numerique sale : formes volontairement non lissees (le repliement fait partie du son), repli,
// masque de bits, seuil, reduction de bits et de frequence, marches, arpege facon chiptune. Idees de
// l'oscillateur Alias de Surge XT (GPL 3), du chiptune de Plaits et des tables DIGITAL / CRUSH de RMC7,
// reecrites ici.
class DirtyOsc {
public:
    void prepare(double sr) {
        rate = sr;
        dc.prepare(sr);
    }
    void start(const OscStart& s) {
        if (!s.keepPhase)
            core.phase = wrap(s.phase);
        arpPhase = 0;
        arpStep = 0;
        holdCount = 0;
        held = 0;
        motion.reset(0);
        tone.state = 0;
    }
    void configure(const OscValues& k, double hz) {
        baseHz = hz;
        shape = std::clamp(int(k[0] + .5), 0, 5);
        wrapAmount = k[1];
        mask = int(k[2] + .5);
        threshold = k[3];
        levels = std::exp2(std::clamp(int(k[4] + .5), 1, 16)) / 2;
        hold = 1 + int(k[5] * 63);
        steps = std::max(2., k[6]);
        width = k[7];
        arp = std::clamp(int(k[8] + .5), 0, 6);
        arpRate = k[9] / rate;
        envMask = k[10];
        envWrap = k[11];
        motionRate = k[12] / rate;
        motionAmount = k[13];
        if (k[14] >= 19999)
            tone.open();
        else
            tone.set(k[14], rate);
        gain = dbToGain(k[15]);
    }
    double next(const OscIn& in) {
        double ratio = in.pitchRatio * arpeggio();
        const double dt = std::min(.45, baseHz * ratio / rate);
        const double w = std::clamp(width + in.widthMod * .45, .02, .98);
        double y = naive(wrap(core.phase + in.pm), w);
        core.advance(dt);
        double wrapping = wrapAmount + envWrap * in.env + in.shapeMod * .5;
        if (motionAmount > 0)
            wrapping += motionAmount * .5 * motion.triangle(motionRate);
        if (wrapping > 0)
            y = wrap((y * (1 + wrapping * 7) + 1) * .5) * 2 - 1;
        const int m = std::clamp(mask + int(envMask * in.env * 255), 0, 255);
        if (m > 0 && std::abs(y) >= threshold) {
            const int q = std::clamp(int((y * .5 + .5) * 255), 0, 255) ^ m;
            y = double(q) / 255 * 2 - 1;
        } else if (threshold > 0 && std::abs(y) < threshold)
            y = 0;
        y = std::round(y * levels) / levels;
        if (hold > 1) {
            if (holdCount <= 0) {
                held = y;
                holdCount = hold;
            }
            --holdCount;
            y = held;
        }
        return tone.low(dc.next(y)) * gain * .25;
    }
    double peek(double p) const { return naive(wrap(p), width) * gain * .25; }
    void setPhase(double p) { core.phase = wrap(p); }
    const PhaseCore& phaseCore() const { return core; }

private:
    PhaseCore core;
    Motion motion;
    OnePole tone;
    DcBlock dc;
    double rate = 48000, baseHz = 220, wrapAmount = 0, threshold = 0, levels = 32768, steps = 16, width = .5;
    double arpRate = 0, envMask = 0, envWrap = 0, motionRate = 0, motionAmount = 0, gain = 1;
    double arpPhase = 0, held = 0;
    int shape = 0, mask = 0, hold = 1, holdCount = 0, arp = 0, arpStep = 0;
    double naive(double p, double w) const {
        switch (shape) {
            case 1:
                return p < w ? 1. : -1.;
            case 2:
                return 1 - 4 * std::abs(p - .5);
            case 3:
                return sine(p);
            case 4:
                return std::floor(p * steps) / (steps - 1) * 2 - 1;
            case 5: {
                const double tri = 1 - 4 * std::abs(p - .5);
                return std::round(tri * 7.5) / 7.5;
            }
            default:
                return 2 * p - 1;
        }
    }
    // Arpege facon chiptune : la note saute entre les intervalles de l'accord choisi.
    double arpeggio() {
        if (arp == 0)
            return 1;
        static constexpr int sizes[7] = {1, 2, 2, 2, 2, 3, 3};
        static constexpr int notes[7][3] = {{0, 0, 0}, {0, 12, 0}, {0, 7, 0}, {0, 4, 0},
                                            {0, 3, 0}, {0, 4, 7},  {0, 3, 7}};
        arpPhase += arpRate;
        if (arpPhase >= 1) {
            arpPhase -= std::floor(arpPhase);
            arpStep = (arpStep + 1) % sizes[arp];
        }
        return std::exp2(notes[arp][arpStep] / 12.);
    }
};
} // namespace anks::osc
