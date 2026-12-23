#pragma once
#include "RackSchema.h"
namespace anks {
struct FxSettings {
    std::array<int, 2> kind{};
    std::array<bool, 2> on{{true, true}};
    bool reverse = false;
    std::array<std::array<double, 5>, 2> value{{{{.3, .5, .5, .5, 0}}, {{.3, .5, .5, .5, 0}}}};
};
inline constexpr std::array<const char*, 9> fxNames{
    {"Vide", "PurestDrive", "Mackity", "Highpass", "Lowpass", "Chorus", "PurestEcho", "Reverb", "Mojo"}};
inline constexpr std::array<int, 9> fxCounts{{0, 1, 2, 3, 3, 3, 5, 2, 1}};
inline constexpr std::array<std::array<const char*, 5>, 9> fxLabels{
    {{{"", "", "", "", ""}},
     {{"Drive", "", "", "", ""}},
     {{"In Trim", "Out Pad", "", "", ""}},
     {{"Highpass", "Loose/Tight", "Dry/Wet", "", ""}},
     {{"Lowpass", "Soft/Hard", "Dry/Wet", "", ""}},
     {{"Speed", "Range", "Dry/Wet", "", ""}},
     {{"Time", "Tap 1", "Tap 2", "Tap 3", "Tap 4"}},
     {{"Big", "Wet", "", "", ""}},
     {{"Input", "", "", "", ""}}}};
inline constexpr std::array<RackField, 10> fxFields{{{"aw_a1", "A1", 0, 1, .0001f, .5f, 124, 1},
                                                     {"aw_a2", "A2", 0, 1, .0001f, .5f, 124, 1},
                                                     {"aw_a3", "A3", 0, 1, .0001f, .5f, 124, 1},
                                                     {"aw_a4", "A4", 0, 1, .0001f, .5f, 124, 1},
                                                     {"aw_a5", "A5", 0, 1, .0001f, .5f, 124, 1},
                                                     {"aw_b1", "B1", 0, 1, .0001f, .5f, 124, 1},
                                                     {"aw_b2", "B2", 0, 1, .0001f, .5f, 124, 1},
                                                     {"aw_b3", "B3", 0, 1, .0001f, .5f, 124, 1},
                                                     {"aw_b4", "B4", 0, 1, .0001f, .5f, 124, 1},
                                                     {"aw_b5", "B5", 0, 1, .0001f, .5f, 124, 1}}};
inline constexpr std::array<std::array<double, 5>, 9> fxDefaults{{{{0, 0, 0, 0, 0}},
                                                                  {{0.0, 0, 0, 0, 0}},
                                                                  {{0.1, 1.0, 0, 0, 0}},
                                                                  {{0.0, 0.5, 1.0, 0, 0}},
                                                                  {{1.0, 0.5, 1.0, 0, 0}},
                                                                  {{0.5, 0.5, 0.5, 0, 0}},
                                                                  {{1.0, 1.0, 0.0, 0.0, 0.0}},
                                                                  {{0.5, 0.5, 0, 0, 0}},
                                                                  {{0.5, 0, 0, 0, 0}}}};
} // namespace anks
