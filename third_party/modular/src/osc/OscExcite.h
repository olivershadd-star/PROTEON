#pragma once
#include "OscEngine.h"
namespace anks::osc {
// 1.16.0, type Excitation : le marteau du Double corps. Un coup court a chaque note (clic, impulsion, coup de
// bruit, coup de FM, balayage de hauteur, claques facon clap), et une tenue de bruit en option.
// D'apres les excitations de RMC7 (Pluck : clic, bruit, doux) et de la corde de Surge XT, reecrites ici.
class ExciteOsc {
public:
    void prepare(double sr) { rate = sr; }
    void start(const OscStart& s) {
        random.seed(s.seed * 1597334677u + 29);
        velocity = s.velocity;
        age = 0;
        phase = 0;
        modPhase = 0;
        hitTone.state = 0;
        holdTone.state = 0;
        lowCut.state = highCut.state = 0;
        const double v = std::clamp(velocity, 0., 1.);
        const double brightness = std::clamp(color + velocityColor * (v - 1), 0., 1.);
        hitTone.set(200 * std::exp2(brightness * 7), rate);
        holdTone.set(200 * std::exp2(holdColor * 7), rate);
        const double length = std::max(.0005, duration * (1 + velocityDuration * (v - 1) * .8));
        decay = std::exp(std::log(.001) / (rate * length));
        level = 1;
        drop = dropSemis;
        dropFactor = std::exp(std::log(.001) / (rate * dropTime));
        burst = 0;
        nextBurst = 0;
        burstLevel = 0;
    }
    void configure(const OscValues& k, double hz) {
        baseHz = hz;
        type = std::clamp(int(k[0] + .5), 0, 5);
        duration = k[1] * .001;
        color = k[2];
        pitch = k[3];
        dropSemis = k[4];
        dropTime = std::max(.001, k[5] * .001);
        bursts = std::clamp(int(k[6] + .5), 1, 6);
        spacing = k[7] * .001;
        scatter = k[8];
        burstDecay = std::exp(std::log(.001) / (rate * std::max(.001, k[9] * .001)));
        sustain = k[10];
        holdColor = k[11];
        velocityColor = k[12];
        velocityDuration = k[13];
        lowCut.set(k[14], rate);
        if (k[15] >= 19999)
            highCut.open();
        else
            highCut.set(k[15], rate);
    }
    double next(const OscIn& in) {
        double y = hit(in);
        if (sustain > 0)
            y += sustain * holdTone.low(random.bipolar()) * .5;
        y = highCut.low(lowCut.high(y));
        ++age;
        return y * .5;
    }
    double peek(double) const { return 0; }
    void setPhase(double) {}
    const PhaseCore& phaseCore() const { return core; }

private:
    PhaseCore core;
    Random random;
    OnePole hitTone, holdTone, lowCut, highCut;
    double rate = 48000, baseHz = 220, duration = .005, color = .7, pitch = 0, dropSemis = 12;
    double dropTime = .03, spacing = .01, scatter = .3, burstDecay = .99, sustain = 0, holdColor = .5;
    double velocityColor = 0, velocityDuration = 0, velocity = 1, decay = .99, level = 1, drop = 12;
    double dropFactor = .99, phase = 0, modPhase = 0, burstLevel = 0;
    int type = 2, bursts = 1, burst = 0;
    long nextBurst = 0, age = 0;
    // Hauteur du coup : la note, decalee, qui retombe de la chute en Temps de chute.
    double hitIncrement(const OscIn& in) {
        const double hz = baseHz * in.pitchRatio * std::exp2((pitch + drop + in.shapeMod * 12) / 12);
        drop *= dropFactor;
        return std::min(.45, hz / rate);
    }
    double hit(const OscIn& in) {
        if (type == 5)
            return claps();
        if (level < 1e-5)
            return 0;
        double y = 0;
        if (type == 0)
            y = age < 2 ? 1. - 2. * double(age) : 0.;
        else if (type == 1)
            y = phase < .5 ? 1. : -1.;
        else if (type == 2)
            y = random.bipolar();
        else if (type == 3)
            y = sine(phase + level * 4 * sine(modPhase) / tau);
        else
            y = sine(phase);
        if (type != 2 && type != 0) {
            const double inc = hitIncrement(in);
            phase = wrap(phase + inc);
            modPhase = wrap(modPhase + inc * 1.41);
        }
        y = hitTone.low(y * level);
        level *= decay;
        return y;
    }
    // Claques : plusieurs coups de bruit rapproches, ecart un peu au hasard, chacun avec son declin.
    double claps() {
        if (burst < bursts && age >= nextBurst) {
            burstLevel = 1;
            ++burst;
            const double gap = spacing * (1 + scatter * random.bipolar() * .5);
            nextBurst = age + long(std::max(.001, gap) * rate);
        }
        const double y = hitTone.low(random.bipolar() * burstLevel);
        burstLevel *= burst == bursts ? decay : burstDecay;
        return y;
    }
};
} // namespace anks::osc
