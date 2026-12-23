#pragma once
#include "OscEngine.h"
#include <vector>
namespace anks::osc {
// 1.16.1, type Corde : corde pincee ou frottee (Karplus-Strong), d'apres le Pluck de RMC7 et la corde de
// Surge XT, reecrits ici. Une ligne a retard par corde (reservee a la preparation, jamais pendant le son),
// un filtre d'aigus et un passe-tout (raideur) dans la boucle, 8 excitations, une deuxieme corde couplee.
class StringOsc {
public:
    void prepare(double sr) {
        rate = sr;
        const size_t size = size_t(sr / 20) + 8;
        for (auto& s : strings)
            s.line.assign(size, 0.f);
        history.assign(size, 0.f);
        lowCut.state = 0;
    }
    void start(const OscStart& s) {
        random.seed(s.seed * 2654435769u + 101);
        const double v = std::clamp(s.velocity, 0., 1.);
        exciteTone.set(150 * std::exp2(std::clamp(brightness + velocityBright * (v - 1), 0., 1.) * 7), rate);
        for (auto& string : strings) {
            std::fill(string.line.begin(), string.line.end(), 0.f);
            string.write = 0;
            string.damp = 0;
            string.allpassIn = string.allpassOut = 0;
            string.last = 0;
        }
        std::fill(history.begin(), history.end(), 0.f);
        historyWrite = 0;
        age = 0;
        burstPhase = 0;
        exciteTone.state = 0;
        bowTone.state = 0;
        lowCut.state = 0;
        wobble = {};
        level = s.velocity;
    }
    void configure(const OscValues& k, double hz) {
        baseHz = std::max(20.5, hz);
        excite = std::clamp(int(k[0] + .5), 0, 7);
        exciteSamples = std::max(1., k[1] * .001 * rate);
        brightness = k[2];
        decaySeconds = k[3];
        stiffness = k[4];
        position = k[5];
        damping = k[6];
        bow = k[7];
        second = k[8];
        detune = k[9];
        secondDecay = k[10];
        coupling = k[11];
        velocityBright = k[12];
        saturation = k[13];
        instability = k[14];
        lowCut.set(k[15], rate);
        bowTone.set(2000, rate);
        gainOne = std::pow(.001, 1 / (baseHz * std::max(.01, decaySeconds)));
        gainTwo = std::pow(.001, 1 / (baseHz * std::max(.01, decaySeconds * secondDecay)));
    }
    double next(const OscIn& in) {
        double cents = 0;
        if (instability > 0)
            cents += instability * 15 * wobble.next(3 / rate, random);
        const double hz = baseHz * in.pitchRatio * std::exp2(cents / 1200);
        const double input = excitation(hz) + bowNoise();
        const double where = std::clamp(position + in.widthMod * .5, 0., 1.);
        const double pluck = input - where * delayedInput(hz, where);
        writeHistory(input);
        auto& one = strings[0];
        auto& two = strings[1];
        const double a = tick(one, hz, gainOne, pluck + coupling * .2 * two.last, in.shapeMod);
        double y = a;
        if (second > 0 || coupling > 0) {
            const double hz2 = hz * std::exp2(detune / 1200);
            const double b = tick(two, hz2, gainTwo, pluck + coupling * .2 * a, in.shapeMod);
            y += second * b;
        }
        core.advance(std::min(.45, hz / rate));
        ++age;
        y = lowCut.high(y);
        return std::tanh(y * 1.8) * .4;
    }
    double peek(double) const { return 0; }
    void setPhase(double) {}
    const PhaseCore& phaseCore() const { return core; }

private:
    struct Line {
        std::vector<float> line;
        size_t write = 0;
        double damp = 0, allpassIn = 0, allpassOut = 0, last = 0;
    };
    std::array<Line, 2> strings{};
    std::vector<float> history;
    size_t historyWrite = 0;
    PhaseCore core;
    Random random;
    SoftRandom wobble;
    OnePole exciteTone, bowTone, lowCut;
    double rate = 48000, baseHz = 220, exciteSamples = 240, brightness = .7, decaySeconds = 2;
    double stiffness = 0, position = .2, damping = .3, bow = 0, second = 0, detune = 7, secondDecay = 1;
    double coupling = 0, velocityBright = .3, saturation = 0, instability = 0, burstPhase = 0, level = 1;
    double gainOne = .99, gainTwo = .99;
    int excite = 0;
    long age = 0;
    static double readLine(const std::vector<float>& line, size_t write, double delay) {
        const size_t size = line.size();
        const double pos = double(write) + double(size) - std::clamp(delay, 1., double(size - 2));
        const size_t i = size_t(pos) % size;
        const double f = pos - std::floor(pos);
        return line[i] + f * (line[(i + 1) % size] - line[i]);
    }
    // Un tour de boucle : lecture, aigus amortis, raideur, saturation, perte selon le declin.
    double tick(Line& s, double hz, double gain, double input, double brightMod) {
        const double lowA = std::clamp(1 - damping * .9 + brightMod * .3, .05, 1.);
        const double c = -std::clamp(stiffness, 0., 1.) * .7;
        const double period = rate / hz;
        const double delay = period - (1 - lowA) / lowA - (1 - c) / (1 + c);
        const double read = readLine(s.line, s.write, delay);
        s.damp += lowA * (read - s.damp);
        const double ap = c * s.damp + s.allpassIn - c * s.allpassOut;
        s.allpassIn = s.damp;
        s.allpassOut = ap;
        double fb = ap * gain;
        if (saturation > 0)
            fb = saturate(fb, saturation * .5);
        const double y = fb + input;
        s.line[s.write] = float(y);
        s.write = (s.write + 1) % s.line.size();
        s.last = y;
        return y;
    }
    void writeHistory(double x) {
        history[historyWrite] = float(x);
        historyWrite = (historyWrite + 1) % history.size();
    }
    double delayedInput(double hz, double where) const {
        return readLine(history, historyWrite, rate / hz * where + 1);
    }
    // Le coup qui lance la corde, pendant la duree de l'excitation.
    double excitation(double hz) {
        if (age >= long(exciteSamples))
            return 0;
        const double t = double(age) / exciteSamples;
        const double period = rate / hz;
        const double tonal = std::min(1., period / exciteSamples);
        burstPhase = wrap(burstPhase + std::min(.45, hz * (excite == 7 ? 1 + 3 * (1 - t) : 1) / rate));
        double y = 0;
        if (excite == 0)
            y = random.bipolar() * std::sqrt(tonal);
        else if (excite == 1)
            y = age < 2 ? 1. - 2. * double(age) : 0.;
        else if (excite == 2)
            y = random.bipolar() * std::sin(3.141592653589793 * t) * std::sqrt(tonal);
        else if (excite == 3)
            y = random.bipolar() * t * std::sqrt(tonal);
        else
            y = tonalBurst() * tonal;
        return exciteTone.low(y) * level;
    }
    double tonalBurst() const {
        if (excite == 5)
            return 2 * burstPhase - 1;
        if (excite == 6)
            return burstPhase < .5 ? 1. : -1.;
        return sine(burstPhase);
    }
    double bowNoise() {
        if (bow <= 0)
            return 0;
        return bowTone.low(random.bipolar()) * bow * std::sqrt(1 - gainOne * gainOne) * 2;
    }
};
} // namespace anks::osc
