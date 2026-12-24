// PROTEON - ANKS Labs
// Sources de MODULAR (oscillateurs A/B, ZCR, wave) sous une seule voix musicale.
#pragma once
#include "../core/Project.h"

namespace proteon
{
struct NoteEv;

std::vector<ParamInfo> oscInfos (const std::vector<float>& values); // les 16 reglages suivent le type choisi
const std::vector<ParamInfo>& zcrInfos ();
const std::vector<ParamInfo>& waveInfos ();
std::vector<float> defaultsOf (const std::vector<ParamInfo>&);
void setOscType (std::vector<float>& values, int slot, int type); // charge les reglages de depart du type
int zcrCount ();
String zcrPresetName (int);
String zcrPresetCategory (int);
constexpr int kOscCommon = 20; // avant les 16 + 16 reglages de forme

enum OscParam
{
    opTypeA,
    opTypeB,
    opLevelA,
    opLevelB,
    opOctA,
    opOctB,
    opFine,
    opSub,
    opNoise,
    opSync,
    opFm,
    opRing,
    opAttack,
    opDecay,
    opSustain,
    opRelease,
    opGlide,
    opLife,
    opLifeSpeed,
    opGain
};

enum ZcrParam
{
    zpPreset,
    zpTune,
    zpGain
};

class ModularSource
{
public:
    ModularSource (const Construction&, double sr);
    ~ModularSource ();
    void setParam (int index, float value);
    void note (const NoteEv&);
    void process (float* l, float* r, int n, double bpm); // n <= kBlock
    bool sounding () const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};

// Pour les tests : les departs de notes joues par le lecteur KINETAKT d'origine (120 BPM)
std::vector<std::pair<double, int>> kinetaktReference (const Pattern&, double len16);

// Compression / limiteur de MODULAR sur le mix complet
class MasterFx
{
public:
    MasterFx ();
    ~MasterFx ();
    void prepare (double sr);
    void process (float* l, float* r, int n, bool limiter);
    float reductionDb () const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};
} // namespace proteon
