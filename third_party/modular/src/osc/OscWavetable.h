#pragma once
#include "OscEngine.h"
#include "OscTables.h"
namespace anks::osc {
// 1.16.0, type Table d'onde : lecture des 13 tables integrees ou de Ma table, position qui bouge
// (mouvement lent, enveloppe, Poly Mod), inclinaisons, formant, saturation, repli, unisson.
class WavetableOsc {
public:
    void prepare(double sr) {
        rate = sr;
        bank = &builtInTables();
        dc.prepare(sr);
    }
    void setUserTable(const WaveBank* table) { user = table; }
    void start(const OscStart& s) {
        random.seed(s.seed * 2246822519u + 5);
        for (int v = 0; v < 4; ++v)
            if (!s.keepPhase)
                phases[size_t(v)] = wrap(s.phase + (v == 0 ? 0 : spreadPhase * double(v) / 4));
        core.phase = phases[0];
        motion.reset(0);
        scan = 0;
        tone.state = 0;
        dc = {};
        dc.prepare(rate);
    }
    void configure(const OscValues& k, double hz) {
        baseHz = hz;
        table = std::clamp(int(k[0] + .5), 0, 13);
        position = k[1];
        motionRate = k[2] / rate;
        motionAmount = k[3];
        motionShape = int(k[4] + .5);
        envPosition = k[5];
        stepped = k[6] > .5;
        skewH = k[7];
        skewV = k[8];
        formant = k[9];
        saturation = k[10];
        folding = k[11];
        setBrightness(tone, k[12], rate);
        count = std::clamp(int(k[13] + .5), 1, 4);
        spreadPhase = k[15];
        for (int v = 0; v < 4; ++v)
            ratios[size_t(v)] = std::exp2(unisonOffset(count, v) * k[14] / 1200);
        gain = 1 / std::sqrt(double(count));
    }
    double next(const OscIn& in) {
        const WaveBank* source = activeBank();
        const int index = table == 13 ? 0 : table;
        double pos = position + envPosition * in.env + in.shapeMod * .5 + movement();
        pos = std::clamp(pos, 0., 1.);
        const double h = std::clamp(skewH + in.widthMod, -1., 1.);
        const int mip =
            WaveBank::mipFor(baseHz * in.pitchRatio * (1 + 7 * formant) * (1 + std::abs(h)), rate);
        double y = 0;
        for (int v = 0; v < count; ++v) {
            const double dt = std::min(.45, baseHz * ratios[size_t(v)] * in.pitchRatio / rate);
            y += value(*source, index, pos, wrap(phases[size_t(v)] + in.pm), h, mip);
            if (v == 0) {
                core.advance(dt);
                phases[0] = core.phase;
            } else
                phases[size_t(v)] = wrap(phases[size_t(v)] + dt);
        }
        y *= gain;
        if (skewV != 0)
            y = y >= 0 ? y * (1 + skewV) : y * (1 - skewV);
        y = saturate(fold(y, folding), saturation);
        return tone.low(dc.next(y)) * .25;
    }
    double peek(double p) const {
        const WaveBank* source = activeBank();
        const double pos = std::clamp(position, 0., 1.);
        return value(*source, table == 13 ? 0 : table, pos, wrap(p), skewH, 0) * .25 * gain * double(count);
    }
    void setPhase(double p) {
        phases.fill(wrap(p));
        core.phase = wrap(p);
    }
    const PhaseCore& phaseCore() const { return core; }

private:
    const WaveBank* bank = nullptr;
    const WaveBank* user = nullptr;
    PhaseCore core;
    std::array<double, 4> phases{}, ratios{{1, 1, 1, 1}};
    Random random;
    Motion motion;
    SoftRandom soft;
    OnePole tone;
    DcBlock dc;
    double rate = 48000, baseHz = 220, position = 0, motionRate = 0, motionAmount = 0, envPosition = 0;
    double skewH = 0, skewV = 0, formant = 0, saturation = 0, folding = 0, spreadPhase = 1, gain = 1;
    double scan = 0;
    int table = 1, motionShape = 0, count = 1;
    bool stepped = false;
    const WaveBank* activeBank() const {
        if (table == 13 && user && user->tables > 0)
            return user;
        return bank;
    }
    double movement() {
        if (motionAmount <= 0)
            return 0;
        if (motionShape == 2) {
            scan = std::min(1., scan + motionRate);
            return motionAmount * scan;
        }
        if (motionShape == 1)
            return motionAmount * .5 * soft.next(motionRate, random);
        return motionAmount * .5 * motion.triangle(motionRate);
    }
    // Phase penchee (inclinaison horizontale), formant (cycle comprime dans une fenetre), lecture.
    double value(const WaveBank& b, int index, double pos, double p, double h, int mip) const {
        double q = p;
        if (h != 0)
            q = std::pow(p, std::exp2(h * 2));
        double y = b.read(index, pos, q, mip, stepped);
        if (formant > 0) {
            const double squeezed = b.read(index, pos, wrap(q * (1 + 7 * formant)), mip, stepped);
            const double window = std::sin(3.141592653589793 * p) * 1.5;
            y += std::min(1., formant * 3) * (squeezed * window - y);
        }
        return y;
    }
};
} // namespace anks::osc
