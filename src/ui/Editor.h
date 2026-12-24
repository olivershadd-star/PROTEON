// PROTEON - ANKS Labs
// L'ecran unique de PROTEON, dessine sur un plan de 1600 x 900 d'apres la maquette validee.
#pragma once
#include "Ui.h"
#include "../app/Processor.h"
#include <optional>
#include <set>

namespace proteon::ui
{
struct State // ce que l'ecran retient, sans rapport avec le son
{
    explicit State (Lab& l) : lab (l) {}

    Lab& lab;
    int bank = 0;  // 0 : pistes 01-08, 8 : 09-16
    int cells = 0; // 0 : variantes A-D, 4 : E-H
    int brush = 0; // variante peinte dans l'arrangement, -1 = gomme
    int tab = 0;
    int stepPage = 0, step = 0;
    int firstBlock = 0;                       // premier module montre (chaine et MIDI Mix)
    bool gridArrange = false, mixing = false; // mixing : la table de mixage est ouverte
    Target lane;                              // automation affichee
    Target touched, lockParam;                // dernier potard touche ; reglage montre par la ligne LOCK
    std::set<int> held;                       // pas tenus : tourner un potard les verrouille
    std::pair<int, int> heldFor { -1, -1 };
    bool wholeSong = false;
    float amount = 0.35f; // VARIER
    int side = 0;         // TRIG, LOCKS, LFO, ARP
    std::set<int> open;   // sous-racks et modules deplies
    std::function<void()> refresh;
    std::vector<BlockView> blocks; // blocs de la construction choisie
    void bind (Knob&, const BlockView&, int param);
    void sync (Knob&, Target); // valeur du pas tenu s'il est verrouille, sinon valeur du son
    void hold (int step);
    void showMixer (bool);
};

struct Part : Panel
{
    explicit Part (State& s) : st (s), lab (s.lab) {}

    State& st;
    Lab& lab;

    virtual void rebuild() {}

    virtual void tick() {}
};

struct Page : juce::Component
{
    explicit Page (State& s) : st (s), lab (s.lab) {}

    State& st;
    Lab& lab;

    virtual void rebuild() {}

    virtual void tick() {}
};

std::unique_ptr<Page> makeSearchPage (State&);
std::unique_ptr<Page> makeConstructPage (State&);
std::unique_ptr<Page> makeSequence (State&);
std::unique_ptr<Page> makeMacrosPage (State&);
std::unique_ptr<Page> makeArrangePage (State&);
// menu de tous les reglages verrouillables de la construction
void targetMenu (State&, juce::Component* at, Target now, bool none, std::function<void (Target)>);

std::unique_ptr<Part> makeTop (State&);
std::unique_ptr<Part> makeMidiMix (State&);
std::unique_ptr<Part> makeC9 (State&);
std::unique_ptr<Part> makeSession (State&);
std::unique_ptr<Part> makeMixer (State&);
std::unique_ptr<Part> makeGrid (State&);
std::unique_ptr<Part> makeBeatStep (State&);
std::unique_ptr<Part> makeBottom (State&);
std::unique_ptr<Part> makeStatus (State&);

class Root final : public juce::Component, private juce::Timer, private juce::ChangeListener
{
public:
    explicit Root (Lab&);
    ~Root() override;

    void paint (juce::Graphics& g) override { g.fillAll (col::back); }

    void refresh();
    void tickAll();
    bool keyPressed (const juce::KeyPress&) override;
    bool keyStateChanged (bool) override;
    State st;

private:
    // un potard tenu a la souris n'est jamais reconstruit sous la main
    void timerCallback() override
    {
        if (pending && ! juce::ModifierKeys::getCurrentModifiersRealtime().isAnyMouseButtonDown())
        {
            pending = false;
            refresh();
        }
        tickAll();
    }

    void changeListenerCallback (juce::ChangeBroadcaster*) override { pending = true; }

    bool pending = false, fillKey = false;
    std::vector<std::unique_ptr<Part>> parts;
    Part* mixer = nullptr; // par-dessus tout, sauf le bandeau et la ligne du bas
    Lab& lab;
};

void fileMenu (State&, juce::Component*);
} // namespace proteon::ui

class ProteonEditor final : public juce::AudioProcessorEditor
{
public:
    explicit ProteonEditor (ProteonProcessor&);
    ~ProteonEditor() override;
    void resized() override;

    void paint (juce::Graphics& g) override { g.fillAll (proteon::ui::col::back); }

    proteon::ui::Root root;

private:
    proteon::ui::Look look;
    juce::TooltipWindow tips;
};
