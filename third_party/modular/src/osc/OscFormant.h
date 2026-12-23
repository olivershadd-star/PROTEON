#pragma once
#include "OscEngine.h"
namespace anks::osc {
// 1.16.0, type Formant : sons de voix et nasillards. Trois modeles : un formant relance a chaque cycle de la
// note, VOSIM (deux formants, d'apres l'oscillateur VOSIM de Plaits, Emilie Gillet, MIT) et trois formants de
// voyelles (a, e, i, o, u). Le formant repart de zero a chaque cycle sous une fenetre qui s'eteint :
// pas de saut.
class FormantOsc {
public:
    void prepare(double sr) {
        rate = sr;
        dc.prepare(sr);
    }
    void start(const OscStart& s) {
        random.seed(s.seed * 3266489917u + 3);
        for (int v = 0; v < 4; ++v)
            if (!s.keepPhase) {
                voices[size_t(v)].carrier = wrap(s.phase + .37 * v);
                voices[size_t(v)].formant.fill(0);
            }
        core.phase = voices[0].carrier;
        motion.reset(0);
        tone.state = 0;
        dc = {};
        dc.prepare(rate);
    }
    void configure(const OscValues& k, double hz) {
        baseHz = hz;
        model = std::clamp(int(k[0] + .5), 0, 2);
        f1 = k[1];
        f2 = k[2];
        vowel = k[3];
        widthAmount = k[4];
        follow = k[5];
        windowShape = k[6];
        setBrightness(tone, k[7], rate);
        motionRate = k[8] / rate;
        motionAmount = k[9];
        envVowel = k[10];
        envF1 = k[11];
        breath = k[12];
        count = std::clamp(int(k[13] + .5), 1, 4);
        for (int v = 0; v < 4; ++v)
            voices[size_t(v)].ratio = std::exp2(unisonOffset(count, v) * k[14] / 1200);
        saturation = k[15];
        gain = 1 / std::sqrt(double(count));
        windowPower = .5 + windowShape * 4;
    }
    double next(const OscIn& in) {
        const double hz = baseHz * in.pitchRatio;
        const double track = std::pow(std::max(1., hz) / 261.63, follow);
        double v = vowel + envVowel * 4 * in.env + in.widthMod * 2;
        if (motionAmount > 0)
            v += motionAmount * 2 * motion.triangle(motionRate);
        v = std::clamp(v, 0., 4.);
        const double scale = track * std::exp2(envF1 * 2 * in.env + in.shapeMod);
        double y = 0;
        for (int n = 0; n < count; ++n) {
            auto& voice = voices[size_t(n)];
            const double dt = std::min(.45, hz * voice.ratio / rate);
            y += render(voice, scale, v, in.pm);
            if (n == 0) {
                core.advance(dt);
                voice.carrier = core.phase;
            } else
                voice.carrier = wrap(voice.carrier + dt);
            if (n == 0 ? core.wrapped : voice.carrier < dt)
                voice.formant.fill(0);
        }
        y *= gain;
        if (breath > 0)
            y += breath * random.bipolar() * (1 - voices[0].carrier) * .5;
        y = saturate(y, saturation);
        return tone.low(dc.next(y)) * .25;
    }
    double peek(double) const { return 0; }
    void setPhase(double p) {
        for (auto& v : voices) {
            v.carrier = wrap(p);
            v.formant.fill(0);
        }
        core.phase = wrap(p);
    }
    const PhaseCore& phaseCore() const { return core; }

private:
    struct Voice {
        double carrier = 0, ratio = 1;
        std::array<double, 3> formant{};
    };
    std::array<Voice, 4> voices{};
    PhaseCore core;
    Random random;
    Motion motion;
    OnePole tone;
    DcBlock dc;
    double rate = 48000, baseHz = 220, f1 = 700, f2 = 1200, vowel = 0, widthAmount = .5, follow = .3;
    double windowShape = .5, windowPower = 2.5, motionRate = 0, motionAmount = 0, envVowel = 0, envF1 = 0;
    double breath = 0, saturation = 0, gain = 1;
    int model = 2, count = 1;
    // Formants des voyelles a, e, i, o, u (Hz) et leur niveau.
    static constexpr double vowels[5][3] = {
        {800, 1150, 2900}, {400, 1600, 2700}, {270, 2290, 3010}, {450, 800, 2830}, {325, 700, 2530}};
    double render(Voice& voice, double scale, double v, double pm) {
        const double c = wrap(voice.carrier + pm);
        if (model == 1)
            return vosim(voice, scale, c);
        const double window = std::pow(1 - c, windowPower);
        if (model == 0) {
            const double inc = std::min(.45, f1 * scale / rate);
            const double y = sine(voice.formant[0]) * window;
            voice.formant[0] = wrap(voice.formant[0] + inc);
            return y;
        }
        const int i = std::min(3, int(v));
        const double t = v - i;
        static constexpr double levels[3] = {1, .5, .25};
        const double damping = std::exp(-c * widthAmount * 8);
        double y = 0;
        for (int k = 0; k < 3; ++k) {
            double f = vowels[i][k] + t * (vowels[i + 1][k] - vowels[i][k]);
            f *= k == 0 ? f1 / 700 : k == 1 ? f2 / 1200 : 1;
            const double inc = std::min(.45, f * scale / rate);
            y += levels[k] * sine(voice.formant[size_t(k)]);
            voice.formant[size_t(k)] = wrap(voice.formant[size_t(k)] + inc);
        }
        return y * window * damping;
    }
    // VOSIM : deux formants sous une demi-sinusoide, d'apres Plaits.
    double vosim(Voice& voice, double scale, double c) {
        const double carrier = sine(c * .5 + .25) + 1;
        const double reset = .75 - .25 * widthAmount;
        const double amplitude = sine(reset);
        const double a = sine(voice.formant[0] + reset) - amplitude;
        const double b = sine(voice.formant[1] + reset) - amplitude;
        voice.formant[0] = wrap(voice.formant[0] + std::min(.45, f1 * scale / rate));
        voice.formant[1] = wrap(voice.formant[1] + std::min(.45, f2 * scale / rate));
        return carrier * (a + b) * .5;
    }
};
} // namespace anks::osc
