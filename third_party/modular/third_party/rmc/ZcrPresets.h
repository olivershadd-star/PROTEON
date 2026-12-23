#pragma once
#include "Core/ToneModel.h"
namespace mcr7 {
inline constexpr int zcrPresetCount = 200;
const char* zcrName(int);
const char* zcrCategory(int);
void loadZcrTone(ToneData&, int);
}
