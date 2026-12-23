#pragma once
#include "OscEngine.h"
namespace anks::osc {
// 1.16.1, type Super : jusqu'a 7 voix desaccordees (supersaw facon JP-8000, idee de Surge XT reecrite ici).
// Courbe de l'ecart (voix serrees au centre ou reparties), niveaux centre / cotes, derive par voix, octave
// une voix sur deux, et un mode essaim : les voix apparaissent et disparaissent au hasard (grains).
class SuperOsc {
public:
    void prepare(double sr) {
        rate = sr;
        dc.prepare(sr);
    }
    void start(const OscStart& s) {
        random.seed(s.seed * 2246822519u + 41);
        for (size_t v = 0; v < voices.size(); ++v) {
            auto& voice = voices[v];
            const double scatter = randomPhases * random.next();
            if (!s.keepPhase)
                voice.phase = wrap(s.phase + scatter);
            voice.drift = {};
            voice.grain = 0;
            voice.grainLevel = density > 0 ? random.next() : 1;
            voice.grainStep = 0;
        }
        core.phase = voices[0].phase;
        spreadMotion.reset(random.next());
        dc = {};
        dc.prepare(rate);
        tone.state = 0;
    }
    void configure(const OscValues& k, double hz) {
        baseHz = hz;
        shape = std::clamp(int(k[0] + .5), 0, 2);
        count = std::clamp(int(k[1] + .5), 1, 7);
        spreadCents = k[2];
        curve = k[3];
        centerLevel = k[4];
        sideLevel = k[5];
        driftAmount = k[6];
        randomPhases = k[7];
        width = k[8];
        motionRate = k[9] / rate;
        motionAmount = k[10];
        octaveMode = std::clamp(int(k[11] + .5), 0, 2);
        setBrightness(tone, k[12], rate);
        saturation = k[13];
        density = k[14];
        grainSamples = std::max(1., k[15] * .001 * rate);
        placeVoices();
    }
    double next(const OscIn& in) {
        double spread = 1;
        if (motionAmount > 0)
            spread += motionAmount * spreadMotion.sinus(motionRate);
        spread = std::max(0., spread + in.shapeMod);
        const double pw = std::clamp(width + in.widthMod * .45, .05, .95);
        double y = 0;
        for (int v = 0; v < count; ++v)
            y += voiceSample(voices[size_t(v)], v, spread, pw, in);
        voices[0].phase = core.phase;
        y = saturate(dc.next(y * gain), saturation);
        return tone.low(y) * .3;
    }
    double peek(double p) const {
        const double q = wrap(p);
        double y = 2 * q - 1;
        if (shape == 2)
            y = sine(q);
        else if (shape == 1)
            y = q < width ? 1. : -1.;
        return y * voices[0].level * gain * .3;
    }
    void setPhase(double p) {
        for (auto& v : voices)
            v.phase = wrap(p);
        core.phase = wrap(p);
    }
    const PhaseCore& phaseCore() const { return core; }

private:
    struct Voice {
        double phase = 0, offset = 0, level = 1, octave = 1, grain = 0, grainLevel = 1;
        long grainStep = 0;
        SoftRandom drift;
    };
    std::array<Voice, 7> voices{};
    PhaseCore core;
    Random random;
    Motion spreadMotion;
    OnePole tone;
    DcBlock dc;
    double rate = 48000, baseHz = 220, spreadCents = 25, curve = .5, centerLevel = .7, sideLevel = .8;
    double driftAmount = .2, randomPhases = 1, width = .5, motionRate = 0, motionAmount = 0, saturation = 0;
    double density = 0, grainSamples = 4000, gain = .3;
    int shape = 0, count = 7, octaveMode = 0;
    // Place des voix : la voix 0 au centre, les autres de part et d'autre, courbe vers les bords.
    void placeVoices() {
        double total = 0;
        for (int v = 0; v < 7; ++v) {
            auto& voice = voices[size_t(v)];
            const int side = (v + 1) / 2;
            const double sign = v % 2 ? -1. : 1.;
            const double reach = count > 1 ? double(side) / double(std::max(1, count / 2)) : 0;
            const double shaped = std::pow(std::min(1., reach), .4 + curve * 1.6);
            voice.offset = v == 0 ? 0 : sign * shaped * .5;
            voice.level = v == 0 ? centerLevel : sideLevel;
            voice.octave = 1;
            if (octaveMode > 0 && v % 2 == 1)
                voice.octave = octaveMode == 1 ? 2 : .5;
            if (v < count)
                total += voice.level * voice.level;
        }
        gain = 1 / std::sqrt(std::max(.05, total));
    }
    double wave(double p, double dt, double w) const {
        if (shape == 2)
            return sine(p);
        if (shape == 1)
            return (p < w ? 1. : -1.) + polyBlep(p, dt) - polyBlep(wrap(p - w), dt);
        return 2 * p - 1 - polyBlep(p, dt);
    }
    // Essaim : chaque voix vit un grain (montee puis descente en fenetre), puis attend au hasard.
    double grainGain(Voice& voice) {
        if (density <= 0)
            return 1;
        ++voice.grainStep;
        const double t = double(voice.grainStep) / grainSamples;
        if (t >= 1) {
            voice.grainStep = 0;
            voice.grainLevel = random.next() < density ? 1 : 0;
        }
        const double window = std::sin(3.141592653589793 * std::min(1., t));
        return 1 - density + density * voice.grainLevel * window;
    }
    double voiceSample(Voice& voice, int v, double spread, double pw, const OscIn& in) {
        double cents = voice.offset * spreadCents * 2 * spread;
        if (driftAmount > 0)
            cents += driftAmount * 6 * voice.drift.next(.4 / rate, random);
        const double hz = baseHz * in.pitchRatio * voice.octave * std::exp2(cents / 1200);
        const double dt = std::min(.45, hz / rate);
        const double y = wave(wrap(voice.phase + in.pm), dt, pw) * voice.level * grainGain(voice);
        if (v == 0)
            core.advance(dt);
        else
            voice.phase = wrap(voice.phase + dt);
        return y;
    }
};
} // namespace anks::osc
