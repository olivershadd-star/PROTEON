// PROTEON - ANKS Labs
// Pieces communes de l'interface : couleurs, potard, bouton, panneau.
#pragma once
#include "../lab/Lab.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_gui_extra/juce_gui_extra.h>

namespace proteon::ui
{
namespace col
{
const juce::Colour back { 0xff0a0a0c }, panel { 0xff121215 }, well { 0xff0d0d10 }, raised { 0xff1b1b1f },
    line { 0xff2c2c31 }, lineHi { 0xff45454c }, red { 0xffc5272f }, redHi { 0xffe8434a }, redDim { 0xff5a191d },
    amber { 0xfff2b04b }, amberDim { 0xff6b4f26 }, text { 0xffece9e3 }, dim { 0xff9a9892 }, faint { 0xff5f5e5b };
}

juce::Font font (float size, bool bold = false);
juce::Font titleFont (float size);

struct Knob : juce::Component, juce::SettableTooltipClient
{
    ParamInfo info;
    float value = 0;
    bool compact = false, showValue = false, automated = false;
    bool locked = false; // valeur propre au pas tenu
    bool centre = false;
    bool written = false;              // la valeur est toujours ecrite, au-dessus du nom (table de mixage)
    std::function<String (float)> say; // facon d'ecrire la valeur, sinon celle du reglage
    String tag;                        // valeur ecrite au milieu, lettre du potard (page sequence)
    juce::Colour accent = col::redHi;
    std::function<void()> onStart;
    std::function<void (float)> onChange;
    std::function<void (juce::PopupMenu&)> extendMenu; // identifiants >= 100
    std::function<void (int)> onMenu;

    String textOf (float v) const { return say ? say (v) : info.text (v); }

    void set (const ParamInfo& i, float v)
    {
        info = i;
        value = v;
        setTooltip (i.name + " : " + textOf (v));
        repaint();
    }

    void update (float v)
    {
        if (v != value)
        {
            value = v;
            setTooltip (info.name + " : " + textOf (v));
            repaint();
        }
    }

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

    void mouseEnter (const juce::MouseEvent&) override
    {
        hover = true;
        repaint();
    }

    void mouseExit (const juce::MouseEvent&) override
    {
        hover = false;
        repaint();
    }

    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    void change (float v);
    void menu();
    bool hover = false, dragging = false;
    float startNorm = 0;
    juce::uint32 lastWheel = 0;
};

struct Btn : juce::Component, juce::SettableTooltipClient
{
    Btn() = default;

    Btn (const String& t, std::function<void()> f, const String& tip = {}) : text (t), onClick (std::move (f))
    {
        setTooltip (tip);
    }

    String text;
    juce::Path icon;
    std::function<void()> onClick, onRight;
    bool on = false, flat = false, menu = false;
    juce::Colour onColour = col::red;
    float size = 13;

    void setOn (bool b)
    {
        if (b != on)
        {
            on = b;
            repaint();
        }
    }

    void setText (const String& t)
    {
        if (t != text)
        {
            text = t;
            repaint();
        }
    }

    void paint (juce::Graphics&) override;

    void mouseDown (const juce::MouseEvent&) override { repaint(); }

    void mouseUp (const juce::MouseEvent& e) override
    {
        repaint();
        if (! getLocalBounds().contains (e.getPosition()))
            return;
        if (e.mods.isPopupMenu())
        {
            if (onRight)
                onRight();
        }
        else if (onClick)
            onClick();
    }

    void mouseEnter (const juce::MouseEvent&) override { repaint(); }

    void mouseExit (const juce::MouseEvent&) override { repaint(); }
};

struct Panel : juce::Component
{
    String title, subtitle;
    int header = 36;
    void paint (juce::Graphics&) override;
};

void frame (juce::Graphics&, juce::Rectangle<float>, juce::Colour fill, juce::Colour edge);
juce::String letter (int v);

struct Look : juce::LookAndFeel_V4
{
    Look();

    juce::Font getPopupMenuFont() override { return font (15); }

    juce::Font getTextButtonFont (juce::TextButton&, int) override { return font (14); }

    juce::Font getAlertWindowMessageFont() override { return font (15); }

    juce::Font getAlertWindowTitleFont() override { return font (17, true); }
};
} // namespace proteon::ui
