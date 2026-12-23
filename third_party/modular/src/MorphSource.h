#pragma once
#include "RackGenerators.h"
namespace anks {
// Single oscillator, interpolated band-limited Fourier frames; no FFT in audio.
class MorphSource {
    const NativeWavetable* table = nullptr;
    double rate = 48000, phase = 0, position = 0, target = 0, hz = 220, increment = 0, slew = .002,
           width = .5;
    bool wrapped = false;

public:
    void prepare(double sr) {
        rate = sr;
        table = &NativeWavetable::shared();
        slew = 1 - std::exp(-1 / (rate * .015));
        reset(0, 0);
    }
    void reset(double morph, double startPhase) {
        position = target = std::clamp(morph, 0., 1.);
        phase = startPhase - std::floor(startPhase);
    }
    void configure(double frequency, double morph) {
        hz = std::clamp(frequency, 1., rate * .44);
        increment = hz / rate;
        target = std::clamp(morph, 0., 1.);
    }
    // 1.16.0 : pm = modulation de phase recue (en cycles), 0 = lecture d'avant, au point pres.
    double next(double pm = 0) {
        position += slew * (target - position);
        const double read = phase + pm;
        double y = table->read(read, position, hz, rate) * .25;
        // 1.14.0 : largeur d'impulsion. A 50 %, rien ne change : le carre de la table est exactement
        // scie(phase) - scie(phase + 0,5). Une autre largeur remplace ce carre par
        // scie(phase) - scie(phase + l).
        if (width != .5 && position > 2. / 3) {
            const double t = std::min(1., position * 3 - 2);
            const double pulse =
                table->read(read, 2. / 3, hz, rate) - table->read(read + width, 2. / 3, hz, rate);
            y += t * (pulse - table->read(read, 1., hz, rate)) * .25;
        }
        phase += increment;
        wrapped = phase >= 1;
        phase -= std::floor(phase);
        return y;
    }
    void setWidth(double w) { width = std::clamp(w, .05, .95); }
    // 1.14.0 : sync. wrapped dit que l'oscillateur vient de finir un cycle ; resetPhase le fait repartir.
    bool cycled() const { return wrapped; }
    void resetPhase() { phase = 0; }
    double frequency() const { return hz; }
    // 1.16.0 : lecture de la phase pour la sync dosable des emplacements d'oscillateur.
    double currentPhase() const { return phase; }
    double step() const { return increment; }
    void setPhase(double p) { phase = p - std::floor(p); }
    double peek(double p) const { return table->read(p, position, hz, rate) * .25; }
};
} // namespace anks
