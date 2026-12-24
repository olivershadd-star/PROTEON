// PROTEON - ANKS Labs
// La construction en marche : une source, une chaine, une sequence, ses automations. Une seule existe a la fois.
#pragma once
#include "../engines/ModularBridge.h"
#include "../engines/RxBridge.h"
#include "../core/Sequence.h"

namespace proteon
{
// Tous les blocs reglables d'une construction, dans l'ordre du signal
struct BlockView
{
    int id = 0;
    String title, type;
    Origin origin = Origin::Proteon;
    std::vector<ParamInfo> params;
    std::vector<int> face; // les 8 commandes principales
    bool isSource = false, on = true, isRack = false;
    int parent = 0; // sous-rack contenant ce bloc
};

std::vector<BlockView> blocksOf (const Construction&, bool openRacks = true);
float getParam (const Construction&, Target, int variant);
void setParam (Construction&, Target, float value, int variant);
const ParamInfo* paramInfo (const std::vector<BlockView>&, Target);
bool lockable (const ParamInfo&, Target); // ce reglage peut changer pas par pas

struct SeqContext // ce que la sequence entend des autres pistes
{
    std::vector<Pattern> helpers;                      // kick de la pompe et pistes liees
    std::array<std::vector<Pattern>, kVariants> above; // voisines pour NEI
};

SeqContext contextOf (const Project&, int track);
float lfoWave (int wave, double turns); // -1 a 1
ModuleInst makeInst (Project&, const String& type);
ModuleInst makeRack (Project&, const juce::StringArray& types, const String& name);

class ConstructionEngine
{
public:
    ConstructionEngine (const Construction&, SeqContext, double sr, int variant, bool fill = false);
    ~ConstructionEngine ();
    void setVariant (int variant, float glideBars = 0);
    void setParam (Target, float value); // sans allocation
    void setPattern (int variant, const Pattern&);
    void setFill (bool);
    void keyboard (int note, float velocity, bool on);
    void process (float* l, float* r, int n, double pos16, double bpm, bool playing);
    int latency () const;

    double loopLen () const { return clips[(size_t) variant]; }

private:
    struct Unit
    {
        int id = 0, rack = 0;
        std::unique_ptr<AudioModule> dsp;
    };

    struct LaneRt
    {
        Target t;
        ParamInfo info;
        std::vector<juce::Point<float>> pts;
    };

    struct LockRt
    {
        Target t;
        ParamInfo info;
        std::array<float, kVariants> base {};
        float last = 0;
        bool varies = false;
        bool locked = false, sliding = false;
        float value = 0, from = 0, to = 0;
        double begin = 0, end = 1;
    };

    struct RackRt
    {
        int id = 0;
        std::vector<std::pair<int, int>> face;
    };

    struct MacroRt
    {
        std::vector<std::pair<MacroTarget, ParamInfo>> targets;
    };

    void block (float* l, float* r, int n, double pos16, double bpm, bool playing);
    void apply (Target, float value); // valeur de fond : reglage, macro, automation
    void send (Target, float value);  // vers le module
    void onStep (const StepEv&);
    void overlay (double pos16); // locks et LFO par-dessus la valeur de fond
    void playNote (NoteEv);
    SourceKind kind;
    double sr, loop16 = 64;
    std::unique_ptr<ModularSource> modular;
    std::unique_ptr<RxSource> rx;
    std::vector<Unit> units;
    std::vector<LaneRt> lanes;
    std::array<MacroRt, 4> macros;
    std::vector<LockRt> locks;
    std::vector<RackRt> racks;
    double lfoStart = 0;
    SeqContext context;
    std::array<Pattern, kVariants> patterns;
    std::array<double, kVariants> loops {}, clips {};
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
    SeqContext context;
    bool fill = false;
    int track = 0, variant = 0, from = -1, glideBars = 0, atBar = 0;
    double bpm = 128, sr = 48000;
    juce::uint64 key = 0;
};

AssetPtr renderAsset (const RenderRequest&, const std::atomic<bool>& cancel);
float levelTarget (const String& role);
} // namespace proteon
