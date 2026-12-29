// PROTEON - ANKS Labs
// Contrats communs aux deux familles de modules (MODULAR et RANDOMIZER X).
// L'interface et le moteur ne connaissent que ces types : aucun fichier d'origine n'est visible d'ici.
#pragma once

#include <juce_core/juce_core.h>
#include <memory>
#include <vector>

namespace proteon
{
using juce::String;

inline String U8 (const char* s)
{
    return String::fromUTF8 (s);
}

String upper (String);    // majuscules avec accents, identiques sur tous les systemes
String accented (String); // les noms de styles, avec leurs accents
String calm (String);     // « RÉSONANCE » s'affiche « Résonance » ; un nom deja en minuscules ne change pas

constexpr int kBlock = 32;    // sous-bloc de calcul
constexpr int kVariants = 8;  // A a H
constexpr int kTracks = 16;   // pistes d'organisation et de lecture audio
constexpr int kMaxSteps = 64; // sequenceur Kinetakt

enum class Scale // comment lire la valeur d'un reglage
{
    Plain,
    Doubling, // les modules Surge comptent les durees et vitesses en doublements : -4 = 1/16 de seconde
    Semitones // et les frequences en demi-tons autour de 440 Hz
};

struct ParamInfo
{
    String name;     // nom d'origine : les recettes s'en servent
    String label {}; // nom montre a l'ecran, vide = le meme
    float min = 0, max = 1, def = 0;
    float step = 0; // 0 = continu
    float skew = 1; // course du potard (comme juce::NormalisableRange)
    String unit;
    juce::StringArray choices;
    String rest; // ce qui s'affiche a la valeur de depart : « non » pour un filtre ouvert
    Scale scale = Scale::Plain;
    bool hidden = false;
    bool rebuild = false; // le module doit etre reconstruit quand ce reglage change

    float toNorm (float v) const
    {
        if (max <= min)
            return 0.0f;
        const float x = juce::jlimit (0.0f, 1.0f, (v - min) / (max - min));
        return skew == 1.0f ? x : std::pow (x, skew);
    }

    float fromNorm (float n) const
    {
        n = juce::jlimit (0.0f, 1.0f, n);
        if (skew != 1.0f && n > 0.0f)
            n = std::pow (n, 1.0f / skew);
        return snap (min + n * (max - min));
    }

    float snap (float v) const
    {
        if (step > 0)
            v = min + std::round ((v - min) / step) * step;
        return juce::jlimit (min, max, v);
    }

    String text (float v) const;
    float real (float v) const; // la valeur en vraies secondes ou en vrais hertz

    bool asPercent() const { return unit.isEmpty() && step == 0 && choices.isEmpty() && min >= -1 && max == 1; }

    float parse (const String&) const; // une valeur tapee au clavier

    const String& shown() const { return label.isEmpty() ? name : label; }
};

enum class Origin
{
    Modular,
    RandomizerX,
    Proteon
};

struct ModuleInfo
{
    String type; // identifiant stable avec provenance : "modular.granular", "rx.DELAY"
    String name, category, help;
    String title, family; // montres a l'ecran, en francais (Names.cpp)
    Origin origin = Origin::Modular;
    std::vector<ParamInfo> params;
    bool insertable = true; // traitement audio utilisable dans la chaine
};

struct BlockCtx
{
    double sr = 48000, bpm = 120, pos16 = 0;
    bool playing = false;
    bool gate = false, strike = false;
    double noteHz = 130.8, velocity = 0.8;
};

// Un traitement audio stereo, quelle que soit sa famille
struct AudioModule
{
    virtual ~AudioModule() = default;
    virtual void prepare (double sr) = 0;
    virtual void setParam (int index, float value) = 0;
    virtual void setOn (bool) = 0;
    virtual void process (float* l, float* r, int n, const BlockCtx&) = 0; // n <= kBlock

    virtual int latency() const { return 0; }
};

const std::vector<ModuleInfo>& catalog();
const ModuleInfo* findInfo (const String& type);
std::unique_ptr<AudioModule> createModule (const String& type, const std::vector<float>& params);
String originName (Origin);
void nameInFrench (std::vector<ModuleInfo>&);
const juce::StringArray& moduleFamilies(); // ordre du menu des modules

// Inscriptions faites par les deux ponts
void registerModularCatalog (std::vector<ModuleInfo>&);
void registerRxCatalog (std::vector<ModuleInfo>&);
std::unique_ptr<AudioModule> createModularModule (const String& type, const std::vector<float>&);
std::unique_ptr<AudioModule> createRxModule (const String& type, const std::vector<float>&);
} // namespace proteon
