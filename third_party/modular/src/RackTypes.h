#pragma once
#include <array>
#include "LightSchema.h"
#include "FxSchema.h"
#include "LifeSchema.h"
#include <algorithm>
#include <vector>
namespace anks {
struct Stereo {
    double left = 0, right = 0;
    double mono() const { return (left + right) * .5; }
};

enum class ModuleType : int {
    Empty,
    Resonator,
    Filter,
    Saturation,
    Granular,
    Delay,
    Chorus,
    FrequencyShifter,
    SpectralFreeze,
    SemiModular,
    RingMod,
    BitCrusher,
    Phaser,
    Comb,
    Fm,
    Wavetable,
    SurgeWaveshaper,
    SurgeTreemonster,
    SurgeRotary,
    SurgeCombulator,
    LowPassGate,
    SlewTexture,
    PowerMemory,
    EnvelopeFollower,
    FxRack,
    Drift,
    Tape,
    Kick,
    Control1,
    Control2
};

// Module numbers, stored as int in RackParameters::type and in the plug-in parameters.
// Always compare with these names (Module::Granular), never with raw numbers:
// the numbers follow the order of ModuleType above.
namespace Module {
inline constexpr int Empty = int(ModuleType::Empty);
inline constexpr int Resonator = int(ModuleType::Resonator);
inline constexpr int Filter = int(ModuleType::Filter);
inline constexpr int Saturation = int(ModuleType::Saturation);
inline constexpr int Granular = int(ModuleType::Granular);
inline constexpr int Delay = int(ModuleType::Delay);
inline constexpr int Chorus = int(ModuleType::Chorus);
inline constexpr int FrequencyShifter = int(ModuleType::FrequencyShifter);
inline constexpr int SpectralFreeze = int(ModuleType::SpectralFreeze);
inline constexpr int SemiModular = int(ModuleType::SemiModular);
inline constexpr int RingMod = int(ModuleType::RingMod);
inline constexpr int BitCrusher = int(ModuleType::BitCrusher);
inline constexpr int Phaser = int(ModuleType::Phaser);
inline constexpr int Comb = int(ModuleType::Comb);
inline constexpr int Fm = int(ModuleType::Fm);
inline constexpr int Wavetable = int(ModuleType::Wavetable);
inline constexpr int SurgeWaveshaper = int(ModuleType::SurgeWaveshaper);
inline constexpr int SurgeTreemonster = int(ModuleType::SurgeTreemonster);
inline constexpr int SurgeRotary = int(ModuleType::SurgeRotary);
inline constexpr int SurgeCombulator = int(ModuleType::SurgeCombulator);
inline constexpr int LowPassGate = int(ModuleType::LowPassGate);
inline constexpr int SlewTexture = int(ModuleType::SlewTexture);
inline constexpr int PowerMemory = int(ModuleType::PowerMemory);
inline constexpr int EnvelopeFollower = int(ModuleType::EnvelopeFollower);
inline constexpr int FxRack = int(ModuleType::FxRack);
inline constexpr int Drift = int(ModuleType::Drift);
inline constexpr int Tape = int(ModuleType::Tape);
inline constexpr int Kick = int(ModuleType::Kick);
inline constexpr int Control1 = int(ModuleType::Control1);
inline constexpr int Control2 = int(ModuleType::Control2);
// Dernier type de module (a mettre a jour quand un module est ajoute en fin de liste).
inline constexpr int Last = Control2;
} // namespace Module
static_assert(Module::Drift == lifeDriftGroup && Module::Tape == lifeTapeGroup &&
              Module::Kick == lifeKickGroup);
static_assert(Module::Control1 == lifeControl1Group && Module::Control2 == lifeControl2Group);
struct RackBody {
    double decay = 1.5, brightness = .8, position = .2, detune = 0, level = 0;
    bool on = true, odd = false;
};
struct RackParameters {
    LightParameters light;
    FxSettings fx;
    LifeParameters life;
    bool modernDsp = false, grainReverse = false, grainFreeze = false;
    int grainMode = 0, grainWindow = 0;
    double grainWidth = .6, grainScan = 1, fmInputGain = 0, fmInputTone = 18000;

