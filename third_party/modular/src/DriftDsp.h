#pragma once
#include "ChassisSchema.h"
#include "ModulationTargets.h"
#include "RackTypes.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
namespace anks {
// DERIVE (1.12) : la vie interne du moteur.
// Le module ne traite pas le son. Il fait flotter tres legerement la hauteur de la note
// et les reglages continus de tous les autres modules, chacun avec son propre hasard.
// Tout est calcule a partir du temps (aucune memoire, aucune allocation) :
// la meme seconde donne toujours la meme valeur, donc pas de saut entre deux blocs.
namespace drift {
inline uint32_t scramble(uint32_t x) {
    x ^= x >> 16;
    x *= 0x7feb352du;
    x ^= x >> 15;
    x *= 0x846ca68bu;
    x ^= x >> 16;
    return x;
}
// Valeur au hasard entre -1 et 1, toujours la meme pour une graine et un numero donnes.
inline double unit(uint32_t seed, int64_t i) {
    const auto low = uint32_t(uint64_t(i));
    const auto high = uint32_t(uint64_t(i) >> 32);
    const uint32_t h = scramble(seed ^ scramble(low + 0x9e3779b9u) ^ scramble(high * 0x85ebca6bu + 7));
    return double(h) / 2147483647.5 - 1;
}
// « Cible » : une hauteur tiree au hasard, glissement doux vers elle, puis nouvelle cible.
inline double glide(uint32_t seed, double x) {
    const double f = std::floor(x);
    const auto i = int64_t(f);
    double t = x - f;
    t = t * t * (3 - 2 * t);
    const double a = unit(seed, i);
    const double b = unit(seed, i + 1);
    return a + (b - a) * t;
}
// « Lent » : triangle tres lent, comme une temperature qui monte et descend.
inline double slow(uint32_t seed, double x) {
    double u = x * .25 + (unit(seed, -7) + 1) * .5;
    u -= std::floor(u);
    return 1 - 4 * std::abs(u - .5);
}
// « Retour » : hasard doux qui s'ecarte mais revient toujours vers le centre.
inline double wander(uint32_t seed, double x) {
    const double a = glide(seed, x);
    const double b = glide(seed ^ 0x51ed27u, x * 2.03 + .37);
    const double c = glide(seed ^ 0x2c1b3c6du, x * 4.11 + .71);
    return std::clamp(.6 * a + .3 * b + .1 * c, -1., 1.);
}
inline double shape(int character, uint32_t seed, double x) {
    if (character == 0)
        return slow(seed, x);
    if (character == 1)
        return glide(seed, x);
    return wander(seed, x);
}
} // namespace drift
// Graines et horloges d'une voix.
struct DriftState {
    uint32_t voiceSeed = 1, sharedSeed = 0x5eed1234u;
    double voiceOffset = 0;
    uint64_t startClock = 0;
};
inline DriftState driftSeed(uint64_t serial, int note, int channel, uint64_t clock) {
    DriftState s;
    s.voiceSeed =
        drift::scramble(uint32_t(serial) * 2654435761u ^ uint32_t(note) * 40503u ^ uint32_t(channel));
    // Chaque voix demarre deja ailleurs dans son mouvement, jamais a zero.
    s.voiceOffset = (drift::unit(s.voiceSeed, 5) + 1) * 500;
    s.startClock = clock;
    return s;
}
// Ecart maximal des reglages des modules (part de la course du potard) a Quantite = Modules = 1.
inline constexpr double driftModuleScale = .03;
// Un mouvement entre -1 et 1. « Ecart entre voix » melange un mouvement commun a toutes les voix
// et un mouvement propre a la voix.
inline double driftValue(const LifeParameters& l, const DriftState& s, int stream, double voiceTime,
                         double globalTime) {
    const uint32_t key = drift::scramble(uint32_t(stream) * 0x9e3779b1u + 17u);
    const double spread = .75 + .25 * (drift::unit(key, 3) + 1);
    const double period = std::max(.05, l[dr_speed]) * spread;
    const int character = std::clamp(int(std::lround(l[dr_character])), 0, 2);
    const double own = drift::shape(character, s.voiceSeed ^ key, voiceTime / period);
    const double shared = drift::shape(character, s.sharedSeed ^ key, globalTime / period);
    const double w = std::clamp(l[dr_spread], 0., 1.);
    const double norm = std::sqrt(w * w + (1 - w) * (1 - w));
    return std::clamp((w * own + (1 - w) * shared) / norm, -1., 1.);
}
// Derive de hauteur de la note, en demi-tons.
inline double driftSemitones(const LifeParameters& l, const DriftState& s, double voiceTime,
                             double globalTime) {
    const double cents = std::clamp(l[dr_amount], 0., 1.) * std::max(0., l[dr_pitch]);
    if (cents <= 0)
        return 0;
    return cents * driftValue(l, s, 0, voiceTime, globalTime) / 100;
}
// Point de depart de l'onde (0 = toujours au meme endroit, 1 = n'importe ou).
inline double driftStartPhase(const LifeParameters& l, const DriftState& s) {
    return std::clamp(l[dr_start], 0., 1.) * (drift::unit(s.voiceSeed, 99) + 1) * .5;
}
// Poids d'un reglage : 0 = ne bouge jamais (reglages en crans), moins pour les reglages sensibles.
inline double driftWeight(const RackField& f) {
    if (f.step >= 1 && (f.max - f.min) / f.step <= 64)
        return 0;
    auto has = [&](const char* key) {
        return std::strstr(f.id, key) != nullptr;
    };
    if (has("tune") || has("pitch") || has("shift_hz") || has("offset"))
        return .05;
    if (has("feedback") || has("resonance") || std::strcmp(f.id, "q") == 0 || has("decay") ||
        has("threshold") || has("level"))
        return .3;
    return 1;
}
inline bool driftMoves(int type) {
    return type != Module::Empty && type != Module::Drift && type != Module::EnvelopeFollower &&
           !isControl(type);
}
// Ecarts des 8 reglages principaux d'un module (part de la course, avant le poids du reglage).
using DriftOffsets = std::array<double, 8>;
inline void driftOffsets(DriftOffsets& out, int slot, const LifeParameters& l, const DriftState& s,
                         double voiceTime, double globalTime) {
    const double depth =
        std::clamp(l[dr_amount], 0., 1.) * std::clamp(l[dr_modules], 0., 1.) * driftModuleScale;
    for (int n = 0; n < 8; ++n)
        out[size_t(n)] =
            depth <= 0 || n == 6 ? 0. : depth * driftValue(l, s, 1 + slot * 8 + n, voiceTime, globalTime);
}
// Fait flotter les reglages principaux d'un module (copie locale : les reglages enregistres ne bougent pas).
// Un reglage pose a zero (au minimum) reste eteint : la derive n'allume rien. Mix ne bouge pas.
inline void applyDrift(RackParameters& m, const DriftOffsets& offsets) {
    if (!m.on || !driftMoves(m.type))
        return;
    auto targets = mainTargets(m);
    for (int n = 0; n < 8; ++n) {
        auto& t = targets[size_t(n)];
        if (!t.field || offsets[size_t(n)] == 0)
            continue;
        const auto& f = *t.field;
        const double weight = driftWeight(f);
        if (weight <= 0)
            continue;
        const double linear = std::clamp((t.get() - f.min) / (f.max - f.min), 0., 1.);
        if (linear <= 0)
            continue;
        const double base = std::pow(linear, f.skew);
        const double moved = std::clamp(base + weight * offsets[size_t(n)], 0., 1.);
        t.set(f.min + (f.max - f.min) * std::pow(moved, 1. / f.skew));
    }
}
inline void applyDrift(RackParameters& m, int slot, const LifeParameters& l, const DriftState& s,
                       double voiceTime, double globalTime) {
    DriftOffsets offsets{};
    driftOffsets(offsets, slot, l, s, voiceTime, globalTime);
    applyDrift(m, offsets);
}
// 1.15.0 : la vie du rack sort du rack. Ses 7 reglages vivent dans le chassis (lr_), dans le meme ordre
// que les reglages dr_ de la DERIVE : le calcul ne change pas.
inline LifeParameters chassisLife(const std::array<double, chassisFieldCount>& c) {
    LifeParameters l;
    for (int i = 0; i < 7; ++i)
        l[dr_amount + i] = c[size_t(lr_amount + i)];
    return l;
}
inline bool lifeSwitch(const std::array<double, chassisFieldCount>& c) {
    return c[life_on] > .5;
}
// Vie de la source : chaque oscillateur (0 = A, 1 = B, 2 = sous-oscillateur) derive a sa facon,
// en centiemes de demi-ton, avec un hasard qui revient toujours vers le centre.
inline double sourceDriftCents(const std::array<double, chassisFieldCount>& c, const DriftState& s, int osc,
                               double voiceTime) {
    const double depth = std::max(0., c[ls_drift]);
    if (depth <= 0)
        return 0;
    const uint32_t seed = s.voiceSeed ^ drift::scramble(uint32_t(osc) * 0x27d4eb2du + 0x100u);
    return depth * drift::wander(seed, voiceTime / std::max(.5, c[ls_speed]));
}
// Une valeur au hasard propre a la note (-1..1), pour la phase de depart et les variations.
inline double noteChance(const DriftState& s, int key) {
    return drift::unit(s.voiceSeed, 200 + key);
}
} // namespace anks
