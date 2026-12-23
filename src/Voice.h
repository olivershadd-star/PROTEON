// PROTEON - ANKS Labs
// La construction en marche : une source, une chaine, une sequence, ses automations. Une seule existe a la fois.
#pragma once
#include "ModularBridge.h"
#include "RxBridge.h"
#include "Sequence.h"

namespace proteon
{
// Tous les blocs reglables d'une construction, dans l'ordre du signal
struct BlockView
{
    int id = 0;
    String title, type;
    Origin origin = Origin::Proteon;
    std::vector<ParamInfo> params;
    std::vector<int> face;           // les 8 commandes principales
    bool isSource = false, on = true, isRack = false;
    int parent = 0;                  // sous-rack contenant ce bloc
};
std::vector<BlockView> blocksOf (const Construction&, bool openRacks = true);
float getParam (const Construction&, Target, int variant);
void setParam (Construction&, Target, float value, int variant);
const ParamInfo* paramInfo (const std::vector<BlockView>&, Target);
std::vector<Pattern> helperPatterns (const Project&, const Construction&);
ModuleInst makeInst (Project&, const String& type);
ModuleInst makeRack (Project&, const juce::StringArray& types, const String& name);

class ConstructionEngine
{
public:
    ConstructionEngine (const Construction&, std::vector<Pattern> helpers, double sr, int variant);
    ~ConstructionEngine();
    void setVariant (int variant, float glideBars = 0);
    void setParam (Target, float value);           // sans allocation
    void setPattern (int variant, const Pattern&);
    void keyboard (int note, float velocity, bool on);
    void process (float* l, float* r, int n, double pos16, double bpm, bool playing);
    int latency() const;
    double loopLen() const { return loop16; }
private:
    struct Unit { int id = 0, rack = 0; std::unique_ptr<AudioModule> dsp; };
    struct LaneRt { Target t; ParamInfo info; std::vector<juce::Point<float>> pts; };
    struct MacroRt { std::vector<std::pair<MacroTarget, ParamInfo>> targets; };
    void block (float* l, float* r, int n, double pos16, double bpm, bool playing);
    void apply (Target, float value);
    void playNote (NoteEv);
    SourceKind kind;
    double sr, loop16 = 64;
    std::unique_ptr<ModularSource> modular;
    std::unique_ptr<RxSource> rx;
    std::vector<Unit> units;
    std::vector<LaneRt> lanes;
    std::array<MacroRt, 4> macros;
    std::array<Pattern, kVariants> patterns;
    std::array<double, kVariants> loops {};
    std::vector<int> transpose;
    SequencePlayer sequence;
    std::vector<std::unique_ptr<SequencePlayer>> helperSeq;
    bool driven = true, gate = false, strike = false;
    int variant = 0, lastNote = 36, heldKeys[8] {}, numKeys = 0, soundingNote = -1;
    float velocity = 0.8f, fade = 0;
};

// Rend une variante en boucle (ou la transition entre deux variantes). Appele hors du calcul temps reel.
struct RenderRequest
{
    std::unique_ptr<Construction> c;
    std::vector<Pattern> helpers;
    int track = 0, variant = 0, from = -1, glideBars = 0, atBar = 0;
    double bpm = 128, sr = 48000;
    juce::uint64 key = 0;
};
AssetPtr renderAsset (const RenderRequest&, const std::atomic<bool>& cancel);
float levelTarget (const String& role);
} // namespace proteon
