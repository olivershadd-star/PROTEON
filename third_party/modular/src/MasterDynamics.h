#pragma once
#include <stddef.h>
#include "RackTypes.h"
#include <algorithm>
#include <cmath>
namespace anks::performance {
struct MasterSettings {
    bool bypass = false, compressor = false, limiter = false;
    double inputDb = 0, thresholdDb = -18, ratio = 3, attackMs = 10, releaseMs = 150;
    double kneeDb = 6, makeupDb = 0, compressorMix = 1, sidechainHz = 20;
    double limiterInputDb = 0, ceilingDb = -1, releaseLimitMs = 100;
    bool operator==(const MasterSettings&) const = default;
};
// One stereo processor for the complete mix. No delay, allocation, or lock.
// The limiter follows the sample-peak / release principle used in KICK Lab;
// it is a safety limiter, not an oversampled true-peak or lookahead limiter.
class MasterDynamics {
    MasterSettings cached;
    double rate = 48000, slew = 0, inputGain = 1, inputTarget = 1;
    double compWet = 0, compTarget = 0, limitWet = 0, limitTarget = 0;
    double attack = 0, release = 0, limitRelease = 0, sidechain = 0;
    double threshold = -18, ratioSlope = 2. / 3., knee = 6, makeup = 1, mix = 1;
    double ceiling = .891250938, limiterInput = 1;
    double reductionTarget = 0, envelopeGain = 1, envelopeTarget = 1;
    double limiterGain = 1, windowPeak = 0;
    double detectorL = 0, detectorR = 0, minimumComp = 1, minimumLimit = 1;
    int detectorFrames = 0;
    bool configured = false;
    static double gain(double db) { return std::pow(10., db / 20); }
    double coefficient(double milliseconds) const { return -std::expm1(-1000 / (rate * milliseconds)); }
    static double legal(double x, double low, double high, double fallback) {
        return std::isfinite(x) ? std::clamp(x, low, high) : fallback;
    }
    static double finite(double x) { return std::isfinite(x) ? x : 0; }
    static double meter(double x) { return x < 1 ? -20 * std::log10(std::max(x, 1e-12)) : 0; }
    static void settle(double& x, double target, double speed) {
        x += (target - x) * speed;
        if (std::abs(x - target) < 1e-12)
            x = target;
    }
    void configure(const MasterSettings& s) {
        inputTarget = s.bypass ? 1 : gain(legal(s.inputDb, -24, 12, 0));
        compTarget = !s.bypass && s.compressor ? 1 : 0;
        limitTarget = !s.bypass && s.limiter ? 1 : 0;
        attack = coefficient(legal(s.attackMs, .1, 100, 10));
        release = coefficient(legal(s.releaseMs, 10, 1000, 150));
        limitRelease = coefficient(legal(s.releaseLimitMs, 5, 1000, 100));
        sidechain = -std::expm1(-6.283185307179586 * legal(s.sidechainHz, 0, 300, 20) / rate);
        threshold = legal(s.thresholdDb, -60, 0, -18);
        ratioSlope = 1 - 1 / legal(s.ratio, 1, 20, 3);
        knee = legal(s.kneeDb, 0, 12, 6);
        makeup = gain(legal(s.makeupDb, -12, 24, 0));
        mix = legal(s.compressorMix, 0, 1, 1);
        ceiling = gain(legal(s.ceilingDb, -12, -.1, -1));
        limiterInput = gain(legal(s.limiterInputDb, -12, 12, 0));
    }
    void detect(Stereo x) {
        detectorL += sidechain * (x.left - detectorL);
        detectorR += sidechain * (x.right - detectorR);
        const double peak = std::max(std::abs(x.left - detectorL), std::abs(x.right - detectorR));
        windowPeak = std::max(windowPeak, peak);
        // Evaluate the logarithmic transfer every eight frames; gain is smoothed every frame.
        if (++detectorFrames != 8)
            return;
        const double over = 20 * std::log10(std::max(windowPeak, 1e-12)) - threshold;
        if (knee > 0 && over > -knee * .5 && over < knee * .5) {
            const double v = over + knee * .5;
            reductionTarget = ratioSlope * v * v / (2 * knee);
        } else
            reductionTarget = ratioSlope * std::max(0., over);
        envelopeTarget = gain(-reductionTarget);
        windowPeak = 0;
        detectorFrames = 0;
    }
    Stereo compress(Stereo x) {
        if ((compWet == 0 && compTarget == 0) || mix == 0) {
            reductionTarget = windowPeak = detectorL = detectorR = 0;
            envelopeGain = envelopeTarget = 1;
            detectorFrames = 0;
            return x;
        }
        detect(x);
        envelopeGain += (envelopeTarget - envelopeGain) * (envelopeTarget < envelopeGain ? attack : release);
        const double wet = compWet * mix;
        const double compressedGain = envelopeGain;
        minimumComp = std::min(minimumComp, 1 - wet + wet * compressedGain);
        const double amount = 1 - wet + wet * makeup * compressedGain;
        return {x.left * amount, x.right * amount};
    }
    Stereo limit(Stereo x) {
        if (limitWet == 0 && limitTarget == 0) {
            limiterGain = 1;
            return x;
        }
        Stereo driven{x.left * limiterInput, x.right * limiterInput};
        const double peak = std::max(std::abs(driven.left), std::abs(driven.right));
        const double target = peak > ceiling ? ceiling / peak : 1;
        // One gain for L/R; immediate downward action, continuous recovery, no block-wide pumping.
        limiterGain = std::min(target, limiterGain + (1 - limiterGain) * limitRelease);
        const double applied = 1 + limitWet * (limiterGain - 1);
        minimumLimit = std::min(minimumLimit, applied);
        const Stereo wet{driven.left * limiterGain, driven.right * limiterGain};
        if (limitWet == 1)
            return {std::clamp(wet.left, -ceiling, ceiling), std::clamp(wet.right, -ceiling, ceiling)};
        return {x.left + (wet.left - x.left) * limitWet, x.right + (wet.right - x.right) * limitWet};
    }
public:
    double inputPeak = 0, beforeLimiterPeak = 0, outputPeak = 0;
    void prepare(double sr, const MasterSettings& settings) {
        rate = legal(sr, 8000, 384000, 48000);
        slew = coefficient(5);
        configured = false;
        reductionTarget = windowPeak = detectorL = detectorR = 0;
        envelopeGain = envelopeTarget = 1;
        detectorFrames = 0;
        limiterGain = 1;
        beginBlock(settings);
        inputGain = inputTarget;
        compWet = compTarget;
        limitWet = limitTarget;
    }
    void beginBlock(const MasterSettings& settings) {
        minimumComp = minimumLimit = 1;
        inputPeak = beforeLimiterPeak = outputPeak = 0;
        if (configured && settings == cached)
            return;
        cached = settings;
        configured = true;
        configure(settings);
    }
    Stereo next(Stereo x) {
        x = {finite(x.left), finite(x.right)};
        settle(inputGain, inputTarget, slew);
        settle(compWet, compTarget, slew);
        settle(limitWet, limitTarget, slew);
        x = {x.left * inputGain, x.right * inputGain};
        inputPeak = std::max({inputPeak, std::abs(x.left), std::abs(x.right)});
        x = compress(x);
        beforeLimiterPeak = std::max({beforeLimiterPeak, std::abs(x.left), std::abs(x.right)});
        x = limit(x);
        outputPeak = std::max({outputPeak, std::abs(x.left), std::abs(x.right)});
        return x;
    }
    double compressorReduction() const { return meter(minimumComp); }
    double limiterReduction() const { return meter(minimumLimit); }
};
} // namespace anks::performance
