#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>
namespace anks::performance {
// 1.15.2 : mode Dessin (mode 2). 16 pas par mesure, 1 a 4 mesures ; forme 0 = escalier, 1 = courbe
// (escalier lisse), 2 = points relies.
constexpr int drawStepsPerBar = 16, drawMaxBars = 4, drawSteps = drawStepsPerBar * drawMaxBars;
enum DrawShape {
    drawStairs = 0,
    drawCurve = 1,
    drawPoints = 2
};
constexpr int drawResolution = 2048, drawNodeLimit = 128;
struct DrawNode {
    float x = 0, y = .5f, tension = 0;
    int form = 0;
    bool operator==(const DrawNode&) const = default;
};
struct Drawing {
    std::array<float, drawSteps> value{};
    std::array<bool, drawSteps> point{};
    int bars = 1, shape = drawStairs;
    bool detailed = false, locked = false;
    bool operator==(const Drawing&) const;
    int smoothPass = 0, nodeCount = 0;
    std::array<float, drawResolution + 1> table{};
    std::array<DrawNode, drawNodeLimit> nodes{};
    void sampleLegacy();
    void fill(float);
    void stroke(int, float, int, float);
    void smooth();
    void toPoints();
    int addPoint(float, float);
    bool erasePoint(int);
    void bake();
    void preset(int);
    void invert();
    void vary(float, uint32_t);
    void join();
    void transform(float, float);
    int steps() const { return std::clamp(bars, 1, drawMaxBars) * drawStepsPerBar; }
    // Points : un point relie au suivant (en boucle) ; aucun point = en bas.
    double pointsAt(double x) const {
        const int count = steps();
        int before = -1, after = -1;
        for (int k = 0; k < count; ++k) {
            const int back = (int(x) - k + count) % count, ahead = (int(x) + 1 + k) % count;
            if (before < 0 && point[size_t(back)])
                before = back;
            if (after < 0 && point[size_t(ahead)])
                after = ahead;
        }
        if (before < 0)
            return 0;
        const double from = x - std::fmod(x - before + count, double(count));
        const double span = std::fmod(after - before + count - 1, double(count)) + 1;
        return value[size_t(before)] + (value[size_t(after)] - value[size_t(before)]) * (x - from) / span;
    }
    // pos = 0..1 sur toute la longueur du dessin.
    double at(double pos) const {
        if (detailed) {
            const double x = std::clamp(pos, 0., 1.) * drawResolution;
            const int i = std::min(drawResolution - 1, int(x));
            return table[size_t(i)] + (table[size_t(i + 1)] - table[size_t(i)]) * (x - i);
        }
        const int count = steps();
        const double x = std::clamp(pos, 0., 1.) * count;
        const int i = std::min(count - 1, int(x));
        if (shape == drawPoints)
            return std::clamp(pointsAt(std::min(x, count - 1e-9)), 0., 1.);
        if (shape == drawCurve) {
            // La courbe passe par le milieu de chaque pas.
            const double c = std::fmod(x - .5 + count, double(count));
            const int j = std::min(count - 1, int(c));
            const double a = value[size_t(j)], b = value[size_t((j + 1) % count)];
            return a + (b - a) * (.5 - .5 * std::cos(3.141592653589793 * (c - j)));
        }
        return value[size_t(i)];
    }
};
inline bool Drawing::operator==(const Drawing& other) const {
    if (value != other.value || point != other.point || bars != other.bars || shape != other.shape ||
        detailed != other.detailed || locked != other.locked || smoothPass != other.smoothPass ||
        nodeCount != other.nodeCount || (detailed && table != other.table))
        return false;
    for (int i = 0; i < nodeCount; ++i)
        if (nodes[size_t(i)] != other.nodes[size_t(i)])
            return false;
    return true;
}
inline double drawSegment(double t, float tension, int form) {
    t = std::clamp(t, 0., 1.);
    const double exponent = std::pow(8., std::abs(tension));
    const double u = tension >= 0 ? std::pow(t, exponent) : 1 - std::pow(1 - t, exponent);
    if (form == 1)
        return u * u * (3 - 2 * u);
    if (form == 2)
        return t >= 1 ? 1 : 0;
    if (form == 3)
        return t >= 1 ? 1 : std::floor(u * 8) / 8;
    if (form == 4)
        return u + .12 * std::sin(8 * 3.141592653589793 * u) * std::sin(3.141592653589793 * u);
    if (form == 5)
        return u + .12 * (2 / 3.141592653589793) * std::asin(std::sin(8 * 3.141592653589793 * u)) *
                       std::sin(3.141592653589793 * u);
    if (form == 6)
        return u + .12 * (std::sin(8 * 3.141592653589793 * u) >= 0 ? 1 : -1) *
                       std::sin(3.141592653589793 * u);
    return u;
}
inline void Drawing::sampleLegacy() {
    if (detailed)
        return;
    for (int i = 0; i <= drawResolution; ++i)
        table[size_t(i)] = float(at(std::min(double(i) / drawResolution, 1. - 1e-10)));
    detailed = true;
}
inline void Drawing::fill(float y) {
    value.fill(std::clamp(y, 0.f, 1.f));
    point.fill(false);
    shape = drawStairs;
    table.fill(std::clamp(y, 0.f, 1.f));
    detailed = false;
    nodeCount = smoothPass = 0;
}
inline void Drawing::stroke(int from, float a, int to, float b) {
    sampleLegacy();
    from = std::clamp(from, 0, drawResolution);
    to = std::clamp(to, 0, drawResolution);
    for (int i = std::min(from, to); i <= std::max(from, to); ++i) {
        const double t = from == to ? 1 : double(i - from) / (to - from);
        table[size_t(i)] = float(std::clamp(a + (b - a) * t, 0., 1.));
    }
    nodeCount = smoothPass = 0;
}
inline void Drawing::smooth() {
    sampleLegacy();
    const auto source = table;
    const int radius = smoothPass == 0 ? std::max(2, drawResolution / (steps() * 6))
                                      : std::max(4, drawResolution / (steps() * 2));
    double mean = 0;
    for (int i = 0; i < drawResolution; ++i)
        mean += source[size_t(i)] / double(drawResolution);
    for (int i = 0; i < drawResolution; ++i) {
        double sum = 0, weights = 0;
        for (int j = -radius; j <= radius; ++j) {
            const double weight = radius + 1 - std::abs(j);
            sum += weight * source[size_t((i + j + drawResolution) % drawResolution)];
            weights += weight;
        }
        const double y = sum / weights;
        table[size_t(i)] = float(mean + (y - mean) * (smoothPass >= 2 ? .72 : 1));
    }
    table.back() = table.front();
    nodeCount = 0;
    smoothPass = std::min(smoothPass + 1, 1000);
}
inline void Drawing::bake() {
    if (nodeCount < 2)
        return;
    int k = 0;
    for (int i = 0; i <= drawResolution; ++i) {
        const double x = double(i) / drawResolution;
        while (k + 2 < nodeCount && x > nodes[size_t(k + 1)].x)
            ++k;
        const auto& a = nodes[size_t(k)];
        const auto& b = nodes[size_t(k + 1)];
        const double t = (x - a.x) / std::max(1e-7f, b.x - a.x);
        table[size_t(i)] = float(std::clamp(a.y + (b.y - a.y) * drawSegment(t, a.tension, a.form), 0., 1.));
    }
    detailed = true;
    smoothPass = 0;
}
inline int Drawing::addPoint(float x, float y) {
    x = std::clamp(x, 0.f, 1.f);
    y = std::clamp(y, 0.f, 1.f);
    int k = 0;
    while (k < nodeCount && nodes[size_t(k)].x < x - 1e-6f)
        ++k;
    if (k < nodeCount && std::abs(nodes[size_t(k)].x - x) < 1e-6f) {
        nodes[size_t(k)].y = y;
    } else {
        if (nodeCount == drawNodeLimit)
            return -1;
        for (int j = nodeCount; j > k; --j)
            nodes[size_t(j)] = nodes[size_t(j - 1)];
        nodes[size_t(k)] = {x, y, 0, 0};
        ++nodeCount;
    }
    bake();
    return k;
}
inline bool Drawing::erasePoint(int index) {
    if (index <= 0 || index >= nodeCount - 1)
        return false;
    for (int k = index; k + 1 < nodeCount; ++k)
        nodes[size_t(k)] = nodes[size_t(k + 1)];
    --nodeCount;
    bake();
    return true;
}
inline void Drawing::toPoints() {
    sampleLegacy();
    if (nodeCount >= 2)
        return;
    nodes[0] = {0, table.front(), 0, 0};
    nodes[1] = {1, table.back(), 0, 0};
    nodeCount = 2;
    while (nodeCount < drawNodeLimit) {
        double worst = .004;
        int found = -1;
        for (int k = 0; k + 1 < nodeCount; ++k) {
            const auto& a = nodes[size_t(k)];
            const auto& b = nodes[size_t(k + 1)];
            for (int i = int(a.x * drawResolution) + 1; i < int(b.x * drawResolution); ++i) {
                const double t = (double(i) / drawResolution - a.x) / (b.x - a.x);
                const double error = std::abs(table[size_t(i)] - (a.y + (b.y - a.y) * t));
                if (error > worst) {
                    worst = error;
                    found = i;
                }
            }
        }
        if (found < 0)
            break;
        const DrawNode p{float(found) / drawResolution, table[size_t(found)], 0, 0};
        int k = nodeCount;
        while (k > 0 && nodes[size_t(k - 1)].x > p.x) {
            nodes[size_t(k)] = nodes[size_t(k - 1)];
            --k;
        }
        nodes[size_t(k)] = p;
        ++nodeCount;
    }
    bake();
}
inline void Drawing::preset(int form) {
    for (int i = 0; i <= drawResolution; ++i) {
        const double t = double(i) / drawResolution;
        const double y = form == 0 ? .5 - .5 * std::cos(6.283185307179586 * t)
                         : form == 1 ? t : form == 2 ? 1 - t
                         : form == 3 ? 1 - std::abs(2 * t - 1)
                         : form == 4 ? t * t * (3 - 2 * t) : std::floor(t * 8) / 8;
        table[size_t(i)] = float(std::clamp(y, 0., 1.));
    }
    detailed = true;
    nodeCount = smoothPass = 0;
}
inline void Drawing::invert() {
    if (nodeCount > 1) {
        for (int i = 0; i < nodeCount; ++i)
            nodes[size_t(i)].y = 1 - nodes[size_t(i)].y;
        bake();
        return;
    }
    sampleLegacy();
    for (auto& y : table)
        y = 1 - y;
}
inline void Drawing::vary(float amount, uint32_t seed) {
    sampleLegacy();
    std::array<float, 9> offsets{};
    for (auto& y : offsets) {
        seed ^= seed << 13;
        seed ^= seed >> 17;
        seed ^= seed << 5;
        y = (float(seed / 4294967295.) * 2 - 1) * std::clamp(amount, 0.f, .2f);
    }
    offsets.back() = offsets.front();
    for (int i = 0; i <= drawResolution; ++i) {
        const double t = double(i) / drawResolution * 8;
        const int k = std::min(7, int(t));
        const double f = (t - k) * (t - k) * (3 - 2 * (t - k));
        table[size_t(i)] = float(std::clamp(table[size_t(i)] + offsets[size_t(k)] +
                                   (offsets[size_t(k + 1)] - offsets[size_t(k)]) * f, 0., 1.));
    }
    nodeCount = smoothPass = 0;
}
inline void Drawing::join() {
    sampleLegacy();
    const float centre = (table.front() + table.back()) * .5f;
    const float a = table.front(), b = table.back();
    constexpr int width = drawResolution / 16;
    for (int i = 0; i <= width; ++i) {
        const float weight = 1 - float(i) / width;
        table[size_t(i)] += (centre - a) * weight * weight;
        table[size_t(drawResolution - i)] += (centre - b) * weight * weight;
    }
    nodeCount = smoothPass = 0;
}
inline void Drawing::transform(float amplitude, float phase) {
    sampleLegacy();
    const auto source = table;
    for (int i = 0; i <= drawResolution; ++i) {
        double x = double(i) / drawResolution + phase;
        x -= std::floor(x);
        const double p = x * drawResolution;
        const int n = std::min(drawResolution - 1, int(p));
        const double y = source[size_t(n)] + (source[size_t(n + 1)] - source[size_t(n)]) * (p - n);
        table[size_t(i)] = float(std::clamp(.5 + (y - .5) * amplitude, 0., 1.));
    }
    nodeCount = smoothPass = 0;
}
// Historique uniquement utilise par l'interface, jamais par la lecture audio.
struct DrawHistory {
    Drawing current, initial, saved;
    std::vector<Drawing> past, future;
    bool bound = false;
    void bind(const Drawing& drawing) {
        if (bound && drawing == saved)
            return;
        current = initial = saved = drawing;
        past.clear();
        future.clear();
        bound = true;
    }
    void remember() {
        if (past.size() == 32)
            past.erase(past.begin());
        past.push_back(current);
        future.clear();
    }
    bool undo() {
        if (past.empty() || current.locked)
            return false;
        future.push_back(current);
        current = past.back();
        past.pop_back();
        return true;
    }
    bool redo() {
        if (future.empty() || current.locked)
            return false;
        past.push_back(current);
        current = future.back();
        future.pop_back();
        return true;
    }
};
} // namespace anks::performance
