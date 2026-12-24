// PROTEON - ANKS Labs
// Un volume de la table de mixage : longue course, mesure, chiffre qu'on peut taper, crete.
#pragma once
#include "Ui.h"

namespace proteon::ui
{
String decibels (float db); // "-3,5", "-∞"

class Fader final : public juce::Component, public juce::SettableTooltipClient
{
public:
    Fader();
    void update (float db);                              // valeur venue du projet
    void meter (float left, float right, float highest); // niveaux entendus, plus forte crete

    std::function<void()> onStart; // avant un changement (annulation)
    std::function<void (float)> onChange;
    std::function<void()> onClearPeak;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    // la course : la moitie haute pour -12 a +6 dB, la ou se fait le mixage
    static float placeOf (float db); // 0 en haut, 1 en bas
    static float dbAt (float place);

private:
    juce::Rectangle<float> track() const;

    juce::Rectangle<int> box() const { return { 2, getHeight() - 36, getWidth() - 4, 21 }; }

    void change (float db);
    void type();
    void paintMeter (juce::Graphics&) const;
    void paintScale (juce::Graphics&) const;

    float value = 0, place = 0; // place : precise, pendant un geste
    int lastY = 0;
    bool dragging = false, typing = false;
    juce::uint32 lastWheel = 0;
    std::array<float, 2> level {};
    float peak = 0;
    std::unique_ptr<juce::TextEditor> editor;
};
} // namespace proteon::ui
