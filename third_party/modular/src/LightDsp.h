#pragma once
#include "RackTypes.h"
#include <cmath>
namespace anks {
// Native small processors inspired by LPG, slew limiting and energy sag.
// Fixed scalar states, no delay allocation, FFT, oversampling or nested synth.
class LightDsp {
    struct Channel {
        double low = 0, hp = 0, color = 0, previous = 0, bassPrevious = 0, energy = 0, pressure = 1,
               pressureTarget = 1, sv1 = 0, sv2 = 0;
    };
    std::array<Channel, 2> ch{};
    LightParameters p, target;
    double rate = 48000, slew = .002, wet = 0, mix = .8, level = 1, levelTarget = 1;
    double env = 0, mod = 0, curve = 0, gain = 0, heldMod = 0, attack = .01, release = .001, smooth = .001,
           sensitivity = 1, drive = 1, focus = .1, color = 1, hp = 0, openG = .1;
    int type = 0, tick = 0;
    bool enabled = false, sleeping = true, gate = false, lastGate = false, charging = false;
    static double db(double x) { return std::pow(10., x / 20.); }
    double coef(double seconds) const { return 1 - std::exp(-1 / (rate * std::max(.0001, seconds))); }
    double lowpass(double hz) const {
        return hz >= 20000 ? 1 : 1 - std::exp(-6.283185307179586 * std::clamp(hz, 10., rate * .44) / rate);
    }
    static double soft(double x) { return x / (1 + std::abs(x)); }
    static double fourth(double x) {
        const double a = x * x;
        return a * a;
    }
    void controls() {
        for (size_t i = 0; i < p.v.size(); ++i)
            if (lightFields[i].group == type)
                p.v[i] = lightFields[i].step == 1 ? target.v[i] : p.v[i] + .20 * (target.v[i] - p.v[i]);
        if (type == Module::LowPassGate) {
            attack = coef(p[lg_attack]);
            release = coef(p[lg_decay]);
            drive = db(p[lg_drive]);
            const double e = std::pow(std::clamp(env, 0., 1.), p[lg_response]);
            curve = p[lg_bias] + (1 - p[lg_bias]) * e;
            const double f = p[lg_tone] * (1 - p[lg_couple] + p[lg_couple] * (.025 + .975 * e));
            const double x = 3.14159265358979323846 * std::clamp(f / rate, .00001, .42);
            openG = x * (1 + .333333333 * x * x) / (1 - .133333333 * x * x);
        }
        if (type == Module::SlewTexture) {
            focus = lowpass(p[sl_focus]);
            color = lowpass(p[sl_color]);
            hp = p[sl_hpf] <= 20 ? 0 : lowpass(p[sl_hpf]);
            drive = db(p[sl_drive]);
        }
        if (type == Module::PowerMemory) {
            attack = coef(p[ps_attack]);
            release = coef(p[ps_recover]);
            drive = db(p[ps_drive]);
            sensitivity = db(p[ps_sensitivity]);
            color = lowpass(p[ps_color]);
            hp = p[ps_hpf] <= 20 ? 0 : lowpass(p[ps_hpf]);
            for (auto& c : ch)
                c.pressureTarget =
                    p[ps_floor] + (1 - p[ps_floor]) / (1 + 8 * p[ps_sag] * p[ps_sag] *
                                                               std::pow(std::min(8., c.energy), p[ps_curve]));
        }
        if (type == Module::EnvelopeFollower) {
            attack = coef(p[ef_attack]);
            release = coef(p[ef_release]);
            smooth = coef(p[ef_smooth]);
            sensitivity = db(p[ef_sensitivity]);
            curve = std::clamp(std::pow(std::clamp(env, 0., 1.), p[ef_curve]) + p[ef_offset], 0., 1.);
        }
    }

public:
    void prepare(double sr) {
        rate = sr;
        slew = coef(.01);
        reset();
    }
    void reset() {
        ch = {};
        env = mod = curve = gain = heldMod = 0;
        tick = 0;
        gate = lastGate = charging = false;
        sleeping = true;
        wet = 0;
    }
    void setGate(bool g) { gate = g; }
    double modulation() const { return heldMod; }
    void configure(const RackParameters& r, bool first = false) {
        const bool changed = type != r.type || first, waking = sleeping && r.on;
        if (changed || waking) {
            reset();
            first = true;
        }
        type = r.type;
        target = r.light;
        enabled = r.on;
        mixTarget = r.mix;
        levelTarget = r.level == 0 ? 1 : db(r.level);
        if (first) {
            p = target;
            mix = mixTarget;
            level = levelTarget;
            wet = enabled ? 1 : 0;
            sleeping = !enabled;
            controls();
        }
        if (!enabled && type == Module::EnvelopeFollower) {
            env = mod = heldMod = 0;
            sleeping = true;
        }
    }
    Stereo next(Stereo x) {
        if (sleeping)
            return x;
        if (!enabled && wet < 1e-7) {
            sleeping = true;
            wet = 0;
            return x;
        }
        wet += slew * ((enabled ? 1. : 0.) - wet);
        mix += slew * (mixTarget - mix);
        level += slew * (levelTarget - level);
        if ((tick++ & 31) == 0)
            controls();
        const double peak = std::min(16., std::max(std::abs(x.left), std::abs(x.right)));
        if (type == Module::EnvelopeFollower) {
            if (((tick - 1) & 63) == 0)
                heldMod = mod;
            const double desired = std::min(1., peak * sensitivity);
            env += (desired > env ? attack : release) * (desired - env);
            mod += smooth * (curve - mod);
            return x;
        }
        if (type == Module::LowPassGate) {
            if (gate && !lastGate)
                charging = true;
            lastGate = gate;
            const double goal = p[lg_mode] > .5 ? (gate ? 1 : 0) : (charging ? 1 : 0);
            env += (goal > env ? attack : release) * (goal - env);
            if (charging && env > .995)
                charging = false;
        }
        if (type == Module::LowPassGate)
            gain += slew * (curve - gain);
        Stereo out;
        for (int side = 0; side < 2; ++side) {
            auto& c = ch[size_t(side)];
            const double input = side ? x.right : x.left;
            double y = input;
            if (type == Module::LowPassGate) {
                double s = input * gain;
                if (p[lg_drive] > .0001)
                    s = soft(s * drive) * (1 + gain * .25);
                const double k = 1 / std::clamp(p[lg_resonance], .5, 2.), a = 1 / (1 + openG * (openG + k));
                const double v1 = a * (c.sv1 + openG * (s - c.sv2)), v2 = c.sv2 + openG * v1;
                c.sv1 = 2 * v1 - c.sv1;
                c.sv2 = 2 * v2 - c.sv2;
                y = v2 + p[lg_bleed] * (s - v2);
            }
            if (type == Module::SlewTexture) {
                c.low += focus * (input - c.low);
                const double high = (input - c.low) * drive;
                const double shape = side ? p[sl_stereo] : -p[sl_stereo];
                const double up = std::clamp(p[sl_rise] + p[sl_asym] * .2 + shape * .1, 0., 1.),
                             down = std::clamp(p[sl_fall] - p[sl_asym] * .2 - shape * .1, 0., 1.);
                const double scale = 44100. / rate * (1 + p[sl_follow] * peak * 4);
                const double rise = fourth(1 - up) * scale, fall = fourth(1 - down) * scale;
                c.previous += std::clamp(high - c.previous, -fall, rise);
                const double bassLimit = fourth(1 - std::max(up, down) * p[sl_bass]) * scale;
                c.bassPrevious += std::clamp(c.low - c.bassPrevious, -bassLimit, bassLimit);
                y = (c.low + p[sl_bass] * (c.bassPrevious - c.low)) + c.previous / drive;
                c.color += color * (y - c.color);
                y = c.color;
                if (hp > 0) {
                    c.hp += hp * (y - c.hp);
                    y -= c.hp;
                }
            }
            if (type == Module::PowerMemory) {
                const double energy = (1 - p[ps_stereo]) * std::abs(input) + p[ps_stereo] * peak;
                const double desired = std::min(8., energy * sensitivity);
                c.energy += (desired > c.energy ? attack : release) * (desired - c.energy);
                c.pressure += slew * (c.pressureTarget - c.pressure);
                const double reserve = c.pressure;
                const double bias = p[ps_bias] * .5;
                const double shaped = soft(input * drive + bias) - soft(bias);
                const double amount = std::clamp(p[ps_drive] / 6., 0., 1.);
                y = input + amount * (shaped - input);
                y *= reserve;
                c.color += color * (y - c.color);
                y = c.color;
                if (hp > 0) {
                    c.hp += hp * (y - c.hp);
                    y -= c.hp;
                }
            }
            const double result = input + wet * (level * (input + mix * (y - input)) - input);
            if (side)
                out.right = std::clamp(result, -16., 16.);
            else
                out.left = std::clamp(result, -16., 16.);
        }
        return out;
    }

private:
    double mixTarget = .8;
};
} // namespace anks