    double sgThreshold = -60, sgSpeed = .5, sgPitch = 0, sgRing = 1, sgLow = 40, sgHigh = 12000, sgDrive = 0,
           sgBias = 0, sgAsym = 0, sgRate = .7, sgRotor = .6, sgDoppler = .5, sgTremolo = .3, sgWidth = 1,
           sgFrequency = 110, sgOffset2 = 7, sgOffset3 = 12, sgFeedback = .5, sgNoise = 0, sgSpread = .7;
    int sgShape = 0;
    bool inputConnected = true;
    double genTune = 0, genRatio = 2, genIndex = 2, genFeedback = 0, genDecay = .6, genSustain = .5,
           wtPosition = 0, wtRate = .3, wtDepth = 0, wtColor = 12000;
    double shiftFeedback = 0, fineHz = 0, color = 18000, motionRate = .5, motionDepth = 0, ringOffset = 0,
           crushJitter = 0, crushDither = 0, crushDrive = 0;
    int ringShape = 0;
    double filterMorph = 0, filterFollow = 0, eqShift = 0, eqWidth = 1, distoBias = 0, distoAsym = 0,
           inputHighpass = 20, grainSoftness = 1;
    double delaySpread = 0, delaySaturation = 1, chorusDelay = .014, chorusWidth = 1, chorusBalance = 0,
           chorusFeedback = 0, phaserSpread = 0, phaserStereo = 0, freezeAttack = 0, freezeRelease = 0,
           freezeHighpass = 20;
    double fxFrequency = 220, fxFeedback = .3, fxBits = 10, fxHold = 4;
    int type = 0, filterMode = 0, lfoShape = 0, distoMode = 0;
    bool on = true, lfoSync = false;
    double mix = .8, balance = .5, cutoff = 6000, q = .707, drive = 6, tone = 6000, level = 0;
    double time = .25, feedback = .3, rate = .5, depth = .3;
    double grainSize = .08, density = 20, position = .3, scatter = .1, pitch = 0;
    double lfoRate = .5, lfoDepth = 0, lfoBeats = 4;
    double shiftHz = 30;
    bool freezeHold = false;
    double smCutoff = 2400, smResonance = .25, smDrive = 0, smAttack = .01, smDecay = .3, smSustain = .7,
           smRelease = .5, smLfoRate = .5;
    bool smHighpass = false, smDrone = false, smLfoShape = false;
    std::array<int, 2> smSource{{2, 1}}, smDestination{{0, 0}};
    std::array<double, 2> smAmount{{.4, .1}};
    std::array<RackBody, 2> body{};
    std::array<double, 4> eqFrequency{{150, 650, 2500, 8000}}, eqGain{}, eqQ{{.707, .707, .707, .707}};
};
// 1.13.0 : 10 emplacements, A a J (I et J ajoutes en fin).
inline constexpr size_t rackSlotCount = 10;
inline constexpr int rackOrderCount = 40320;
// First 720 indices are the unchanged six-slot orders, extended by G/H.
inline const std::vector<std::array<int, 8>>& rackOrders() {
    static const auto orders = [] {
        std::vector<std::array<int, 8>> o(rackOrderCount);
        std::array<int, 4> legacy{{0, 1, 2, 3}};
        size_t n = 0;
        do {
            o[n++] = {legacy[0], legacy[1], legacy[2], legacy[3], 4, 5, 6, 7};
        } while (std::next_permutation(legacy.begin(), legacy.end()));
        std::array<int, 6> a{{0, 1, 2, 3, 4, 5}};
        do {
            if (a[4] == 4 && a[5] == 5)
                continue;
            o[n++] = {a[0], a[1], a[2], a[3], a[4], a[5], 6, 7};
        } while (std::next_permutation(a.begin(), a.end()));
        std::array<int, 8> b{{0, 1, 2, 3, 4, 5, 6, 7}};
        do {
            if (b[6] == 6 && b[7] == 7)
                continue;
            o[n++] = b;
        } while (std::next_permutation(b.begin(), b.end()));
        return o;
    }();
    return orders;
}
inline bool isGenerator(int type) {
    return type == Module::Fm || type == Module::Wavetable;
}
// 1.14.0 : modules Controle 1 et 2. Ils ne touchent pas au son : le son du rack les traverse tel quel.
inline bool isControl(int type) {
    return type == Module::Control1 || type == Module::Control2;
}
// Modules qui fabriquent du son sans entree : generateurs et KICK (1.12.3).
inline bool makesSound(int type) {
    return isGenerator(type) || type == Module::Kick;
}
// Connectivity is structural: silence and a bypassed processor never invent a source.
struct RackConfig {
    bool enabled = false, clockRunning = true, customChain = false;
    int order = 0;
    // 1.13.0 : ordre des 10 emplacements ; sans customChain, l'ancien ordre a 8 suivi de I et J.
    std::array<int, rackSlotCount> chain{{0, 1, 2, 3, 4, 5, 6, 7, 8, 9}};
    double bpm = 120, ppq = 0;
    std::array<RackParameters, rackSlotCount> modules{};
};
// Ancien ordre a 8 emplacements (index de rackOrders), suivi de I et J.
inline std::array<int, rackSlotCount> legacyChain(int order) {
    const auto& o = rackOrders()[size_t(std::clamp(order, 0, rackOrderCount - 1))];
    return {{o[0], o[1], o[2], o[3], o[4], o[5], o[6], o[7], 8, 9}};
}
inline std::array<int, rackSlotCount> rackSequence(const RackConfig& r) {
    return r.customChain ? r.chain : legacyChain(r.order);
}
inline bool generatorHasInput(const RackConfig& r, int identity, bool external) {
    bool connected = external;
    for (int id : rackSequence(r)) {
        if (id == identity)
            return connected;
        const auto& p = r.modules[size_t(id)];
        if (p.on && makesSound(p.type))
            connected = true;
    }
    return connected;
}
} // namespace anks

// Short name for code outside namespace anks (plug-in, editor).
namespace Module = anks::Module;
