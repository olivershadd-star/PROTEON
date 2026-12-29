// PROTEON - ANKS Labs
// L'ecran unique de PROTEON : le plan de MODULAR (1880 x 960), avec les commandes de tirage de RANDOMIZER X.
#pragma once
#include "Ui.h"
#include "../app/Processor.h"
#include <set>

namespace proteon::ui
{
enum class View // ce qu'on voit au centre
{
    Rack,
    Kinetakt,
    Draw,
    Song
};

enum PageA // onglets de l'ecran A ; paModule n'en est pas un : tous les reglages d'un module
{
    paDraw,
    paVoice,
    paOsc,
    paZcr,
    paWave,
    paLibrary,
    paProjects,
    paModule
};

enum PageB // onglets de l'ecran B ; pbMore : la suite de l'ecran A
{
    pbSheet,
    pbMix,
    pbShape,
    pbPitch,
    pbLife,
    pbFreeze,
    pbMore
};

struct State // ce que l'ecran retient, sans rapport avec le son
{
    explicit State (Lab& l) : lab (l) {}

    Lab& lab;
    View view = View::Rack;
    bool mixing = false, choosing = false; // la table de mixage ; le menu des modules
    int chooseId = 0, chooseAt = -1;       // module a remplacer (0 : un nouveau), place dans la chaine
    int chooseFilter = 0;                  // 0 : tout, 1 : MODULAR, 2 : RANDOMIZER X, 3 : sous-racks
    int pageA = paDraw, pageB = pbSheet, detail = 0, voiceBlock = 0;
    int pageM = 0;            // onglet de Voix & Master
    int firstTrack = 0;       // premiere des huit pistes visibles
    int firstRow = 0;         // premiere rangee de deux modules
    std::map<int, int> facet; // sous-rack : 0 = ses commandes principales, n = la brique n
    int brush = 0;            // variante peinte dans le morceau, -1 = gomme
    int stepPage = 0, step = 0;
    int drawMacro = 0;         // vue DESSIN : 0 a 7, ou 8 = l'automation d'un reglage
    Target lane;               // cette automation
    Target touched, lockParam; // dernier potard touche ; reglage montre par la ligne LOCK
    std::set<int> held;        // pas tenus : tourner un potard les verrouille
    std::pair<int, int> heldFor { -1, -1 };
    bool wholeSong = false; // VARIER : tout le morceau
    float amount = 0.35f;
    int side = 0; // LFO, ARP, SEQUENCE
    std::function<void()> refresh;
    std::vector<BlockView> blocks; // blocs de la construction choisie, briques des sous-racks comprises

    // ---- ou aller
    void show (View);
    void showMixer (bool);
    void showA (int page);
    void showB (int page);
    void showSource();        // les ecrans de la source de cette piste
    void showModule (int id); // tous les reglages d'un module sur les deux ecrans
    void choose (int id, int at, int filter = 0);
    void showStep (int step);
    int lastRow() const; // derniere rangee du rack qu'on peut mettre en haut
    void rollRack (int rows);

    // ---- un reglage, quel que soit l'endroit ou on le tourne
    const BlockView* block (int id) const;
    void start (Target);
    void change (Target, const ParamInfo&, float value);
    void extend (juce::PopupMenu&, Target) const; // identifiants >= 100
    void chosen (Target, int item);
    void bind (Knob&, const BlockView&, int param);
    void sync (Knob&, Target); // valeur du pas tenu s'il est verrouille, sinon valeur du son
    float seen (Target, const ParamInfo&, bool& locked) const;
    void hold (int step);
    void later() const; // rafraichit une fois le geste en cours termine
};

struct Part : juce::Component
{
    explicit Part (State& s) : st (s), lab (s.lab) {}

    State& st;
    Lab& lab;

    virtual void rebuild() {} // le projet ou la page a change

    virtual void tick() {} // 25 fois par seconde

    Track& track (int t) const { return lab.project.tracks[(size_t) t]; }
};

using PartPtr = std::unique_ptr<Part>;

PartPtr makeBrand (State&);              // logo, potards directs, etat
PartPtr makeScreen (State&, int screen); // 0 : ecran A, 1 : ecran B, 2 : Voix & Master
PartPtr makeCore (State&);               // le noyau : TIRER
PartPtr makeTracks (State&);
PartPtr makeNav (State&); // onglets des vues et chaine
PartPtr makeRack (State&);
PartPtr makeChooser (State&);
PartPtr makeKinetakt (State&);
PartPtr makeDraw (State&);
PartPtr makeSong (State&);
PartPtr makeStrip (State&); // transport et 16 pas
PartPtr makeMacros (State&);
PartPtr makeMixer (State&);

// menus partages
void targetMenu (State&, juce::Component* at, Target now, bool none, std::function<void (Target)>);
void trackMenu (State&, int track);
std::function<void (int)> moduleMenu (State&, int id, int place); // ce que fait le menu d'un module
void addTrackMenu (State&, juce::Component* at);
void styleMenu (State&, juce::Component* at);
void sourceMenu (State&, juce::Component* at);
void generateMenu (State&, juce::Component* at);
void fileMenu (State&, juce::Component* at);
void optionsMenu (State&, juce::Component* at);
void saveFile (State&, juce::Component* at); // Ctrl+S

// dessins partages
void paintWave (juce::Graphics&, juce::Rectangle<float>, const AssetPtr&, int bars);
void paintPattern (juce::Graphics&, juce::Rectangle<float>, const Pattern&);
void paintArt (juce::Graphics&, juce::Rectangle<float>, const BlockView&, const std::function<float (int)>& norm);

class Root final : public juce::Component, private juce::Timer, private juce::ChangeListener
{
public:
    explicit Root (Lab&);
    ~Root() override;
    void paint (juce::Graphics&) override;
    void refresh();
    void tickAll();
    bool keyPressed (const juce::KeyPress&) override;
    bool keyStateChanged (bool) override;
    State st;
    static constexpr int kWidth = 1880, kHeight = 960;

private:
    struct Placed
    {
        PartPtr part;
        std::function<bool()> visible; // nul : toujours
    };

    // un potard tenu a la souris n'est jamais redessine sous la main
    void timerCallback() override
    {
        if (pending && ! juce::ModifierKeys::getCurrentModifiersRealtime().isAnyMouseButtonDown())
            refresh();
        tickAll();
    }

    void changeListenerCallback (juce::ChangeBroadcaster*) override { pending = true; }

    bool pending = false, fillKey = false;
    std::vector<Placed> parts;
    Part* strip = nullptr;
    Lab& lab;
};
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
