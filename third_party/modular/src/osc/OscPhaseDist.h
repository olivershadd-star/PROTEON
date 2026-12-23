#pragma once
#include "OscEngine.h"
namespace anks::osc {
// 1.16.1, type Distorsion de phase : un cosinus lu avec une phase tordue, facon Casio CZ (scie, carre,
// impulsion, double sinus, scie-impulsion) et les trois resonances fenetrees du CZ. Un triangle peut aussi
// pousser la phase (idee du moteur de Plaits, Emilie Gillet, MIT). Unisson de 1 a 4 voix.
class PhaseDistOsc {
public:
    void prepare(double sr) {
        rate = sr;
        dc.prepare(sr);
    }
    void start(const OscStart& s) {
        random.seed(s.seed * 668265263u + 7);
        for (int v = 0; v < 4; ++v) {
            auto& voice = voices[size_t(v)];
            if (!s.keepPhase)
                voice.phase = wrap(s.phase + startPhase + (v ? random.next() : 0));
            voice.modPhase = voice.phase;
        }
        core.phase = voices[0].phase;
        motion.reset(random.next());
        dc = {};
        dc.prepare(rate);
        tone.state = 0;
    }
    void configure(const OscValues& k, double hz) {
        baseHz = hz;
        shape = std::clamp(int(k[0] + .5), 0, 7);
        amount = k[1];
        resonance = k[2];
        asymmetry = k[3];
        envAmount = k[4];
        envResonance = k[5];
        window = k[6];
        setBrightness(tone, k[7], rate);
        triangle = k[8];
        triangleRatio = k[9];
        motionRate = k[10] / rate;
        motionAmount = k[11];
        saturation = k[12];
        count = std::clamp(int(k[13] + .5), 1, 4);
        for (int v = 0; v < 4; ++v)
            voices[size_t(v)].ratio = std::exp2(unisonOffset(count, v) * k[14] / 1200);
        startPhase = k[15];
        gain = 1 / std::sqrt(double(count));
    }
    double next(const OscIn& in) {
        double a = amount + envAmount * in.env + in.shapeMod * .5;
        if (motionAmount > 0)
            a += motionAmount * .5 * motion.sinus(motionRate);
        a = std::clamp(a, 0., 1.);
        const double r = std::clamp(resonance * std::exp2(envResonance * 3 * in.env), 1., 32.);
        const double skew = std::clamp(asymmetry + in.widthMod, -1., 1.);
        double y = 0;
        for (int v = 0; v < count; ++v) {
            auto& voice = voices[size_t(v)];
            const double dt = std::min(.45, baseHz * in.pitchRatio * voice.ratio / rate);
            double p = wrap(voice.phase + in.pm);
            if (triangle > 0)
                p = wrap(p + triangle * .25 * (1 - 4 * std::abs(voice.modPhase - .5)));
            y += cz(bend(p, skew), a, r);
            voice.modPhase = wrap(voice.modPhase + std::min(.45, dt * triangleRatio));
            if (v == 0)
                core.advance(dt);
            else
                voice.phase = wrap(voice.phase + dt);
        }
        voices[0].phase = core.phase;
        y = saturate(dc.next(y * gain), saturation);
        return tone.low(y) * .25;
    }
    double peek(double p) const { return cz(bend(wrap(p), asymmetry), amount, resonance) * gain * .25; }
    void setPhase(double p) {
        for (auto& v : voices)
            v.phase = wrap(p);
        core.phase = wrap(p);
    }
    const PhaseCore& phaseCore() const { return core; }

private:
    struct Voice {
        double phase = 0, modPhase = 0, ratio = 1;
    };
    std::array<Voice, 4> voices{};
    PhaseCore core;
    Random random;
    Motion motion;
    OnePole tone;
    DcBlock dc;
    double rate = 48000, baseHz = 220, amount = .6, resonance = 4, asymmetry = 0, envAmount = 0;
    double envResonance = 0, window = 0, triangle = 0, triangleRatio = 2, motionRate = 0, motionAmount = 0;
    double saturation = 0, startPhase = 0, gain = 1;
    int shape = 0, count = 1;
    static double cosine(double p) { return sine(p + .25); }
    // Asymetrie : la phase avance plus vite au debut ou a la fin du cycle (reste continue).
    static double bend(double p, double skew) {
        if (skew == 0)
            return p;
        return std::pow(p, std::exp2(skew * 1.5));
    }
    // Scie du CZ : la phase file jusqu'au coude, puis ralentit.
    static double sawWarp(double p, double a) {
        const double d = .5 - a * .49;
        return p < d ? p * .5 / d : .5 + (p - d) * .5 / (1 - d);
    }
    static double rush(double h, double a) { return std::min(1., h / (1 - a * .95)); }
    double cz(double p, double a, double r) const {
        switch (shape) {
            case 0:
                return -cosine(sawWarp(p, a));
            case 1: {
                const double h = p < .5 ? p * 2 : (p - .5) * 2;
                return -cosine((p < .5 ? 0 : .5) + rush(h, a) * .5);
            }
            case 2:
                return -cosine(rush(p, a));
            case 3:
                return -(cosine(p) * (1 - a) + cosine(2 * p) * a);
            case 4:
                return p < .5 ? -cosine(sawWarp(p * 2, a) * .5) : -cosine(.5 + rush((p - .5) * 2, a) * .5);
            default:
                return resonant(p, a, r);
        }
    }
    // Resonances du CZ : un cosinus rapide dans une fenetre (scie, triangle, trapeze) qui s'eteint au tour.
    double resonant(double p, double a, double r) const {
        double w = 1 - p;
        if (shape == 6)
            w = 1 - std::abs(2 * p - 1);
        else if (shape == 7)
            w = std::min(1., 2 * (1 - p));
        w = std::pow(std::max(0., w), 1 + window * 3);
        return 1 - w * (1 - cosine(p * (1 + (r - 1) * a)));
    }
};
} // namespace anks::osc
