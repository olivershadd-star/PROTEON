#include "engine.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cctype>
namespace lab {
// SPDX-License-Identifier: AGPL-3.0-or-later
// TRIG — Elektron-style sequencer layer for the KICK engine.
// Included at the end of engine.cpp, inside namespace lab.

// ---------------------------------------------------------------- helpers
int trigConditionCount() {
    int count = TrigCondCycleFirst;
    for (int b = 2; b <= 8; ++b) count += b;
    return count;
}
bool trigConditionCycle(int code, int& a, int& b) {
    if (code < TrigCondCycleFirst) return false;
    int index = code - TrigCondCycleFirst;
    for (int length = 2; length <= 8; ++length) {
        if (index < length) {
            a = index + 1;
            b = length;
            return true;
        }
        index -= length;
    }
    return false;
}
int trigConditionFromCycle(int a, int b) {
    b = std::clamp(b, 2, 8);
    a = std::clamp(a, 1, b);
    int code = TrigCondCycleFirst;
    for (int length = 2; length < b; ++length) code += length;
    return code + a - 1;
}
std::string trigConditionName(int code) {
    static const char* names[] = {"—", "FILL", "!FILL", "PRE", "!PRE", "NEI", "!NEI", "1ST", "!1ST"};
    if (code >= 0 && code < TrigCondCycleFirst) return names[code];
    int a = 0, b = 0;
    if (trigConditionCycle(code, a, b)) return std::to_string(a) + ":" + std::to_string(b);
    return "—";
}
double trigLfoCycleSteps(int speed) {
    static const double steps[TrigLfoSpeeds] = {.5, 1, 2, 4, 8, 16, 32, 64, 128, 256};
    return steps[std::clamp(speed, 0, TrigLfoSpeeds - 1)];
}
const char* trigLfoSpeedName(int speed) {
    static const char* names[TrigLfoSpeeds] = {"1/2 pas", "1 pas",  "2 pas",  "4 pas",   "8 pas",
                                               "16 pas",  "32 pas", "64 pas", "128 pas", "256 pas"};
    return names[std::clamp(speed, 0, TrigLfoSpeeds - 1)];
}
const char* trigLfoWaveName(int wave) {
    static const char* names[LfoWaves] = {"SINUS", "TRIANGLE", "RAMPE +", "RAMPE −", "CARRÉ", "ALÉATOIRE"};
    return names[std::clamp(wave, 0, LfoWaves - 1)];
}
const char* trigLfoModeName(int mode) {
    static const char* names[LfoModes] = {"LIBRE", "TRIG", "UNE FOIS"};
    return names[std::clamp(mode, 0, LfoModes - 1)];
}
double trigSpeedFactor(int speed) {
    static const double factors[TrigSpeeds] = {2., 1., .5, .25, .125};
    return factors[std::clamp(speed, 0, TrigSpeeds - 1)];
}
const char* trigSpeedName(int speed) {
    static const char* names[TrigSpeeds] = {"2x", "1x", "1/2x", "1/4x", "1/8x"};
    return names[std::clamp(speed, 0, TrigSpeeds - 1)];
}

double trigParamBase(const PadEdit& edit, int param) {
    switch (param) {
    case TrigPitch: return std::clamp((edit.semitones + 24.) / 48., 0., 1.);
    case TrigStart: return edit.start;
    case TrigEnd: return edit.end;
    case TrigAttack: return edit.attack;
    case TrigDecay: return edit.decay;
    case TrigSustain: return edit.sustain;
    case TrigRelease: return edit.release;
    case TrigLevel: return std::clamp(edit.gain / 2., 0., 1.);
    case TrigPan: return std::clamp((edit.pan + 1.) / 2., 0., 1.);
    default: break;
    }
    if (param >= TrigFxFirst && param < TrigCcFirst) {
        const int slot = (param - TrigFxFirst) / 6, parameter = (param - TrigFxFirst) % 6;
        return edit.inserts[slot].parameters[parameter];
    }
    return 0;
}
void trigParamApply(PadEdit& edit, int param, double v) {
    v = std::clamp(v, 0., 1.);
    switch (param) {
    case TrigPitch: edit.semitones = std::round(v * 48. - 24.); return;
    case TrigStart:
        edit.start = std::min(v, .999);
        if (edit.end < edit.start + .001) edit.end = std::min(1., edit.start + .001);
        return;
    case TrigEnd: edit.end = std::max(v, edit.start + .001); return;
    case TrigAttack: edit.attack = v; return;
    case TrigDecay: edit.decay = v; return;
    case TrigSustain: edit.sustain = v; return;
    case TrigRelease: edit.release = v; return;
    case TrigLevel: edit.gain = v * 2.; return;
    case TrigPan: edit.pan = v * 2. - 1.; return;
    default: break;
    }
    if (param >= TrigFxFirst && param < TrigCcFirst) {
        const int slot = (param - TrigFxFirst) / 6, parameter = (param - TrigFxFirst) % 6;
        edit.inserts[slot].parameters[parameter] = v;
    }
}
std::string trigParamName(int param, const PadEdit* edit) {
    static const char* names[] = {"PITCH", "START", "END", "ATTACK", "DECAY", "SUSTAIN", "RELEASE", "LEVEL", "PAN"};
    if (param >= 0 && param < TrigFxFirst) return names[param];
    if (param >= TrigFxFirst && param < TrigCcFirst) {
        const int slot = (param - TrigFxFirst) / 6, parameter = (param - TrigFxFirst) % 6;
        if (edit) {
            const char* name = insertParameterName(edit->inserts[slot].effect, parameter);
            if (name && *name) {
                std::string upper = name;
                for (auto& c : upper) c = char(std::toupper(static_cast<unsigned char>(c)));
                return upper;
            }
            return "";
        }
        return "FX" + std::to_string(slot + 1) + " P" + std::to_string(parameter + 1);
    }
    if (trigIsCc(param)) return "MACRO " + std::to_string(param - TrigCcFirst + 1);
    if (param == TrigSendReverb) return "ENVOI RÉVERBE";
    if (param == TrigSendDelay) return "ENVOI DELAY";
    static const char* extraNames[TrigExtraCount] = {"TYPE",        "FRÉQUENCE",  "RÉSONANCE", "ENV ATTACK", "ENV DECAY", "ENV SUSTAIN",
                                                     "ENV RELEASE", "PROFONDEUR", "SAMPLE",    "NOTE 2",     "NOTE 3",    "NOTE 4"};
    if (trigIsExtra(param)) return extraNames[param - TrigExtraFirst];
    return "";
}
const char* filterTypeName(int type) {
    static const char* names[FilterTypes] = {"PASSE-BAS 24", "PASSE-BAS 12", "PASSE-HAUT", "PASSE-BANDE", "COUPE-BANDE"};
    return names[std::clamp(type, 0, FilterTypes - 1)];
}
const char* arpModeName(int mode) {
    static const char* names[ArpModes] = {"ARRÊT", "MONTANT", "DESCENDANT", "ALLER-RETOUR", "ALÉATOIRE", "ORDRE JOUÉ"};
    return names[std::clamp(mode, 0, ArpModes - 1)];
}
const char* arpSpeedName(int speed) {
    static const char* names[ArpSpeeds] = {"1/32", "1/16", "1/8", "1/4", "1/16 triolet", "1/8 triolet"};
    return names[std::clamp(speed, 0, ArpSpeeds - 1)];
}
double arpSpeedSteps(int speed) {
    static const double steps[ArpSpeeds] = {.5, 1, 2, 4, 2. / 3., 4. / 3.};
    return steps[std::clamp(speed, 0, ArpSpeeds - 1)];
}
std::string trigCcNumberName(int number) {
    if (number == TrigCcPitchBend) return "PITCH BEND";
    if (number == TrigCcAftertouch) return "AFTERTOUCH";
    return "CC " + std::to_string(number);
}
// A CC page value as a MIDI message: control change, or pitch bend / channel aftertouch.
uint32_t trigCcMessage(int channel, int number, int value) {
    channel &= 15;
    value = std::clamp(value, 0, 127);
    if (number == TrigCcPitchBend) {
        const int bend = value == 64 ? 8192 : std::clamp(value * 16383 / 127, 0, 16383);
        return uint32_t(0xE0 | channel) | (uint32_t(bend & 127) << 8) | (uint32_t(bend >> 7) << 16);
    }
    if (number == TrigCcAftertouch) return uint32_t(0xD0 | channel) | (uint32_t(value) << 8);
    return uint32_t(0xB0 | channel) | (uint32_t(number & 127) << 8) | (uint32_t(value) << 16);
}
std::string trigParamDisplay(int param, double v) {
    v = std::clamp(v, 0., 1.);
    char text[32] = {};
    switch (param) {
    case TrigPitch: {
        const int st = int(std::round(v * 48. - 24.));
        std::snprintf(text, sizeof(text), "%+d st", st);
        return text;
    }
    case TrigStart:
    case TrigEnd:
    case TrigSustain: std::snprintf(text, sizeof(text), "%.0f %%", v * 100.); return text;
    case TrigAttack: std::snprintf(text, sizeof(text), "%.0f ms", v * v * 2000.); return text;
    case TrigDecay:
        if (v <= 0) return "entier";
        std::snprintf(text, sizeof(text), "%.0f ms", v * v * 2000.);
        return text;
    case TrigRelease: std::snprintf(text, sizeof(text), "%.0f ms", v * v * 4000.); return text;
    case TrigLevel: std::snprintf(text, sizeof(text), "%.0f %%", v * 200.); return text;
    case TrigPan: {
        const int pan = int(std::round(v * 200. - 100.));
        if (pan == 0) return "C";
        std::snprintf(text, sizeof(text), "%c%d", pan < 0 ? 'L' : 'R', std::abs(pan));
        return text;
    }
    default: break;
    }
    if (trigIsCc(param)) {
        std::snprintf(text, sizeof(text), "%d", int(std::round(v * 127.)));
        return text;
    }
    if (trigIsSend(param)) {
        std::snprintf(text, sizeof(text), "%.0f %%", v * 100.);
        return text;
    }
    switch (param) {
    case TrigFilterType: return filterTypeName(int(std::lround(v * (FilterTypes - 1))));
    case TrigFilterFreq: {
        const double hz = 20. * std::pow(1000., v);
        if (hz >= 1000.)
            std::snprintf(text, sizeof(text), "%.1f kHz", hz / 1000.);
        else
            std::snprintf(text, sizeof(text), "%.0f Hz", hz);
        return text;
    }
    case TrigFilterReso:
    case TrigFilterSustain: std::snprintf(text, sizeof(text), "%.0f %%", v * 100.); return text;
    case TrigFilterAttack:
    case TrigFilterDecay: std::snprintf(text, sizeof(text), "%.0f ms", v * v * 2000.); return text;
    case TrigFilterRelease: std::snprintf(text, sizeof(text), "%.0f ms", v * v * 4000.); return text;
    case TrigFilterDepth: {
        const int depth = int(std::lround(v * 200. - 100.));
        std::snprintf(text, sizeof(text), "%+d", depth);
        return text;
    }
    case TrigSample: {
        const int slot = int(std::lround(v * PoolSize));
        if (slot == 0) return "PISTE";
        std::snprintf(text, sizeof(text), "RÉSERVE %d", slot);
        return text;
    }
    default: break;
    }
    if (trigIsChordNote(param)) {
        bool on = false;
        const int offset = trigChordOffset(v, on);
        if (!on) return "—";
        std::snprintf(text, sizeof(text), "%+d st", offset);
        return text;
    }
    std::snprintf(text, sizeof(text), "%.2f", v);
    return text;
}

double trigTrackBase(const PadEdit& edit, const TrigTrack& track, int param) {
    if (trigIsCc(param)) {
        const int v = track.ccValue[size_t(param - TrigCcFirst)];
        return v < 0 ? 0. : v / 127.;
    }
    if (param == TrigSendReverb) return track.sendReverb / double(TrigLockResolution);
    if (param == TrigSendDelay) return track.sendDelay / double(TrigLockResolution);
    if (trigIsExtra(param)) return track.extra[size_t(param - TrigExtraFirst)] / double(TrigLockResolution);
    return trigParamBase(edit, param);
}
const char* delayDivisionName(int division) {
    static const char* names[DelayDivisions] = {"1/32", "1/16",        "1/16 pointée", "1/8 triolet", "1/16 × 3",
                                                "1/8",  "1/8 pointée", "1/4",          "1/2"};
    return names[std::clamp(division, 0, DelayDivisions - 1)];
}
double delayDivisionSteps(int division) {
    static const double steps[DelayDivisions] = {.5, 1, 1.5, 4. / 3., 3, 2, 3, 4, 8};
    return steps[std::clamp(division, 0, DelayDivisions - 1)];
}


}
