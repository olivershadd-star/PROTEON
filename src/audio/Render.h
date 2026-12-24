// PROTEON - ANKS Labs
// Le rendu d'une boucle ou d'une transition, hors du temps reel.
#pragma once
#include "Voice.h"

namespace proteon
{
// Rend une variante en boucle (ou la transition entre deux variantes). Appele hors du calcul temps reel.
struct RenderRequest
{
    std::unique_ptr<Construction> c;
    SeqContext context;
    bool fill = false;
    int track = 0, variant = 0, from = -1, glideBars = 0, atBar = 0;
    double bpm = 128, sr = 48000;
    juce::uint64 key = 0;
};

void measure (AudioAsset&); // volume moyen et crete
AssetPtr renderAsset (const RenderRequest&, const std::atomic<bool>& cancel);
} // namespace proteon
