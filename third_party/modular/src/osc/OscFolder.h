#pragma once
#include "OscEngine.h"
namespace anks::osc {
// 1.16.1, type Replieur : une onde simple (triangle a pente, sinus, scie) pliee sur elle-meme facon Buchla
// 259 / Metalizer, puis un faconneur (8 courbes). La limite automatique retient le repli dans les aigus
// pour garder le son propre ; le suréchantillonnage x2 calcule deux points par echantillon.
class FolderOsc {
public:
    void prepare(double sr) {
        rate = sr;
        dc.prepare(sr);
        lowKeep.set(150, sr);
        down.set(sr * .25, .707, sr * 2);
    }
    void start(const OscStart& s) {
        if (!s.keepPhase)
            core.phase = wrap(s.phase);
        random.seed(s.seed * 3266489917u + 3);
        motion.reset(random.next());
        dc = {};
        dc.prepare(rate);
        down.reset();
        tone.state = 0;
        lowKeep.state = 0;
    }
    void configure(const OscValues& k, double hz) {
        baseHz = hz;
        source = std::clamp(int(k[0] + .5), 0, 2);
        slope = std::clamp(double(k[1]), .02, .98);
        folding = k[2];
        symmetry = k[3];
        curve = std::clamp(int(k[4] + .5), 0, 7);
        curveAmount = k[5];
        inputGain = k[6];
        outputGain = dbToGain(k[7]);
        envFold = k[8];
        motionRate = k[9] / rate;
        motionAmount = k[10];
        limit = k[11];
        lowProtect = k[12];
        setBrightness(tone, k[13], rate);
        offset = k[14];
        oversample = k[15] > .5;
    }
    double next(const OscIn& in) {
        const double hz = baseHz * in.pitchRatio;
        const double dt = std::min(.45, hz / rate);
        double amount = folding + envFold * in.env + in.shapeMod * .5;
        if (motionAmount > 0)
            amount += motionAmount * .5 * motion.sinus(motionRate);
        amount = std::clamp(amount, 0., 1.) * autoLimit(hz);
        const double sym = std::clamp(symmetry + in.widthMod, -1., 1.);
        double y;
        if (oversample) {
            const double mid = wrap(core.phase + in.pm + dt * .5);
            down.next(foldAt(wrap(core.phase + in.pm), amount, sym));
            y = down.next(foldAt(mid, amount, sym)).low;
        } else
            y = foldAt(wrap(core.phase + in.pm), amount, sym);
        core.advance(dt);
        y = dc.next(y);
        if (lowProtect > 0) {
            const double low = lowKeep.low(raw(wrap(core.phase)));
            y = y * (1 - lowProtect * .4) + lowProtect * low;
        }
        return tone.low(y) * outputGain * .25;
    }
    double peek(double p) const { return raw(wrap(p)) * .25; }
    void setPhase(double p) { core.phase = wrap(p); }
    const PhaseCore& phaseCore() const { return core; }

private:
    PhaseCore core;
    Random random;
    Motion motion;
    OnePole tone, lowKeep;
    DcBlock dc;
    Svf down;
    double rate = 48000, baseHz = 220, slope = .5, folding = .3, symmetry = 0, curveAmount = .5,
           inputGain = 1;
    double outputGain = 1, envFold = 0, motionRate = 0, motionAmount = 0, limit = .7, lowProtect = 0;
    double offset = 0;
    int source = 0, curve = 0;
    bool oversample = true;
    // Plus la note monte, moins on plie (les plis ajoutent des aigus qui se replient en faux sons).
    double autoLimit(double hz) const {
        if (limit <= 0)
            return 1;
        const double room = std::clamp(rate * .25 / std::max(20., hz) / 40, 0., 1.);
        return 1 - limit + limit * room;
    }
    double raw(double p) const {
        if (source == 1)
            return sine(p);
        if (source == 2)
            return 2 * p - 1;
        return 2 * (p < slope ? p / slope : 1 - (p - slope) / (1 - slope)) - 1;
    }
    double foldAt(double p, double amount, double sym) const {
        double x = raw(p) * inputGain + sym * .5 + offset * .5;
        const double gain = 1 + amount * 10;
        x = std::sin(x * gain * 1.5707963267948966);
        return shapeCurve(x);
    }
    double shapeCurve(double x) const {
        if (curve == 0 || curveAmount <= 0)
            return x;
        const double d = 1 + curveAmount * 4;
        double y = x;
        if (curve == 1)
            y = std::tanh(x * d) / std::tanh(d);
        else if (curve == 2)
            y = x > 0 ? std::tanh(x * d) / std::tanh(d) : x / (1 + std::abs(x) * curveAmount);
        else if (curve == 3)
            y = std::clamp(x * d, -1., 1.);
        else if (curve == 4)
            y = sine(x * curveAmount * 1.5);
        else if (curve == 5)
            y = std::sin(x * d * 3.141592653589793);
        else if (curve == 6)
            y = std::abs(x) * 2 - 1;
        else
            y = std::round(x * (17 - curveAmount * 15)) / (17 - curveAmount * 15);
        return x + std::min(1., curveAmount * 2) * (y - x);
    }
};
} // namespace anks::osc
