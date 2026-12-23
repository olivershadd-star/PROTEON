#pragma once
#include "OscEngine.h"
namespace anks::osc {
// 1.16.0, type FM : une porteuse (P) et deux modulateurs (M1, M2) en modulation de phase, trois
// branchements, retour sur M1, enveloppe propre a l'intensite (attaque, declin, maintien).
// D'apres la FM de RMC7 (24 rapports) et la source FM de MODULAR.
class FmOsc {
public:
    void prepare(double sr) {
        rate = sr;
        dc.prepare(sr);
    }
    void start(const OscStart& s) {
        if (!s.keepPhase) {
            core.phase = wrap(s.phase);
            m1 = m2 = wrap(startPhase);
        }
        velocity = s.velocity;
        note = s.note;
        level = attackStep >= 1 ? 1 : 0;
        rising = attackStep < 1;
        last = 0;
        tone.state = 0;
    }
    void configure(const OscValues& k, double hz) {
        baseHz = hz;
        ratio1 = oscnames::fmRatioValues[std::clamp(int(k[0] + .5), 0, 23)] * std::exp2(k[1] / 1200);
        index1 = k[2];
        ratio2 = oscnames::fmRatioValues[std::clamp(int(k[3] + .5), 0, 23)];
        index2 = k[4];
        routing = std::clamp(int(k[5] + .5), 0, 2);
        feedback = k[6];
        fixed = k[7] > .5;
        attackStep = k[8] <= 0 ? 1 : 1 / (rate * k[8]);
        decayFactor = std::exp(std::log(.001) / (rate * std::max(.005, k[9])));
        sustain = k[10];
        velocityAmount = k[11];
        shape = std::clamp(int(k[12] + .5), 0, 2);
        keyTrack = k[13];
        setBrightness(tone, k[14], rate);
        startPhase = k[15];
    }
    double next(const OscIn& in) {
        stepEnvelope();
        double scale = level * (1 - velocityAmount + velocityAmount * velocity);
        if (keyTrack != 0)
            scale *= std::exp2(keyTrack * (note - 60) / 24);
        const double i1 = std::max(0., index1 + in.shapeMod * 4) * scale;
        const double i2 = std::max(0., index2 + in.widthMod * 4) * scale;
        const double hz = baseHz * in.pitchRatio;
        const double f1 = fixed ? ratio1 * 110 : hz * ratio1;
        const double f2 = hz * ratio2;
        double mod2 = wave(m2);
        double mod1 = wave(m1 + feedback * last * .25 + (routing == 1 ? i2 * mod2 / tau : 0));
        last = mod1;
        double phaseMod = i1 * mod1 / tau;
        if (routing == 2)
            phaseMod += i2 * mod2 / tau;
        const double y = sine(core.phase + in.pm + phaseMod);
        core.advance(std::min(.45, hz / rate));
        m1 = wrap(m1 + std::min(.45, f1 / rate));
        m2 = wrap(m2 + std::min(.45, f2 / rate));
        return tone.low(dc.next(y)) * .25;
    }
    double peek(double p) const { return sine(p) * .25; }
    void setPhase(double p) {
        core.phase = wrap(p);
        m1 = m2 = wrap(startPhase);
    }
    const PhaseCore& phaseCore() const { return core; }

private:
    PhaseCore core;
    OnePole tone;
    DcBlock dc;
    double rate = 48000, baseHz = 220, ratio1 = 2, index1 = 1.5, ratio2 = 1, index2 = 0, feedback = 0;
    double attackStep = 1, decayFactor = .999, sustain = 1, velocityAmount = 0, keyTrack = 0, startPhase = 0;
    double m1 = 0, m2 = 0, last = 0, level = 1, velocity = 1, note = 60;
    int routing = 0, shape = 0;
    bool fixed = false, rising = false;
    void stepEnvelope() {
        if (rising) {
            level = std::min(1., level + attackStep);
            rising = level < 1;
        } else
            level = sustain + (level - sustain) * decayFactor;
    }
    double wave(double p) const {
        if (shape == 1)
            return 1 - 4 * std::abs(wrap(p) - .5);
        if (shape == 2)
            return 2 * wrap(p) - 1;
        return sine(p);
    }
};
} // namespace anks::osc
