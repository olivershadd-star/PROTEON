// PROTEON - ANKS Labs
// La vue DESSIN : le mouvement de chaque macro (LFO, dessin, geste), et la courbe d'un reglage quelconque.
// Mise en place et editions dans Draw.cpp, souris et dessin dans DrawPaint.cpp.
#pragma once
#include "Editor.h"

namespace proteon::ui
{
String macroTargetName (const State&, Target);
void paintMotion (juce::Graphics&, juce::Rectangle<float>, const Macro&, juce::Colour, float thick);
constexpr int kAuto = kMacros; // l'onglet « Réglage »
constexpr int kTools = 46, kLine = 78;

const juce::Rectangle<float> kArea { 14, 118, 1052, 340 };

struct Draw final : Part
{
    std::array<Btn, kMacros + 1> tabs;
    std::array<Btn, 4> modes, shapes; // main, LFO, dessin, geste ; paliers, courbe, main levee, (crayon)
    std::array<Btn, 5> bars;
    Btn forms { "Formes", [this] { formMenu(); } },
        smooth { "Lisser", [this] { edit ([] (Drawing& d) { d.smooth(); }); } },
        vary { "Varier", [this] { edit ([] (Drawing& d) { d.vary (0.12f, juce::Random::getSystemRandom()); }); } },
        invert { "Inverser", [this] { edit ([] (Drawing& d) { d.invert(); }); } },
        copy { "Copier", [this] { copied = work; } }, paste { "Coller", [this] { pasteDrawing(); } },
        wipe { "Vider", [this] { wipeAll(); } }, target { {}, [this] { targets(); } };
    ValueBox wave, cycle, depth, from, to;
    Drawing work, copied;
    std::vector<juce::Point<float>> points; // onglet Reglage
    int drag = -1, chosenTarget = 0, head = -1;
    bool drawing = false, pencil = false;
    juce::Point<float> last;
    explicit Draw (State& s);

    int macro() const { return juce::jlimit (0, kMacros - 1, st.drawMacro); }

    bool automation() const { return st.drawMacro == kAuto; }

    const Macro* data() const;

    // ---- editions
    void setMove (int i);
    void edit (const std::function<void (Drawing&)>& f);
    void commit (const char* tag);
    void pasteDrawing();
    void wipeAll();
    void formMenu();
    // Une cible du macro : la choisir, l'ajouter, la detacher
    void targets();
    void edge (float v, bool low);

    // ---- mise en place
    void resized() override;
    void rebuild() override;
    void loadLane (const Construction& c);
    double span16() const;
    void tick() override;

    // ---- souris
    juce::Point<float> unit (juce::Point<float> p) const;
    juce::Point<float> onScreen (juce::Point<float> p) const;
    void mouseDown (const juce::MouseEvent& e) override;
    void stroke (juce::Point<float> a, juce::Point<float> b);
    void pressPoint (const juce::MouseEvent& e);
    void saveLane();
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent&) override;

    // ---- dessin
    void paint (juce::Graphics& g) override;
    void paintGrid (juce::Graphics& g) const;
    void paintMacro (juce::Graphics& g, const Macro& m) const;
    void paintLane (juce::Graphics& g) const;
};
} // namespace proteon::ui
