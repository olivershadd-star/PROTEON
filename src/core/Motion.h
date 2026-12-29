// PROTEON - ANKS Labs
// Ce qui bouge tout seul : dessins et gestes des macros, LFO, Vie des reglages. Rien ici ne calcule de son.
#pragma once
#include "Pattern.h"
#include <juce_graphics/juce_graphics.h>

namespace proteon
{
constexpr int kMacros = 8; // par piste, comme MODULAR

float lfoWave (int wave, double turns); // -1 a 1

// Une courbe sur 1 a 16 mesures : dessinee a la souris ou enregistree d'un geste
struct Drawing
{
    static constexpr int kPerBar = 64, kPerStep = 4; // 4 points par double-croche
    static constexpr int kMaxBars = 16;

    enum Shape
    {
        Steps, // paliers : une hauteur par pas
        Curve, // les memes paliers, arrondis
        Free   // main levee
    };

    int bars = 1, shape = Steps;
    std::vector<float> v; // vide : rien n'est dessine

    bool empty() const { return v.empty(); }

    double length16() const { return bars * 16.0; }

    void clear() { v.clear(); }

    void fill (float y);
    void setBars (int); // plus long : le dessin se repete
    void setStep (int step, float y);
    void setPoint (int point, float y);
    float at (double x) const; // x : 0 a 1 sur toute la duree
    void smooth();
    void invert();
    void vary (float amount, juce::Random&);
    void wave (int kind, int turns); // une forme toute faite : celles du LFO

    bool operator== (const Drawing&) const = default;
};

Drawing drawingFrom (const std::vector<juce::Point<float>>& points, int bars); // courbe a points, sur toute la duree

enum class Move
{
    Hand,
    Lfo,
    Drawing,
    Gesture
};

struct MacroTarget
{
    Target t;
    float lo = 0, hi = 1;
};

struct Macro
{
    String name;
    float value = 0;
    std::vector<MacroTarget> targets;
    Move move = Move::Hand;
    int wave = 0, cycle = 2; // LFO : forme, duree (voir macroCycles)
    float depth = 0.5f;      // LFO : le potard regle le milieu, ceci l'amplitude
    Drawing drawing, gesture;

    bool moves() const;            // elle bouge toute seule pendant la lecture
    double period16() const;       // duree de son mouvement, 0 si elle ne bouge pas
    float at (double pos16) const; // valeur pendant la lecture, depuis le debut de la boucle
};

juce::StringArray macroCycles();
double macroCycle16 (int cycle);

// La Vie : tous les reglages d'un son flottent un peu, chacun a sa facon, et retombent juste a la fin de la boucle
struct Life
{
    bool on = false;
    int character = 0; // Lent, Cible, Retour, comme dans MODULAR
    float amount = 0.3f, seconds = 6, source = 0.5f, modules = 0.5f;

    bool active() const { return on && amount > 0 && (source > 0 || modules > 0); }

    bool operator== (const Life&) const = default;
};

juce::StringArray lifeCharacters();
double lifeValue (int character, juce::uint32 seed, double x, int turns); // -1 a 1 ; x : 0 a 1 sur la boucle
float lifeWeight (const ParamInfo&); // 0 : ce reglage ne bouge jamais (volumes, melange, crans)
} // namespace proteon
