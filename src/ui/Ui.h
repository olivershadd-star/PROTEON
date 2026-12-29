// PROTEON - ANKS Labs
// Pieces communes de l'ecran : couleurs, polices, potard, case de valeur, bouton, panneau a coins coupes.
#pragma once
#include "../lab/Lab.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_gui_extra/juce_gui_extra.h>

namespace proteon::ui
{
namespace col
{
const juce::Colour back { 0xff0a0a0d }, panel { 0xff121217 }, well { 0xff0d0d11 }, raised { 0xff1b1b22 },
    edge { 0xff322c33 }, line { 0xff3d353c }, lineHi { 0xff574b54 }, text { 0xffece5d9 }, dim { 0xffaaa09b },
    faint { 0xff7d747a }, hot { 0xfffff3df };
const juce::Colour red { 0xffe33d49 }, redText { 0xffff6670 }, redFill { 0xffb32a35 }, redDark { 0xff24141a };
const juce::Colour amber { 0xffffb347 }, amberText { 0xffffc470 }, glass { 0xff150f07 }, glassLine { 0xff6a4a1a },
    glassRow { 0xff3b2a10 }, glassTab { 0xffd89a43 };

juce::Colour of (Origin);     // rouge = MODULAR, ambre = RANDOMIZER X
juce::Colour textOf (Origin); // la meme, lisible en petit
juce::Colour variant (int);   // une couleur par variante A a H
} // namespace col

enum class Weight
{
    Medium,
    Semi,
    Bold
};

juce::Font body (float size, bool semi = false);      // libelles
juce::Font title (float size, Weight = Weight::Semi); // titres, chiffres, boutons
juce::Font mono (float size);                         // ecrans ambre
float widthOf (const juce::Font&, const String&);

juce::Path cut (juce::Rectangle<float>, float corner = 18); // coins coupes a la pente du logo ANKS
juce::Path logo (float x, float y, float height);
void frame (juce::Graphics&, juce::Rectangle<float>, float corner, juce::Colour fill, juce::Colour edge);
void accents (juce::Graphics&, juce::Rectangle<float>, float corner, juce::Colour, float length = 46);
void glass (juce::Graphics&, juce::Rectangle<float>); // un ecran ambre
void segments (juce::Graphics&, juce::Rectangle<float>, float amount, int count, juce::Colour, bool vertical = false,
    bool hotTop = true);
String letter (int variant);
String decibels (float db); // "-3,5", "-∞"

enum class Icon
{
    None,
    Play,
    Stop,
    Up,
    Down,
    Left,
    Right,
    Lock,
    Undo,
    Redo,
    Folder,
    Gear,
    More,
    Pen,
    Close,
    Plus,
    Caret,
    Metronome,
    Help
};
void icon (juce::Graphics&, Icon, juce::Rectangle<float>, juce::Colour);

// Un potard : anneau de segments, nom au-dessus, valeur en dessous
struct Knob : juce::Component, juce::SettableTooltipClient
{
    ParamInfo info;
    float value = 0;
    float radius = 21;
    bool named = true, valued = true;  // le nom et la valeur sont ecrits
    bool automated = false;            // une courbe le bouge
    bool locked = false;               // valeur propre au pas tenu
    float ghost = -1;                  // position du moment d'un reglage qui bouge tout seul, 0 a 1
    std::function<String (float)> say; // facon d'ecrire la valeur, sinon celle du reglage
    juce::Colour accent = col::red;
    std::function<void()> onStart;
    std::function<void (float)> onChange;
    std::function<void (juce::PopupMenu&)> extendMenu; // identifiants >= 100
    std::function<void (int)> onMenu;

    String textOf (float v) const { return say ? say (v) : info.text (v); }

    bool empty() const { return info.name.isEmpty(); }

    void set (const ParamInfo& i, float v);
    void update (float v);
    void setGhost (float);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    void mouseEnter (const juce::MouseEvent&) override { over (true); }

    void mouseExit (const juce::MouseEvent&) override { over (false); }

protected:
    void change (float v);
    void over (bool);
    void choose(); // menu des choix d'un reglage a crans nommes
    void menu();
    bool hover = false, dragging = false;
    float startNorm = 0;
    juce::uint32 lastWheel = 0;
};

// Les memes gestes qu'un potard, dans une petite case
struct ValueBox final : Knob
{
    void paint (juce::Graphics&) override;
    float size = 12.5f;
    bool strong = false; // le tempo
};

struct Btn : juce::Component, juce::SettableTooltipClient
{
    Btn() = default;

    Btn (const String& t, std::function<void()> f, const String& tip = {}) : text (t), onClick (std::move (f))
    {
        setTooltip (tip);
    }

    Btn (Icon i, std::function<void()> f, const String& tip = {}) : icon (i), onClick (std::move (f))
    {
        setTooltip (tip);
    }

    String text;
    Icon icon = Icon::None;
    std::function<void()> onClick, onRight;
    bool on = false, menu = false; // menu : une fleche a droite
    bool slanted = false;          // onglet penche
    juce::Colour colour = col::red;
    juce::Colour under; // trait de couleur sous le bouton
    float size = 11.5f;

    void setOn (bool);
    void setText (const String&);
    void paint (juce::Graphics&) override;
    void mouseUp (const juce::MouseEvent&) override;

    void mouseDown (const juce::MouseEvent&) override { repaint(); }

    void mouseEnter (const juce::MouseEvent&) override { repaint(); }

    void mouseExit (const juce::MouseEvent&) override { repaint(); }

    void enablementChanged() override { repaint(); }
};

// Un petit interrupteur avec son nom
struct Switch final : Btn
{
    using Btn::Btn;
    void paint (juce::Graphics&) override;

    int wanted() const { return 30 + (int) std::ceil (widthOf (title (11), text)); }
};

struct Look : juce::LookAndFeel_V4
{
    Look();

    juce::Font getPopupMenuFont() override { return body (15); }

    juce::Font getTextButtonFont (juce::TextButton&, int) override { return title (13); }

    juce::Font getAlertWindowMessageFont() override { return body (16); }

    juce::Font getAlertWindowTitleFont() override { return title (18); }

    juce::Font getLabelFont (juce::Label& l) override { return l.getFont(); }
};

void ask (const String& title, const String& message, const String& now, std::function<void (String)>); // taper un nom
} // namespace proteon::ui
