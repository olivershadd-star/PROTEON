// PROTEON - ANKS Labs
// La vue KINETAKT : variantes, notes, velocites, ligne LOCK, reglages du pas, LFO, arpege, sequence.
// Mise en place dans Kinetakt.cpp, gestes dans KinetaktMouse.cpp, dessin dans KinetaktPaint.cpp.
#pragma once
#include "SeqModel.h"
#include <optional>

namespace proteon::ui
{
constexpr int kGridY = 52, kGridH = 262, kFootY = 320, kFootH = 164;

struct Band // une bande horizontale de la grille
{
    int y, h;

    int bottom() const { return y + h; }

    bool has (int py) const { return py >= y && py < y + h; }
};

constexpr Band kNotes { kGridY + 8, 128 }, kVel { kGridY + 143, 50 }, kLock { kGridY + 201, 52 };

struct VariantBtn final : Btn // une lettre, avec une marque quand VARIER n'y touche plus
{
    bool kept = false;

    void paint (juce::Graphics& g) override
    {
        Btn::paint (g);
        if (kept)
            ui::icon (g, Icon::Lock, { (float) getWidth() - 12, 1, 10, 10 }, col::amber);
    }
};

struct Kinetakt final : Part
{
    enum class Drag
    {
        None,
        Note,
        Velocity,
        Lock,
        List
    };

    SeqModel model { st };
    std::array<VariantBtn, kVariants> vars;
    std::array<Btn, 3> amounts;
    Switch whole { "Tout le morceau",
        [this]
        {
            st.wholeSong = ! st.wholeSong;
            rebuild();
        },
        U8 ("VARIER agit sur toutes les pistes, sauf le kick techno et les pistes gardées") };
    ValueBox length, speed;
    Btn down { "Oct -", [this] { shift (-12); } }, up { "Oct +", [this] { shift (12); } },
        wipe { "Vider", [this] { model.change ("vider", [] (Pattern& p) { p.steps = {}; }); },
            "Efface les pas de cette variante" };
    std::array<Knob, 8> trig;
    Btn copy { "Copier", [this] { copyStep(); }, "Copie ce pas avec ses locks" },
        paste { "Coller", [this] { pasteStep(); }, U8 ("Colle sur le pas choisi ou les pas tenus") },
        addLock { "+ Lock", [this] { newLock(); }, U8 ("Verrouille un réglage sur ce pas") },
        clearLocks { "Effacer", [this] { model.edit ([] (Step& s) { s.clearLocks(); }, false); },
            U8 ("Enlève les locks de ce pas") };
    std::array<Btn, 3> sides, chord;
    std::array<std::array<Knob, 4>, 3> side;
    Btn dest { {}, [this] { chooseDestination(); } };
    Switch hold { "Tenir", [this] { model.change ("arp", [] (Pattern& p) { p.arp.hold = ! p.arp.hold; }); },
        U8 ("Allumé : l'arpège court jusqu'à la note suivante. Éteint : pendant la durée du pas.") };
    std::optional<Step> clip;
    juce::uint64 seen = 0;
    int head = -1, dragStep = -1, dragLock = -1, firstLock = 0;
    Drag drag = Drag::None;
    bool offOnRelease = false, erase = false;
    std::pair<int, int> seenPattern { -1, -1 };
    explicit Kinetakt (State& s);
    void makeKnobs();

    // ---- actions
    void shift (int d);
    void variantMenu (int v);
    void copyStep();
    void pasteStep();
    void newLock();
    void chooseDestination();
    void chordMenu (int k);

    // ---- mise en place
    void resized() override;
    void rebuild() override;
    void showValues (Pattern& p);
    void tick() override;

    // ---- reperes
    float width() const { return stepWidth (getWidth()); }

    float xOf (int step) const { return kStepLeft + (float) (step - model.first()) * width(); }

    int lastStep (const Pattern& p) const { return std::min (p.length, model.first() + 16); }

    int stepUnder (int x) const { return model.first() + (int) std::floor (((float) x - kStepLeft) / width()); }

    int noteAt (int y) const
    {
        const int row = juce::jlimit (0, SeqModel::kRows - 1, (y - kNotes.y) * SeqModel::kRows / kNotes.h);
        return juce::jlimit (0, 127, model.low + SeqModel::kRows - 1 - row);
    }

    juce::Rectangle<int> lockName() const { return { getWidth() - 250, kLock.y - 4, 240, 18 }; }

    juce::Rectangle<int> lockCell (int i) const { return { 554, kFootY + 38 + i * 30, 240, 26 }; }

    // ---- souris
    void mouseDown (const juce::MouseEvent& e) override;
    void pressNote (const Pattern& p, int s, int note, bool right);
    void pressList (const juce::MouseEvent& e, const Pattern& p);
    void mouseDrag (const juce::MouseEvent& e) override;
    void slideLock (const juce::MouseEvent& e, const Pattern& p);
    // En hauteur : la note ; en largeur : sa duree
    void dragNote (const Pattern& p, int s, int note);
    void mouseUp (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override;
    // comme sur KINETAKT : la molette sur un pas verrouille le reglage montre
    void wheelLock (const Pattern& p, int s, float dy);

    // ---- dessin
    void paint (juce::Graphics& g) override;
    void paintGrid (juce::Graphics& g, const Pattern& p) const;
    void paintStep (juce::Graphics& g, const Pattern& p, int i) const;
    void paintNote (juce::Graphics& g, const Step& s, int i) const;
    void paintLabels (juce::Graphics& g) const;
    void paintFoot (juce::Graphics& g, const Pattern* p) const;
    void paintLock (juce::Graphics& g, juce::Rectangle<float> r, const Lock& l) const;
};
} // namespace proteon::ui
