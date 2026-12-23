#pragma once
#include "OscEngine.h"
namespace anks::osc {
// 1.16.1, type Additif : jusqu'a 32 harmoniques sinus. Pente, paires / impaires, bosse qui balaie, etirement
// (cloche), trous, scintillement. Les niveaux sont recalcules tous les 32 echantillons et glissent entre
// deux calculs ; une harmonique trop aigue pour etre jouee proprement se tait.
class AdditiveOsc {
public:
    static constexpr int partials = 32;
    void prepare(double sr) {
        rate = sr;
        dc.prepare(sr);
    }
    void start(const OscStart& s) {
        random.seed(s.seed * 374761393u + 11);
        for (int n = 0; n < partials; ++n) {
            auto& h = harmonics[size_t(n)];
            h.offset = dispersed ? random.next() : 0;
            if (!s.keepPhase)
                h.phase = wrap(s.phase * (n + 1) + h.offset);
            h.shimmer = {};
            h.level = h.target;
        }
        if (!s.keepPhase)
            core.phase = wrap(s.phase);
        subPhase = core.phase * .5;
        sweep.reset(random.next());
        countdown = 0;
        dc = {};
        dc.prepare(rate);
        tone.state = 0;
    }
    void configure(const OscValues& k, double hz) {
        baseHz = hz;
        count = std::clamp(int(k[0] + .5), 1, partials);
        slope = k[1];
        evenOdd = k[2];
        bumpCenter = k[3];
        bumpWidth = k[4];
        stretch = k[5];
        holes = std::clamp(int(k[6] + .5), 1, 8);
        fundamental = k[7];
        sweepRate = k[8] / rate;
        sweepAmount = k[9];
        envSlope = k[10];
        envBump = k[11];
        dispersed = k[12] > .5;
        shimmer = k[13];
        setBrightness(tone, k[14], rate);
        sub = k[15];
        for (int n = 0; n < partials; ++n)
            harmonics[size_t(n)].ratio = std::pow(double(n + 1), 1 + stretch * .15);
    }
    double next(const OscIn& in) {
        if (countdown-- <= 0)
            levels(in);
        const double dt = std::min(.45, baseHz * in.pitchRatio / rate);
        double y = 0;
        for (int n = 0; n < count; ++n) {
            auto& h = harmonics[size_t(n)];
            h.level += h.step;
            y += h.level * sine(h.phase + in.pm * h.ratio);
            h.phase = wrap(h.phase + std::min(.5, dt * h.ratio));
        }
        if (sub > 0) {
            y += sub * .5 * sine(subPhase + in.pm * .5);
            subPhase = wrap(subPhase + dt * .5);
        }
        core.advance(dt);
        norm += .01 * (normTarget - norm);
        return tone.low(dc.next(y * norm)) * .3;
    }
    double peek(double p) const {
        double y = 0;
        for (int n = 0; n < count; ++n)
            y += harmonics[size_t(n)].level * sine(p * (n + 1) + harmonics[size_t(n)].offset);
        return y * norm * .3;
    }
    void setPhase(double p) {
        core.phase = wrap(p);
        for (int n = 0; n < partials; ++n)
            harmonics[size_t(n)].phase = wrap(p * (n + 1) + harmonics[size_t(n)].offset);
        subPhase = wrap(p * .5);
    }
    const PhaseCore& phaseCore() const { return core; }

private:
    struct Harmonic {
        double phase = 0, ratio = 1, offset = 0, level = 0, target = 0, step = 0;
        SoftRandom shimmer;
    };
    std::array<Harmonic, partials> harmonics{};
    PhaseCore core;
    Random random;
    Motion sweep;
    OnePole tone;
    DcBlock dc;
    double rate = 48000, baseHz = 220, slope = .5, evenOdd = 0, bumpCenter = 8, bumpWidth = 0, stretch = 0;
    double fundamental = 1, sweepRate = 0, sweepAmount = 0, envSlope = 0, envBump = 0, shimmer = 0, sub = 0;
    double subPhase = 0, norm = .3, normTarget = .3;
    int count = 16, holes = 1, countdown = 0;
    bool dispersed = false;
    static constexpr int block = 32;
    // Niveau voulu d'une harmonique (n = 1 pour le fondamental).
    double shapeLevel(int n, double s, double center) const {
        double a = std::pow(double(n), -s * 3);
        if (n > 1 && evenOdd < 0 && n % 2 == 0)
            a *= 1 + evenOdd;
        if (n > 1 && evenOdd > 0 && n % 2 == 1)
            a *= 1 - evenOdd;
        if (bumpWidth > 0) {
            const double d = (n - center) / (1 + (1 - bumpWidth) * 6);
            a *= 1 + bumpWidth * 4 * std::exp(-d * d);
        }
        if (holes > 1 && n > 1 && n % holes == 0)
            a = 0;
        return n == 1 ? a * fundamental : a;
    }
    void levels(const OscIn& in) {
        countdown = block - 1;
        const double s = std::clamp(slope + envSlope * in.env + in.shapeMod * .5, 0., 1.);
        double center = bumpCenter + envBump * 16 * in.env + in.widthMod * 8;
        if (sweepAmount > 0)
            center += sweepAmount * 12 * sweep.triangle(sweepRate * block);
        const double nyquist = .48 / std::max(1e-9, baseHz * in.pitchRatio / rate);
        double total = 0;
        for (int n = 0; n < count; ++n) {
            auto& h = harmonics[size_t(n)];
            double a = h.ratio < nyquist ? shapeLevel(n + 1, s, center) : 0;
            if (shimmer > 0)
                a *= std::max(0., 1 + shimmer * h.shimmer.next(3. * block / rate, random));
            h.target = a;
            h.step = (a - h.level) / block;
            total += a;
        }
        normTarget = 1 / std::max(1., total * .7);
    }
};
} // namespace anks::osc
