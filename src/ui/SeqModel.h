// PROTEON - ANKS Labs
// Ce que la vue KINETAKT et le bandeau des pas partagent : le motif affiche, les pas vises, le reglage montre.
#pragma once
#include "Editor.h"

namespace proteon::ui
{
struct SeqModel
{
    static constexpr int kRows = 13; // hauteurs visibles dans la grille

    explicit SeqModel (State& s) : st (s), lab (s.lab) {}

    State& st;
    Lab& lab;
    int low = 42; // note du bas de la grille

    Pattern* pat() const; // le motif affiche, nul si la piste est vide
    bool driven() const;  // cette piste joue des notes

    int first() const { return st.stepPage * 16; }

    int shownStep() const;                         // pas detaille a droite
    std::set<int> steps() const;                   // pas vises par une edition : tenus, sinon le pas choisi
    static int noteFor (const Pattern&, int step); // hauteur d'une note neuve : celle d'avant

    // Modifie le motif, avec retour en arriere possible. tag : editions a regrouper en une seule annulation
    void change (const char* tag, const std::function<void (Pattern&)>&);
    // Modifie les pas vises. wake : allume ceux qui sont vides
    void edit (const std::function<void (Step&)>&, bool wake);

    const ParamInfo* paramOf (Target) const;
    String nameOf (Target, const String& none) const;
    void chooseLock (juce::Component* at); // menu du reglage montre par la ligne LOCK
    void tidy (Pattern&);                  // garde le pas choisi, la page et les pas tenus dans le motif
};

String noteName (int note);
String tagOf (const Step&); // condition, roulement ou hasard d'un pas, en court
ParamInfo makeInfo (const char* name, float lo, float hi, float def, juce::StringArray choices = {},
    const char* unit = "", float step = 1);
void setTrig (Step&, int knob, float value); // les huit reglages d'un pas
float getTrig (const Step&, int knob);
std::array<ParamInfo, 8> trigInfos();

enum Trig
{
    trNote,
    trVelocity,
    trLength,
    trChance,
    trCondition,
    trMicro,
    trRepeat,
    trSlide
};

constexpr float kStepLeft = 13; // les 16 colonnes, dans la grille comme dans le bandeau

inline float stepWidth (int width)
{
    return ((float) width - 26) / 16;
}
} // namespace proteon::ui
