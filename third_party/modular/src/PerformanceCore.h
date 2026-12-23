#pragma once
#include "Engine.h"
#include "LoopSync.h"
#include "DrawingCurve.h"
namespace anks::performance {
constexpr int points = 512;
struct Macro {
    int module = -1, field = 1, mode = 0, shape = 0, cc = -1, channel = 0;
    Drawing drawing;
    double low = 0, high = 1, cycles = 1, hz = 1, depth = 1;
    bool sync = true, record = false, recording = false, hasCurve = false;
    std::array<float, points> curve{};
    double started = 0, lastPosition = 0;
    int lastBin = 0;
    float lastValue = 0;
    void clear() {
        hasCurve = false;
        record = recording = false;
    }
    double evaluate(double manual, double beat, double seconds, bool play) {
        double pos = std::fmod(std::max(0., beat) / 4., 1.);
        if (record && play && !recording) {
            curve.fill(float(manual));
            started = beat;
            lastPosition = pos;
            lastBin = int(pos * points) % points;
            lastValue = float(manual);
            recording = true;
            hasCurve = true;
            record = false;
        }
        if (recording) {
            if (!play) {
                recording = false;
            } else {
                int bin = int(pos * points) % points;
                int distance = (bin - lastBin + points) % points;
                for (int n = 1; n <= distance; ++n)
                    curve[size_t((lastBin + n) % points)] =
                        lastValue + (float(manual) - lastValue) * float(n) / std::max(1, distance);
                curve[size_t(bin)] = float(manual);
                lastBin = bin;
                lastValue = float(manual);
                if (beat - started >= 4 - 1e-8)
                    recording = false;
                return low + (high - low) * manual;
            }
        }
        double value = manual;
        if (mode == 2 && play) {
            const double length = 4. * std::clamp(drawing.bars, 1, drawMaxBars);
            value = drawing.at(std::fmod(std::max(0., beat), length) / length);
        } else if (mode == 1) {
            double phase = sync ? beat / (4 * std::max(.0625, cycles)) : seconds * hz;
            phase -= std::floor(phase);
            double wave = shape == 1   ? 1 - std::abs(phase * 2 - 1)
                          : shape == 2 ? phase
                          : shape == 3 ? (phase < .5 ? 1 : 0)
                                       : .5 - .5 * std::cos(6.283185307179586 * phase);
            value = .5 + (wave - .5) * depth * manual;
        } else if (hasCurve && play) {
            double x = pos * points;
            int i = int(x) % points;
            value =
                curve[size_t(i)] + (curve[size_t((i + 1) % points)] - curve[size_t(i)]) * (x - std::floor(x));
        }
        return std::clamp(low + (high - low) * value, 0., 1.);
    }
};
inline ParameterTarget target(RackParameters& p, int index) {
    if (index >= 0 && index < int(rackFields.size())) {
        const auto* field = &rackFields[size_t(index)];
        auto main = mainTargets(p);
        for (auto& t : main)
            if (t.field == field)
                return t;
        // Additional targets are handled explicitly rather than using pointer arithmetic on structs.
        if (index == 1)
            return {&p.mix, nullptr, field};
        if (index == 2)
            return {&p.level, nullptr, field};
        return {};
    }
    index -= int(rackFields.size());
    if (index >= 0 && index < int(lightFields.size()))
        return {&p.light[index], nullptr, &lightFields[size_t(index)]};
    index -= int(lightFields.size());
    if (index >= 0 && index < 10)
        return {&p.fx.value[size_t(index / 5)][size_t(index % 5)], nullptr, &fxFields[size_t(index)]};
    // 1.12 : reglages des modules de vie, numerotes apres ceux du FX Rack.
    index -= 10;
    if (index >= 0 && index < int(lifeFields.size()))
        return {&p.life[index], nullptr, &lifeFields[size_t(index)]};
    return {};
}
inline int index(const RackField* f) {
    for (size_t i = 0; i < rackFields.size(); ++i)
        if (f == &rackFields[i])
            return int(i);
    for (size_t i = 0; i < lightFields.size(); ++i)
        if (f == &lightFields[i])
            return int(rackFields.size() + i);
    for (size_t i = 0; i < fxFields.size(); ++i)
        if (f == &fxFields[i])
            return int(rackFields.size() + lightFields.size() + i);
    for (size_t i = 0; i < lifeFields.size(); ++i)
        if (f == &lifeFields[i])
            return int(rackFields.size() + lightFields.size() + 10 + i);
    return -1;
}
// 1.15.0 : cible « Moteur » d'une macro (module = rackSlotCount) : un reglage du chassis.
inline constexpr int engineTarget = int(rackSlotCount);
inline bool engineField(int field) {
    return field >= 0 && field < int(chassisFieldCount) && field != preview_level && field != preview_on &&
           field != mod_wheel && field != osc_layout && field != fz_mode && field != fz_note &&
           field != fz_length;
}
inline double chassisValue(const ChassisFieldInfo& f, double normalized) {
    double v = f.min + (f.max - f.min) * std::pow(std::clamp(normalized, 0., 1.), 1. / f.skew);
    if (f.step > 0)
        v = f.min + f.step * std::round((v - f.min) / f.step);
    return std::clamp(v, double(f.min), double(f.max));
}
inline void applyChassis(std::array<double, chassisFieldCount>& c, int field, double normalized) {
    if (engineField(field))
        c[size_t(field)] = chassisValue(chassisFields[size_t(field)], normalized);
}
// Molette de modulation : a 0 le reglage reste ou il est, a fond il atteint son maximum.
inline void pushChassis(std::array<double, chassisFieldCount>& c, int field, double wheel) {
    if (field < 0 || field >= int(chassisFieldCount) || wheel <= 0)
        return;
    const auto& f = chassisFields[size_t(field)];
    const double base = std::pow(std::clamp((c[size_t(field)] - f.min) / (f.max - f.min), 0., 1.), f.skew);
    c[size_t(field)] = chassisValue(f, base + (1 - base) * std::clamp(wheel, 0., 1.));
}
// Une macro qui visait un reglage de DERIVE (emplacement) vise le meme reglage de la page Vie (-1 : aucun).
inline int lifeToChassis(int field) {
    const int life = field - int(rackFields.size() + lightFields.size() + 10);
    return life >= dr_amount && life <= dr_spread ? int(lr_amount) + life : -1;
}
inline void apply(RackParameters& p, int field, double normalized) {
    auto t = target(p, field);
    if (!t.field)
        return;
    auto& f = *t.field;
    double v = f.min + (f.max - f.min) * std::pow(std::clamp(normalized, 0., 1.), 1. / f.skew);
    if (f.step > 0)
        v = f.min + f.step * std::round((v - f.min) / f.step);
    t.set(std::clamp(v, double(f.min), double(f.max)));
}
} // namespace anks::performance
