#pragma once
#include "OscEngine.h"
namespace anks::osc {
// 1.16.0, type Analogique : triangle > scie > carre en continu, la largeur agit sur toute la course
// (triangle penche, scie pliee, impulsion). Idee de l'oscillateur a forme variable de Plaits (Emilie
// Gillet, MIT) ; sauts corriges par polyBLEP. Unisson de 1 a 4 voix, PWM, repli, saturation, instabilite.
class AnalogOsc {
public:
    void prepare(double sr) {
        rate = sr;
        dc.prepare(sr);
    }
    void start(const OscStart& s) {
        random.seed(s.seed * 2654435761u + 17);
        for (int v = 0; v < 4; ++v) {
            const double spread = v == 0 ? 0 : spreadPhase * double(v) / 4;
            if (!s.keepPhase)
                voices[size_t(v)].phase = wrap(s.phase + spread);
            voices[size_t(v)].wander = {};
        }
        instabilityCents = random.bipolar() * 8;
        instabilityWidth = random.bipolar() * .05;
        pwm.reset(random.next());
        shapeDrift = {};
        dc = {};
        dc.prepare(rate);
        tone.state = 0;
    }
    void configure(const OscValues& k, double hz) {
        baseHz = hz;
        shape = k[0];
        width = k[1];
        pwmRate = k[2] / rate;
        pwmAmount = k[3];
        pwmShape = k[4];
        folding = k[5];
        asymmetry = k[6];
        saturation = k[8];
        count = std::clamp(int(k[9] + .5), 1, 4);
        spreadCents = k[10];
        spreadPhase = k[11];
        envShape = k[12];
        envWidth = k[13];
        instability = k[14];
        driftAmount = k[15];
        setBrightness(tone, k[7], rate);
        for (int v = 0; v < 4; ++v) {
            const double cents = unisonOffset(count, v) * spreadCents;
            voices[size_t(v)].ratio = std::exp2(cents / 1200);
        }
        gain = .25 / std::sqrt(double(count));
    }
    double next(const OscIn& in) {
        const double lfo = modulation();
        double w = width + pwmAmount * .45 * lfo + envWidth * .45 * in.env + in.widthMod * .45;
        w += instability * instabilityWidth;
        double s = shape + envShape * in.env + in.shapeMod * .5;
        if (driftAmount > 0)
            s += driftAmount * .25 * shapeDrift.next(.2 / rate, random);
        s = std::clamp(s, 0., 1.);
        double wander = 0;
        if (instability > 0)
            wander = instability * (instabilityCents + 3 * voices[0].wander.next(.7 / rate, random));
        const double ratio = in.pitchRatio * (1 + wander * .000577789);
        double y = 0;
        for (int v = 0; v < count; ++v) {
            auto& voice = voices[size_t(v)];
            const double dt = std::min(.45, baseHz * voice.ratio * ratio / rate);
            const double pw = std::clamp(w, std::max(.05, 2 * dt), std::min(.95, 1 - 2 * dt));
            y += shaped(wrap(voice.phase + in.pm), dt, s, pw);
            if (v == 0)
                core.advance(dt);
            else
                voice.phase = wrap(voice.phase + dt);
        }
        voices[0].phase = core.phase;
        y = fold(y * gain * 4 + asymmetry * .5, folding);
        y = dc.next(y);
        y = saturate(y, saturation);
        return tone.low(y) * .25;
    }
    // Valeur sans correction a une phase donnee (pour corriger le saut de la sync).
    double peek(double p) const {
        const double s = std::clamp(shape, 0., 1.);
        return naive(wrap(p), s, std::clamp(width, .05, .95)) * gain * double(count);
    }
    void setPhase(double p) {
        for (auto& v : voices)
            v.phase = wrap(p);
        core.phase = wrap(p);
    }
    const PhaseCore& phaseCore() const { return core; }

private:
    struct Voice {
        double phase = 0, ratio = 1;
        SoftRandom wander;
    };
    std::array<Voice, 4> voices{};
    PhaseCore core;
    Random random;
    Motion pwm;
    SoftRandom pwmSoft, shapeDrift;
    OnePole tone;
    DcBlock dc;
    double rate = 48000, baseHz = 220, shape = .5, width = .5, pwmRate = 0, pwmAmount = 0, pwmShape = 0;
    double folding = 0, asymmetry = 0, saturation = 0, spreadCents = 0, spreadPhase = 1, envShape = 0;
    double envWidth = 0, instability = 0, driftAmount = 0, gain = .25, instabilityCents = 0;
    double instabilityWidth = 0;
    int count = 1;
    double modulation() {
        if (pwmAmount <= 0)
            return 0;
        const double smooth = pwm.sinus(pwmRate);
        if (pwmShape <= 0)
            return smooth;
        return smooth + pwmShape * (pwmSoft.next(pwmRate, random) - smooth);
    }
    // Forme sans correction : triangle penche, scie pliee a la largeur, impulsion.
    static double naive(double p, double s, double w) {
        const double tri = 2 * (p < w ? p / w : 1 - (p - w) / (1 - w)) - 1;
        const double bent = p < w ? p * .5 / w : .5 + (p - w) * .5 / (1 - w);
        const double saw = 2 * bent - 1;
        const double pulse = p < w ? 1. : -1.;
        if (s < .5)
            return tri + 2 * s * (saw - tri);
        return saw + 2 * (s - .5) * (pulse - saw);
    }
    // Meme forme avec les sauts corriges (scie au tour, impulsion au tour et a la largeur).
    static double shaped(double p, double dt, double s, double w) {
        const double sawWeight = s < .5 ? 2 * s : 2 - 2 * s;
        const double pulseWeight = s < .5 ? 0 : 2 * (s - .5);
        double y = naive(p, s, w);
        y -= sawWeight * polyBlep(p, dt);
        y += pulseWeight * (polyBlep(p, dt) - polyBlep(wrap(p - w), dt));
        return y;
    }
};
} // namespace anks::osc
