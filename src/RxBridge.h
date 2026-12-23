// PROTEON - ANKS Labs
// Recettes, tirage, voix et arrangement de RANDOMIZER X 0.2.1.
#pragma once
#include "Project.h"
#include "Sequence.h"

namespace proteon
{
struct StyleInfo { String id, name, family, description; juce::Colour colour; double tempoLo = 120, tempoHi = 130; };
const std::vector<StyleInfo>& styles();
const juce::StringArray& roles();

struct DrawOptions
{
    String styleId;
    juce::uint32 seed = 1;
    float openness = -1;      // -1 : tiree par la recette
    int surprises = -1;       // -1 : nombre prevu par la recette
};

// Tire un morceau : une fiche et une construction par piste. Les pistes verrouillees restent. Aucun son n'est calcule.
void drawSong (Project&, const DrawOptions&);
bool redrawTrack (Project&, int track, const DrawOptions&);
int addRole (Project&, const String& role, const DrawOptions&);     // piste creee, -1 si tout est plein
void structureAuto (Project&, juce::uint32 seed);
void reportBadDraw (const Project&);
void loadBadDraws (const juce::File&);
juce::File& badDrawsFile();

// ---- la voix RANDOMIZER X d'une construction : un sous-rack ouvrable
struct RxBlock { int id = 0; String type, name, label; const ModuleInfo* info = nullptr; };
std::vector<RxBlock> rxBlocks (const Construction&);
float rxGet (const Construction&, int block, int param, int variant);
void rxSet (Construction&, int block, int param, float value, int variant);
bool rxVaries (const Construction&, int block, int param);          // ce reglage a une valeur par variante
std::vector<int> rxHelpers (const Construction&);                   // pistes dont le rythme agit sur ce son
String rxToJson (const RxPatchPtr&);
RxPatchPtr rxFromJson (const String&);
String songToJson (const std::shared_ptr<const RxSong>&);
std::shared_ptr<const RxSong> songFromJson (const String&);

class RxSource
{
public:
    RxSource (const Construction&, double sr, int variant);
    ~RxSource();
    void note (const NoteEv&);                    // le decalage est relatif au prochain process
    void helperNote (int helper, const NoteEv&);
    void setVariant (int variant, float glideBars);
    void setParam (int block, int param, float value);
    void setMovement (float);
    void process (float* l, float* r, int n, const BlockCtx&);
private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};

// Pour les tests : niveau d'une partie jouee par le moteur RANDOMIZER X d'origine, sequenceur d'origine compris
float rxReferenceDb (const Project&, int part, int variant, double len16, int& onsets);
String rxNoteType (const Construction&);

// Un bus partage (reverbe, delay) : 100 % traite
std::unique_ptr<AudioModule> createBus (const BusState&);
const std::vector<ParamInfo>& busInfos (const String& type);
} // namespace proteon
