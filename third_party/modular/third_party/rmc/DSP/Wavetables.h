#pragma once

#include <vector>
#include <cmath>
#include <juce_core/juce_core.h>
#include "Core/Params.h"

// Tables d'ondes du MCR7, calculees au demarrage (aucun sample).
// Chaque table a 16 images (frames) que la position parcourt ; chaque image existe en
// 4 versions plus ou moins riches en harmoniques (mip-maps) pour eviter le repliement.

namespace mcr7::dsp
{
    class WavetableBank
    {
    public:
        static constexpr int kSize = 2048, kFrames = 16, kMips = 4;

        static const WavetableBank& get();

        // phase 0-1, position 0-1, inc = frequence / sample rate
        float read (int table, float pos, double phase, float inc) const noexcept;

    private:
        WavetableBank();
        const float* frame (int table, int mip, int f) const noexcept
        {
            return data.data() + ((((size_t) table * kMips + (size_t) mip) * kFrames + (size_t) f) * kSize);
        }
        std::vector<float> data;
    };

    // sinus rapide par table (pour la FM)
    float fastSin (double phase01) noexcept;
}

