#pragma once
#include "RackTypes.h"
#include <array>
#include <cmath>
namespace anks {
struct ParameterTarget {
    double* value = nullptr;
    int* integer = nullptr;
    const RackField* field = nullptr;
    double get() const { return value ? *value : integer ? *integer : 0; }
    void set(double v) {
        if (value)
            *value = v;
        else if (integer)
            *integer = int(std::lround(v));
    }
};
inline std::array<ParameterTarget, 8> mainTargets(RackParameters& p) {
    using D = ParameterTarget;
    using I = ParameterTarget;
    if (p.type == Module::Filter && p.filterMode == 4)
        return {D{&p.eqGain[0], nullptr, &rackFields[28]}, D{&p.eqGain[1], nullptr, &rackFields[31]},
                D{&p.eqGain[2], nullptr, &rackFields[34]}, D{&p.eqGain[3], nullptr, &rackFields[37]},
                D{&p.eqShift, nullptr, &rackFields[85]},   D{&p.eqWidth, nullptr, &rackFields[86]},
                D{&p.mix, nullptr, &rackFields[1]},        D{&p.level, nullptr, &rackFields[2]}};
    if (p.type == Module::Fm && (!p.inputConnected || !p.modernDsp))
        return {D{&p.genRatio, nullptr, &rackFields[104]},    D{&p.genIndex, nullptr, &rackFields[105]},
                D{&p.genFeedback, nullptr, &rackFields[106]}, D{&p.genTune, nullptr, &rackFields[103]},
                D{&p.genDecay, nullptr, &rackFields[107]},    D{&p.genSustain, nullptr, &rackFields[108]},
                D{&p.mix, nullptr, &rackFields[1]},           D{&p.level, nullptr, &rackFields[2]}};
    if (p.type == Module::Granular && p.grainMode == 0)
        return {D{&p.grainSize, nullptr, &rackFields[41]}, D{&p.density, nullptr, &rackFields[42]},
                D{&p.position, nullptr, &rackFields[43]},  D{&p.scatter, nullptr, &rackFields[44]},
                D{&p.pitch, nullptr, &rackFields[45]},     D{&p.grainSoftness, nullptr, &rackFields[90]},
                D{&p.mix, nullptr, &rackFields[1]},        D{&p.level, nullptr, &rackFields[2]}};
    switch (p.type) {
        case Module::Resonator:
            return {D{&p.body[0].decay, nullptr, &rackFields[5]},
                    D{&p.body[0].brightness, nullptr, &rackFields[6]},
                    D{&p.body[0].position, nullptr, &rackFields[7]},
                    D{&p.body[0].detune, nullptr, &rackFields[8]},
                    D{&p.body[0].level, nullptr, &rackFields[9]},
                    D{&p.balance, nullptr, &rackFields[3]},
                    D{&p.mix, nullptr, &rackFields[1]},
                    D{&p.level, nullptr, &rackFields[2]}};
        case Module::Filter:
            return {D{&p.cutoff, nullptr, &rackFields[20]},      D{&p.q, nullptr, &rackFields[21]},
                    D{&p.lfoRate, nullptr, &rackFields[22]},     D{&p.lfoDepth, nullptr, &rackFields[23]},
                    D{&p.filterMorph, nullptr, &rackFields[83]}, D{&p.filterFollow, nullptr, &rackFields[84]},
                    D{&p.mix, nullptr, &rackFields[1]},          D{&p.level, nullptr, &rackFields[2]}};
        case Module::Saturation:
            return {D{&p.drive, nullptr, &rackFields[39]},     D{&p.distoBias, nullptr, &rackFields[87]},
                    D{&p.distoAsym, nullptr, &rackFields[88]}, D{&p.inputHighpass, nullptr, &rackFields[89]},
                    D{&p.tone, nullptr, &rackFields[40]},      {},
                    D{&p.mix, nullptr, &rackFields[1]},        D{&p.level, nullptr, &rackFields[2]}};
        case Module::Granular:
            return {D{&p.grainSize, nullptr, &rackFields[41]}, D{&p.density, nullptr, &rackFields[42]},
                    D{&p.position, nullptr, &rackFields[43]},  D{&p.scatter, nullptr, &rackFields[44]},
                    D{&p.pitch, nullptr, &rackFields[45]},     D{&p.grainWidth, nullptr, &rackFields[136]},
                    D{&p.mix, nullptr, &rackFields[1]},        D{&p.level, nullptr, &rackFields[2]}};
        case Module::Delay:
            return {D{&p.time, nullptr, &rackFields[46]},
                    D{&p.feedback, nullptr, &rackFields[47]},
                    D{&p.tone, nullptr, &rackFields[40]},
                    D{&p.inputHighpass, nullptr, &rackFields[89]},
                    D{&p.delaySaturation, nullptr, &rackFields[92]},
                    D{&p.delaySpread, nullptr, &rackFields[91]},
                    D{&p.mix, nullptr, &rackFields[1]},
                    D{&p.level, nullptr, &rackFields[2]}};
        case Module::Chorus:
            return {D{&p.rate, nullptr, &rackFields[48]},
                    D{&p.depth, nullptr, &rackFields[49]},
                    D{&p.chorusDelay, nullptr, &rackFields[93]},
                    D{&p.chorusWidth, nullptr, &rackFields[94]},
                    D{&p.chorusBalance, nullptr, &rackFields[95]},
                    D{&p.chorusFeedback, nullptr, &rackFields[96]},
                    D{&p.mix, nullptr, &rackFields[1]},
                    D{&p.level, nullptr, &rackFields[2]}};
        case Module::FrequencyShifter:
            return {
                D{&p.shiftHz, nullptr, &rackFields[51]},    D{&p.fineHz, nullptr, &rackFields[74]},
                D{&p.motionRate, nullptr, &rackFields[76]}, D{&p.motionDepth, nullptr, &rackFields[77]},
                D{&p.color, nullptr, &rackFields[75]},      D{&p.shiftFeedback, nullptr, &rackFields[102]},
                D{&p.mix, nullptr, &rackFields[1]},         D{&p.level, nullptr, &rackFields[2]}};
        case Module::SpectralFreeze:
            return {D{&p.freezeAttack, nullptr, &rackFields[99]},
                    D{&p.freezeRelease, nullptr, &rackFields[100]},
                    D{&p.freezeHighpass, nullptr, &rackFields[101]},
                    D{&p.color, nullptr, &rackFields[75]},
                    {},
                    {},
                    D{&p.mix, nullptr, &rackFields[1]},
                    D{&p.level, nullptr, &rackFields[2]}};
        case Module::SemiModular:
            return {D{&p.smCutoff, nullptr, &rackFields[53]},  D{&p.smResonance, nullptr, &rackFields[54]},
                    D{&p.smDrive, nullptr, &rackFields[55]},   D{&p.smAttack, nullptr, &rackFields[57]},
                    D{&p.smRelease, nullptr, &rackFields[60]}, D{&p.smAmount[0], nullptr, &rackFields[66]},
                    D{&p.mix, nullptr, &rackFields[1]},        D{&p.level, nullptr, &rackFields[2]}};
        case Module::RingMod:
            return {D{&p.fxFrequency, nullptr, &rackFields[70]}, D{&p.fineHz, nullptr, &rackFields[74]},
                    I{nullptr, &p.ringShape, &rackFields[78]},   D{&p.ringOffset, nullptr, &rackFields[79]},
                    D{&p.motionRate, nullptr, &rackFields[76]},  D{&p.motionDepth, nullptr, &rackFields[77]},
                    D{&p.mix, nullptr, &rackFields[1]},          D{&p.level, nullptr, &rackFields[2]}};
        case Module::BitCrusher:
            return {D{&p.fxBits, nullptr, &rackFields[72]},      D{&p.fxHold, nullptr, &rackFields[73]},
                    D{&p.crushJitter, nullptr, &rackFields[80]}, D{&p.crushDither, nullptr, &rackFields[81]},
                    D{&p.crushDrive, nullptr, &rackFields[82]},  D{&p.color, nullptr, &rackFields[75]},
                    D{&p.mix, nullptr, &rackFields[1]},          D{&p.level, nullptr, &rackFields[2]}};
        case Module::Phaser:
            return {
                D{&p.fxFrequency, nullptr, &rackFields[70]},  D{&p.rate, nullptr, &rackFields[48]},
                D{&p.depth, nullptr, &rackFields[49]},        D{&p.fxFeedback, nullptr, &rackFields[71]},
                D{&p.phaserSpread, nullptr, &rackFields[97]}, D{&p.phaserStereo, nullptr, &rackFields[98]},
                D{&p.mix, nullptr, &rackFields[1]},           D{&p.level, nullptr, &rackFields[2]}};
        case Module::Comb:
            return {D{&p.fxFrequency, nullptr, &rackFields[70]}, D{&p.fineHz, nullptr, &rackFields[74]},
                    D{&p.fxFeedback, nullptr, &rackFields[71]},  D{&p.color, nullptr, &rackFields[75]},
                    D{&p.motionRate, nullptr, &rackFields[76]},  D{&p.motionDepth, nullptr, &rackFields[77]},
                    D{&p.mix, nullptr, &rackFields[1]},          D{&p.level, nullptr, &rackFields[2]}};
        case Module::Fm:
            return {
                D{&p.genIndex, nullptr, &rackFields[105]},    D{&p.fmInputGain, nullptr, &rackFields[141]},
                D{&p.fmInputTone, nullptr, &rackFields[142]}, D{&p.genTune, nullptr, &rackFields[103]},
                D{&p.genDecay, nullptr, &rackFields[107]},    D{&p.genSustain, nullptr, &rackFields[108]},
                D{&p.mix, nullptr, &rackFields[1]},           D{&p.level, nullptr, &rackFields[2]}};
        case Module::Wavetable:
            return {D{&p.wtPosition, nullptr, &rackFields[109]}, D{&p.genTune, nullptr, &rackFields[103]},
                    D{&p.genIndex, nullptr, &rackFields[105]},   D{&p.wtRate, nullptr, &rackFields[110]},
                    D{&p.wtDepth, nullptr, &rackFields[111]},    D{&p.wtColor, nullptr, &rackFields[112]},
                    D{&p.mix, nullptr, &rackFields[1]},          D{&p.level, nullptr, &rackFields[2]}};
        case Module::SurgeWaveshaper:
            return {I{nullptr, &p.sgShape, &rackFields[120]}, D{&p.sgDrive, nullptr, &rackFields[119]},
                    D{&p.sgBias, nullptr, &rackFields[121]},  D{&p.sgAsym, nullptr, &rackFields[122]},
                    D{&p.sgLow, nullptr, &rackFields[117]},   D{&p.sgHigh, nullptr, &rackFields[118]},
                    D{&p.mix, nullptr, &rackFields[1]},       D{&p.level, nullptr, &rackFields[2]}};
        case Module::SurgeTreemonster:
            return {D{&p.sgThreshold, nullptr, &rackFields[113]}, D{&p.sgSpeed, nullptr, &rackFields[114]},
                    D{&p.sgPitch, nullptr, &rackFields[115]},     D{&p.sgRing, nullptr, &rackFields[116]},
                    D{&p.sgLow, nullptr, &rackFields[117]},       D{&p.sgHigh, nullptr, &rackFields[118]},
                    D{&p.mix, nullptr, &rackFields[1]},           D{&p.level, nullptr, &rackFields[2]}};
        case Module::SurgeRotary:
            return {D{&p.sgRate, nullptr, &rackFields[123]},    D{&p.sgRotor, nullptr, &rackFields[124]},
                    D{&p.sgDoppler, nullptr, &rackFields[125]}, D{&p.sgTremolo, nullptr, &rackFields[126]},
                    D{&p.sgDrive, nullptr, &rackFields[119]},   D{&p.sgWidth, nullptr, &rackFields[127]},
                    D{&p.mix, nullptr, &rackFields[1]},         D{&p.level, nullptr, &rackFields[2]}};
        case Module::SurgeCombulator:
            return {D{&p.sgFrequency, nullptr, &rackFields[128]}, D{&p.sgOffset2, nullptr, &rackFields[129]},
                    D{&p.sgOffset3, nullptr, &rackFields[130]},   D{&p.sgFeedback, nullptr, &rackFields[131]},
                    D{&p.sgNoise, nullptr, &rackFields[132]},     D{&p.sgSpread, nullptr, &rackFields[133]},
                    D{&p.mix, nullptr, &rackFields[1]},           D{&p.level, nullptr, &rackFields[2]}};
        case Module::LowPassGate:
            return {D{&p.light[lg_attack], nullptr, &lightFields[lg_attack]},
                    D{&p.light[lg_decay], nullptr, &lightFields[lg_decay]},
                    D{&p.light[lg_tone], nullptr, &lightFields[lg_tone]},
                    D{&p.light[lg_couple], nullptr, &lightFields[lg_couple]},
                    D{&p.light[lg_drive], nullptr, &lightFields[lg_drive]},
                    D{&p.light[lg_bleed], nullptr, &lightFields[lg_bleed]},
                    D{&p.mix, nullptr, &rackFields[1]},
                    D{&p.level, nullptr, &rackFields[2]}};
        case Module::SlewTexture:
            return {D{&p.light[sl_rise], nullptr, &lightFields[sl_rise]},
                    D{&p.light[sl_fall], nullptr, &lightFields[sl_fall]},
                    D{&p.light[sl_focus], nullptr, &lightFields[sl_focus]},
                    D{&p.light[sl_asym], nullptr, &lightFields[sl_asym]},
                    D{&p.light[sl_follow], nullptr, &lightFields[sl_follow]},
                    D{&p.light[sl_color], nullptr, &lightFields[sl_color]},
                    D{&p.mix, nullptr, &rackFields[1]},
                    D{&p.level, nullptr, &rackFields[2]}};
        case Module::PowerMemory:
            return {D{&p.light[ps_drive], nullptr, &lightFields[ps_drive]},
                    D{&p.light[ps_sag], nullptr, &lightFields[ps_sag]},
                    D{&p.light[ps_attack], nullptr, &lightFields[ps_attack]},
                    D{&p.light[ps_recover], nullptr, &lightFields[ps_recover]},
                    D{&p.light[ps_color], nullptr, &lightFields[ps_color]},
                    D{&p.light[ps_bias], nullptr, &lightFields[ps_bias]},
                    D{&p.mix, nullptr, &rackFields[1]},
                    D{&p.level, nullptr, &rackFields[2]}};
        case Module::FxRack:
            return {D{&p.fx.value[0][0], nullptr, &fxFields[0]}, D{&p.fx.value[0][1], nullptr, &fxFields[1]},
                    D{&p.fx.value[0][2], nullptr, &fxFields[2]}, D{&p.fx.value[0][3], nullptr, &fxFields[3]},
                    D{&p.fx.value[1][0], nullptr, &fxFields[5]}, D{&p.fx.value[1][1], nullptr, &fxFields[6]},
                    D{&p.fx.value[1][2], nullptr, &fxFields[7]}, D{&p.fx.value[1][3], nullptr, &fxFields[8]}};
        case Module::EnvelopeFollower:
            return {D{&p.light[ef_sensitivity], nullptr, &lightFields[ef_sensitivity]},
                    D{&p.light[ef_attack], nullptr, &lightFields[ef_attack]},
                    D{&p.light[ef_release], nullptr, &lightFields[ef_release]},
                    D{&p.light[ef_curve], nullptr, &lightFields[ef_curve]},
                    D{&p.light[ef_amount], nullptr, &lightFields[ef_amount]},
                    D{&p.light[ef_smooth], nullptr, &lightFields[ef_smooth]},
                    D{&p.mix, nullptr, &rackFields[1]},
                    D{&p.light[ef_offset], nullptr, &lightFields[ef_offset]}};
        case Module::Drift:
            return {D{&p.life[dr_amount], nullptr, &lifeFields[dr_amount]},
                    D{&p.life[dr_speed], nullptr, &lifeFields[dr_speed]},
                    D{&p.life[dr_pitch], nullptr, &lifeFields[dr_pitch]},
                    D{&p.life[dr_modules], nullptr, &lifeFields[dr_modules]},
                    D{&p.life[dr_start], nullptr, &lifeFields[dr_start]},
                    D{&p.life[dr_spread], nullptr, &lifeFields[dr_spread]},
                    {},
                    {}};
        case Module::Tape:
            return {D{&p.life[tp_push], nullptr, &lifeFields[tp_push]},
                    D{&p.life[tp_warmth], nullptr, &lifeFields[tp_warmth]},
                    D{&p.life[tp_wow], nullptr, &lifeFields[tp_wow]},
                    D{&p.life[tp_flutter], nullptr, &lifeFields[tp_flutter]},
                    D{&p.life[tp_hiss], nullptr, &lifeFields[tp_hiss]},
                    D{&p.life[tp_worn], nullptr, &lifeFields[tp_worn]},
                    D{&p.mix, nullptr, &rackFields[1]},
                    D{&p.level, nullptr, &rackFields[2]}};
        case Module::Kick:
            return {D{&p.life[kk_tune], nullptr, &lifeFields[kk_tune]},
                    D{&p.life[kk_sweep], nullptr, &lifeFields[kk_sweep]},
                    D{&p.life[kk_time], nullptr, &lifeFields[kk_time]},
                    D{&p.life[kk_curve], nullptr, &lifeFields[kk_curve]},
                    D{&p.life[kk_decay], nullptr, &lifeFields[kk_decay]},
                    D{&p.life[kk_click], nullptr, &lifeFields[kk_click]},
                    D{&p.mix, nullptr, &rackFields[1]},
                    D{&p.level, nullptr, &rackFields[2]}};
        default:
            return {};
    }
}
// Modulations are local copies of DSP settings. Stored/automated host values stay intact.
inline void applyFollower(RackParameters& destination, const RackParameters& source, double envelope) {
    if (source.type != Module::EnvelopeFollower || !source.on)
        return;
    auto targets = mainTargets(destination);
    const int indices[] = {ef_target, ef_target2, ef_target3, ef_target4},
              amounts[] = {ef_amount, ef_amount2, ef_amount3, ef_amount4};
    for (int n = 0; n < 4; ++n) {
        int i = int(source.light[indices[n]]);
        if (i < 0 || i > 7 || source.light[amounts[n]] == 0 || envelope == 0 || source.mix == 0)
            continue;
        auto& t = targets[size_t(i)];
        if (!t.field)
            continue;
        const auto& f = *t.field;
        double base = std::clamp((t.get() - f.min) / (f.max - f.min), 0., 1.);
        double normalized = std::pow(base, f.skew);
        normalized = std::clamp(
            normalized + source.light[amounts[n]] * std::clamp(envelope, 0., 1.) * source.mix, 0., 1.);
        double v = f.min + (f.max - f.min) * std::pow(normalized, 1. / f.skew);
        if (f.step > 0)
            v = f.min + f.step * std::round((v - f.min) / f.step);
        t.set(std::clamp(v, double(f.min), double(f.max)));
    }
}
} // namespace anks
