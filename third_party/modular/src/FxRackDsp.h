#pragma once
#include "AirwindowsDsp.h"
#include "RackTypes.h"
namespace anks {
class AirBank {
    air::PurestDrive e1;
    air::Mackity e2;
    air::Highpass e3;
    air::Lowpass e4;
    air::Chorus e5;
    air::PurestEcho e6;
    air::Reverb e7;
    air::Mojo e8;
    double rate = 48000;

public:
    void prepare(double sr) {
        rate = sr;
        e1.prepare(sr);
        e2.prepare(sr);
        e3.prepare(sr);
        e4.prepare(sr);
        e5.prepare(sr);
        e6.prepare(sr);
        e7.prepare(sr);
        e8.prepare(sr);
    }
    void reset(int kind) {
        switch (kind) {
            case 1:
                e1.reset();
                break;
            case 2:
                e2.reset();
                break;
            case 3:
                e3.reset();
                break;
            case 4:
                e4.reset();
                break;
            case 5:
                e5.reset();
                break;
            case 6:
                e6.reset();
                break;
            case 7:
                e7.reset();
                break;
            case 8:
                e8.reset();
                break;
        }
    }
    Stereo next(int kind, const std::array<double, 5>& values, Stereo x) {
        double a = x.left, b = x.right;
        double* io[] = {&a, &b};
        switch (kind) {
            case 1:
                for (int n = 0; n < fxCounts[kind]; ++n)
                    e1.set(n, values[size_t(n)]);
                e1.process(io, io, 1);
                break;
            case 2:
                for (int n = 0; n < fxCounts[kind]; ++n)
                    e2.set(n, values[size_t(n)]);
                e2.process(io, io, 1);
                break;
            case 3:
                for (int n = 0; n < fxCounts[kind]; ++n)
                    e3.set(n, values[size_t(n)]);
                e3.process(io, io, 1);
                break;
            case 4:
                for (int n = 0; n < fxCounts[kind]; ++n)
                    e4.set(n, values[size_t(n)]);
                e4.process(io, io, 1);
                break;
            case 5:
                for (int n = 0; n < fxCounts[kind]; ++n)
                    e5.set(n, values[size_t(n)]);
                e5.process(io, io, 1);
                break;
            case 6:
                for (int n = 0; n < fxCounts[kind]; ++n)
                    e6.set(n, values[size_t(n)]);
                e6.process(io, io, 1);
                break;
            case 7:
                for (int n = 0; n < fxCounts[kind]; ++n)
                    e7.set(n, values[size_t(n)]);
                e7.process(io, io, 1);
                break;
            case 8:
                for (int n = 0; n < fxCounts[kind]; ++n)
                    e8.set(n, values[size_t(n)]);
                e8.process(io, io, 1);
                break;
        }
        return {std::isfinite(a) ? std::clamp(a, -16., 16.) : 0,
                std::isfinite(b) ? std::clamp(b, -16., 16.) : 0};
    }
};
class FxRackDsp {
    std::array<std::unique_ptr<AirBank>, 2> bank;
    FxSettings p;
    std::array<std::array<double, 5>, 2> smoothed{};
    std::array<int, 2> last{{-1, -1}};
    double slew = .002, wet = 0, level = 1, mix = .8, mixTarget = .8, levelTarget = 1;
    bool on = false, first = true;
    double rate = 48000;
    int transition = 0;
    Stereo lastOutput, from;
    bool reverse = false;
    std::array<double, 2> sideWet{{1, 1}};

public:
    void prepare(double sr, bool allocate = false) {
        rate = sr;
        slew = 1 - std::exp(-1 / (sr * .015));
        if (allocate || ready())
            for (auto& b : bank) {
                if (!b)
                    b = std::make_unique<AirBank>();
                b->prepare(sr);
            }
        reset();
    }
    bool ready() const { return bank[0] != nullptr; }
    void reset() {
        for (int i = 0; i < 2; ++i)
            if (bank[i] && last[i] > 0)
                bank[i]->reset(last[i]);
        first = true;
        wet = 0;
        transition = 0;
        lastOutput = {};
        sideWet = {1, 1};
    }
    void configure(const RackParameters& r) {
        if (!first && (r.fx.reverse != reverse || r.fx.kind != last)) {
            transition = std::max(1, int(rate * .003));
            from = lastOutput;
        }
        p = r.fx;
        reverse = p.reverse;
        on = r.on;
        mixTarget = r.mix;
        levelTarget = std::pow(10., r.level / 20);
        for (int i = 0; i < 2; ++i)
            if (first || last[i] != p.kind[i]) {
                if (bank[i])
                    bank[i]->reset(p.kind[i]);
                last[i] = p.kind[i];
                smoothed[i] = p.value[i];
            }
        if (first) {
            wet = on ? 1 : 0;
            mix = mixTarget;
            level = levelTarget;
            first = false;
        }
    }
    Stereo next(Stereo x) {
        if (!ready() || (!on && wet < 1e-7))
            return x;
        wet += slew * ((on ? 1. : 0.) - wet);
        mix += slew * (mixTarget - mix);
        level += slew * (levelTarget - level);
        auto y = x;
        for (int n = 0; n < 2; ++n) {
            int i = p.reverse ? 1 - n : n;
            sideWet[i] += slew * ((p.on[i] ? 1. : 0.) - sideWet[i]);
            if (sideWet[i] < 1e-7 || p.kind[i] == 0)
                continue;
            for (int j = 0; j < 5; ++j)
                smoothed[i][j] += slew * (p.value[i][j] - smoothed[i][j]);
            auto z = bank[i]->next(p.kind[i], smoothed[i], y);
            y = {y.left + sideWet[i] * (z.left - y.left), y.right + sideWet[i] * (z.right - y.right)};
        }
        Stereo result{x.left + wet * (level * (x.left + mix * (y.left - x.left)) - x.left),
                      x.right + wet * (level * (x.right + mix * (y.right - x.right)) - x.right)};
        if (transition > 0) {
            double f = 1 - double(transition) / std::max(1, int(rate * .003));
            result = {from.left * (1 - f) + result.left * f, from.right * (1 - f) + result.right * f};
            --transition;
        }
        lastOutput = result;
        return result;
    }
};
} // namespace anks
