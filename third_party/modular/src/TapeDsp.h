#pragma once
#include "DriftDsp.h"
#include "RackTypes.h"
#include <array>
#include <cmath>
#include <cstdint>
namespace anks {
// BANDE (1.12) : coloration douce facon magnetophone, en fin de chaine.
// Pousser, chaleur (saturation douce), pertes d'aigus selon la vitesse de bande,
// wow et flutter, souffle qui suit le volume, grave intact, usure (« Abime »).
// Memoire fixe : aucune allocation, aucun verrou pendant le calcul du son.
// Le son direct et le son traite sortent avec le meme petit retard (5 ms) pour que
// le melange ne creuse pas le timbre.
class TapeDsp {
public:
    static constexpr int capacity = 4096;
    static constexpr double centerSeconds = .005;
    void prepare(double sr) {
        rate = sr;
        slew = 1 - std::exp(-1 / (rate * .01));
        center = std::min(double(capacity) * .45, rate * centerSeconds);
        envAttack = coef(.005);
        envRelease = coef(.3);
        hissFilter = lowpass(400);
        bassCoef = lowpass(120);
        reset();
    }
    void reset() {
        for (auto& c : ch)
            c = Channel{};
        write = 0;
        valid = 0;
        clock = 0;
        wowPhase = flutterPhase = flutterPhase2 = 0;
        noise = 0x9e3779b9u;
        wet = 0;
        sleeping = true;
    }
    void configure(const RackParameters& r, bool first) {
        const bool waking = sleeping && r.on;
        // Rallume en cours de note : la memoire de bande a continue d'enregistrer,
        // fondu depuis le son direct pour eviter un clic.
        const bool fadeIn = waking && !first;
        if (first)
            reset();
        if (fadeIn)
            ch = {};
        if (waking)
            first = true;
        enabled = r.on;
        mixTarget = r.mix;
        levelTarget = r.level == 0 ? 1 : std::pow(10., r.level / 20);
        const auto& l = r.life;
        pushTarget = std::pow(10., std::clamp(l[tp_push], -12., 18.) / 20);
        warmth = std::clamp(l[tp_warmth], 0., 1.);
        worn = std::clamp(l[tp_worn], 0., 1.);
        const int speed = std::clamp(int(std::lround(l[tp_speed])), 0, 3);
        const double cut[] = {6500, 10000, 15000, 19500};
        head = lowpass(cut[speed] * (1 - .6 * worn));
        wowTarget = std::clamp(l[tp_wow], 0., 1.) * .0025 * rate * (1 + .5 * worn);
        flutterTarget = std::clamp(l[tp_flutter], 0., 1.) * .00025 * rate;
        hiss = .03 * std::clamp(l[tp_hiss], 0., 1.);
        keepBass = l[tp_bass] > .5;
        if (first) {
            push = pushTarget;
            mix = mixTarget;
            level = levelTarget;
            wowDepth = wowTarget;
            flutterDepth = flutterTarget;
            wet = enabled && !fadeIn ? 1 : 0;
            sleeping = !enabled;
        }
    }
    Stereo next(Stereo x) {
        // La bande enregistre toujours, meme coupee : la rallumer ne fait pas de trou.
        data[0][size_t(write)] = float(x.left);
        data[1][size_t(write)] = float(x.right);
        if (valid < capacity)
            ++valid;
        if (!sleeping && !enabled && wet < 1e-7) {
            sleeping = true;
            wet = 0;
        }
        if (sleeping) {
            write = (write + 1) % capacity;
            return x;
        }
        smoothControls();
        const double offset = modulation();
        const double drop = dropout();
        Stereo out;
        out.left = channel(0, x.left, offset, drop);
        out.right = channel(1, x.right, offset, drop);
        write = (write + 1) % capacity;
        return out;
    }

private:
    struct Channel {
        double low = 0, head1 = 0, head2 = 0, env = 0, hissLow = 0;
    };
    std::array<std::array<float, capacity>, 2> data{};
    std::array<Channel, 2> ch{};
    int write = 0, valid = 0;
    uint64_t clock = 0;
    uint32_t noise = 0x9e3779b9u;
    bool enabled = false, sleeping = true, keepBass = true;
    double rate = 48000, slew = .002, center = 240, envAttack = .004, envRelease = .0001, hissFilter = .05,
           bassCoef = .015;
    double wet = 0, mix = .8, mixTarget = .8, level = 1, levelTarget = 1, push = 1, pushTarget = 1;
    double warmth = .3, worn = 0, head = .9, hiss = 0;
    double wowDepth = 0, wowTarget = 0, flutterDepth = 0, flutterTarget = 0;
    double wowPhase = 0, flutterPhase = 0, flutterPhase2 = 0;
    double coef(double seconds) const { return 1 - std::exp(-1 / (rate * std::max(.0001, seconds))); }
    double lowpass(double hz) const {
        return 1 - std::exp(-6.283185307179586 * std::clamp(hz, 10., rate * .44) / rate);
    }
    static double wrap(double p) { return p - std::floor(p); }
    void smoothControls() {
        wet += slew * ((enabled ? 1. : 0.) - wet);
        mix += slew * (mixTarget - mix);
        level += slew * (levelTarget - level);
        push += slew * (pushTarget - push);
        wowDepth += slew * (wowTarget - wowDepth);
        flutterDepth += slew * (flutterTarget - flutterDepth);
    }
    // Ecart de lecture (en echantillons) : wow lent et irregulier, flutter rapide.
    double modulation() {
        ++clock;
        const double seconds = double(clock) / rate;
        wowPhase = wrap(wowPhase + .55 / rate);
        flutterPhase = wrap(flutterPhase + 6.2 / rate);
        flutterPhase2 = wrap(flutterPhase2 + 9.7 / rate);
        constexpr double tau = 6.283185307179586;
        const double irregular = drift::glide(0x7a9e1u, seconds * (.4 + .8 * worn));
        const double wow = .65 * std::sin(tau * wowPhase) + .35 * irregular;
        const double flutter = .6 * std::sin(tau * flutterPhase) + .4 * std::sin(tau * flutterPhase2);
        return wowDepth * wow + flutterDepth * flutter;
    }
    // Usure : petits creux de niveau, comme une bande abimee.
    double dropout() const {
        if (worn <= 0)
            return 1;
        const double n = std::max(0., drift::glide(0x3d1u, double(clock) / rate * 2.5));
        return 1 - worn * .7 * n * n * n;
    }
    double read(int side, double delay) const {
        double p = double(write) - delay;
        while (p < 0)
            p += capacity;
        const int a = int(p) % capacity;
        const int b = (a + 1) % capacity;
        const auto& d = data[size_t(side)];
        const double av = valid == capacity || a < valid ? d[size_t(a)] : 0.;
        const double bv = valid == capacity || b < valid ? d[size_t(b)] : 0.;
        return av + (bv - av) * (p - std::floor(p));
    }
    double white() {
        noise ^= noise << 13;
        noise ^= noise >> 17;
        noise ^= noise << 5;
        return double(noise) / 2147483647.5 - 1;
    }
    // Courbe douce facon bande : arrondit les crêtes sans casser le son.
    static double curve(double x) { return x / std::sqrt(1 + x * x); }
    double channel(int side, double input, double offset, double drop) {
        auto& c = ch[size_t(side)];
        const double dry = read(side, center);
        double y = read(side, center + offset) * push;
        double low = 0;
        if (keepBass) {
            c.low += bassCoef * (y - c.low);
            low = c.low;
            y -= low;
        }
        y += warmth * (curve(y) - y);
        y /= push;
        c.head1 += head * (y - c.head1);
        c.head2 += head * (c.head1 - c.head2);
        y = c.head2 * drop;
        const double size = std::abs(input);
        c.env += (size > c.env ? envAttack : envRelease) * (size - c.env);
        if (hiss > 0) {
            const double n = white();
            c.hissLow += hissFilter * (n - c.hissLow);
            y += hiss * c.env * (n - c.hissLow);
        }
        if (keepBass)
            y += low / push;
        const double treated = level * (dry + mix * (y - dry));
        return std::clamp(input + wet * (treated - input), -16., 16.);
    }
};
} // namespace anks
