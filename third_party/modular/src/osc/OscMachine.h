#pragma once
#include "OscEngine.h"
#include <vector>
namespace anks::osc {
// 1.16.1, type Machine a cordes : scies et carres divises en octaves (16', 8', 4', 2') comme une machine a
// cordes, melange choisi par le registre (idee de la table de registres de Plaits, Emilie Gillet, MIT),
// accord fixe ajoute a la note (paraphonie), et ensemble facon Solina : trois retards qui ondulent.
class MachineOsc {
public:
    void prepare(double sr) {
        rate = sr;
        ensemble.assign(size_t(sr * .03) + 4, 0.f);
        dc.prepare(sr);
    }
    void start(const OscStart& s) {
        random.seed(s.seed * 1103515245u + 12345);
        for (auto& v : voices) {
            if (!s.keepPhase) {
                v.phase = wrap(s.phase);
                v.low = false;
            }
            v.drift = {};
        }
        core.phase = voices[0].phase;
        std::fill(ensemble.begin(), ensemble.end(), 0.f);
        write = 0;
        swirl.reset(random.next());
        attackLevel = attackStep >= 1 ? 1 : 0;
        noiseTone.state = 0;
        tone.state = 0;
        lowCut.state = 0;
        dc = {};
        dc.prepare(rate);
    }
    void configure(const OscValues& k, double hz) {
        baseHz = hz;
        registration = k[0];
        feet = {k[1], k[2], k[3], k[4]};
        width = k[5];
        setBrightness(tone, k[6], rate);
        ensembleAmount = k[7];
        ensembleRate = k[8] / rate;
        attackStep = k[9] <= 0 ? 1 : 1 / (rate * k[9]);
        chord = std::clamp(int(k[10] + .5), 0, 6);
        chordLevel = k[11];
        saturation = k[12];
        noise = k[13];
        driftAmount = k[14];
        lowCut.set(k[15], rate);
        noiseTone.set(3000, rate);
        static constexpr int intervals[7][2] = {{0, 0}, {7, 0}, {12, 0}, {7, 12}, {3, 7}, {4, 7}, {5, 0}};
        static constexpr int counts[7] = {0, 1, 1, 2, 2, 2, 1};
        extra = counts[chord];
        for (int i = 0; i < 2; ++i)
            voices[size_t(i + 1)].ratio = std::exp2(intervals[chord][i] / 12.);
    }
    double next(const OscIn& in) {
        attackLevel = std::min(1., attackLevel + attackStep);
        const double reg = std::clamp(registration + in.shapeMod * .5, 0., 1.);
        const double pw = std::clamp(width + in.widthMod * .45, .05, .95);
        double y = 0;
        for (int v = 0; v <= extra; ++v)
            y += voiceSample(voices[size_t(v)], v, reg, pw, in) * (v ? chordLevel : 1.);
        voices[0].phase = core.phase;
        if (noise > 0)
            y += noise * noiseTone.low(random.bipolar()) * .5;
        y = saturate(dc.next(y * attackLevel * .5), saturation);
        y = lowCut.high(tone.low(y));
        return chorus(y) * .35;
    }
    double peek(double p) const { return (2 * wrap(p) - 1) * feet[1] * .1; }
    void setPhase(double p) {
        for (auto& v : voices)
            v.phase = wrap(p);
        core.phase = wrap(p);
    }
    const PhaseCore& phaseCore() const { return core; }

private:
    struct Voice {
        double phase = 0, ratio = 1;
        bool low = false; // moitie du cycle de l'octave du dessous (16')
        SoftRandom drift;
    };
    // Registres : melange scie / carre pour 8', 4', 2' (du plus doux au plus brillant).
    static constexpr double registers[6][6] = {{1, 0, 0, 0, 0, 0},     {.7, 0, .5, 0, 0, 0},
                                               {.5, .3, .4, 0, .2, 0}, {.2, .6, .3, .3, .2, 0},
                                               {0, .8, 0, .5, 0, .3},  {0, .6, .3, .4, .3, .4}};
    std::array<Voice, 3> voices{};
    std::array<double, 4> feet{0, 1, .5, 0};
    std::vector<float> ensemble;
    size_t write = 0;
    PhaseCore core;
    Random random;
    Motion swirl;
    OnePole tone, noiseTone, lowCut;
    DcBlock dc;
    double rate = 48000, baseHz = 220, registration = 0, width = .5, ensembleAmount = .6, ensembleRate = 0;
    double attackStep = 1, attackLevel = 1, chordLevel = .7, saturation = 0, noise = 0, driftAmount = .2;
    int chord = 0, extra = 0;
    static double saw(double p, double dt) { return 2 * p - 1 - polyBlep(p, dt); }
    static double square(double p, double dt, double w) {
        return (p < w ? 1. : -1.) + polyBlep(p, dt) - polyBlep(wrap(p - w), dt);
    }
    double octave(double p, double dt, double sawLevel, double squareLevel, double pw) const {
        if (dt >= .45)
            return 0;
        return sawLevel * saw(p, dt) + squareLevel * square(p, dt, pw);
    }
    double voiceSample(Voice& voice, int v, double reg, double pw, const OscIn& in) {
        double ratio = voice.ratio * in.pitchRatio;
        if (driftAmount > 0)
            ratio *= 1 + driftAmount * .002 * voice.drift.next(.3 / rate, random);
        const double dt = std::min(.45, baseHz * ratio / rate);
        const double p = wrap(voice.phase + in.pm);
        const double pos = reg * 5;
        const int row = std::min(4, int(pos));
        const double f = pos - row;
        auto mix = [&](int i) {
            return registers[row][i] + f * (registers[row + 1][i] - registers[row][i]);
        };
        const double sub = ((voice.low ? 1. : 0.) + p) * .5;
        double y = feet[0] * octave(sub, dt * .5, 1, 0, pw);
        y += feet[1] * octave(p, dt, mix(0), mix(1), pw);
        y += feet[2] * octave(wrap(p * 2), dt * 2, mix(2), mix(3), pw);
        y += feet[3] * octave(wrap(p * 4), dt * 4, mix(4), mix(5), pw);
        const double next = voice.phase + dt;
        if (next >= 1)
            voice.low = !voice.low;
        if (v == 0)
            core.advance(dt);
        else
            voice.phase = wrap(next);
        return y;
    }
    // Ensemble : trois lectures du retard qui ondulent a 120 degres d'ecart, melangees au son direct.
    double chorus(double x) {
        if (ensembleAmount <= 0)
            return x;
        ensemble[write] = float(x);
        const double lfo = swirl.sinus(ensembleRate);
        const size_t size = ensemble.size();
        double wet = 0;
        for (int i = 0; i < 3; ++i) {
            const double mod = sine(swirl.phase + i / 3. + lfo * .02);
            const double delay = rate * (.008 + .004 * mod);
            const double pos = double(write) + double(size) - delay;
            const size_t j = size_t(pos) % size;
            const double frac = pos - std::floor(pos);
            wet += ensemble[j] + frac * (ensemble[(j + 1) % size] - ensemble[j]);
        }
        write = (write + 1) % size;
        return x * (1 - ensembleAmount * .5) + wet * ensembleAmount * .4;
    }
};
} // namespace anks::osc
