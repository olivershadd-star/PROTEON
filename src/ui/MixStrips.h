// PROTEON - ANKS Labs
// Les tranches de la table de mixage : une piste, un retour, le master.
#pragma once
#include "Editor.h"
#include "Fader.h"

namespace proteon::ui
{
constexpr int kStripW = 90, kStripH = 514;

inline ParamInfo knobInfo (const char* name, float lo, float hi, float def, const char* unit = "", float skew = 1)
{
    ParamInfo p;
    p.name = U8 (name);
    p.min = lo;
    p.max = hi;
    p.def = def;
    p.unit = unit;
    p.skew = skew;
    if (p.unit == "Hz")
        p.rest = "non"; // un coupe-bas ou un coupe-haut grand ouvert
    return p;
}

inline const ParamInfo lowCutInfo = knobInfo ("Bas", Tone::kLowest, 1000, Tone::kLowest, "Hz", 0.33f),
                       highCutInfo = knobInfo ("Haut", 1000, Tone::kHighest, Tone::kHighest, "Hz", 0.44f);

// Une ligne « nom ... valeur » qui se regle comme un potard
struct LineKnob final : Knob
{
    void paint (juce::Graphics& g) override
    {
        const bool live = hover || dragging;
        if (live)
        {
            g.setColour (col::raised);
            g.fillRect (getLocalBounds());
        }
        g.setColour (live ? col::text : col::dim);
        g.setFont (body (11.5f));
        g.drawText (info.shown(), 2, 0, 36, getHeight(), juce::Justification::centredLeft);
        g.setColour (value == info.def ? col::dim : col::text);
        g.setFont (title (11.5f, Weight::Medium));
        g.drawFittedText (
            textOf (value), 34, 0, getWidth() - 36, getHeight(), juce::Justification::centredRight, 1, 0.7f);
    }
};

// Une piste a gauche, centre, droite
struct PanSlider final : Knob
{
    void paint (juce::Graphics& g) override
    {
        const float w = (float) getWidth() - 12, y = (float) getHeight() / 2, x = 6 + w * info.toNorm (value);
        g.setColour (juce::Colour (0xff4a424a));
        g.fillRect (6.0f, y - 0.7f, w, 1.4f);
        g.fillRect (6 + w / 2 - 0.7f, y - 5, 1.4f, 10.0f);
        g.setColour (hover || dragging ? juce::Colours::white : col::hot);
        g.fillRect (x - 3, y - 6, 6.0f, 12.0f);
    }
};

inline void setUp (juce::Component& owner, Knob& k, const ParamInfo& i, std::function<void()> start,
    std::function<void (float)> change)
{
    k.set (i, i.def);
    k.onStart = std::move (start);
    k.onChange = std::move (change);
    owner.addAndMakeVisible (k);
}

// une piste
struct MixStrip final : juce::Component
{
    State& st;
    Lab& lab;
    const int track;
    std::array<LineKnob, 6> lines; // gain, graves, medium, aigus, coupe-bas, coupe-haut
    Knob reverb, delay;
    PanSlider pan;
    Btn mute { "M", [this] { edit ([] (Track& t) { t.mute = ! t.mute; }); }, "Muet" },
        solo { "S", [this] { edit ([] (Track& t) { t.solo = ! t.solo; }); }, "Solo" },
        keep { Icon::Lock, [this] { edit ([] (Track& t) { t.locked = ! t.locked; }); },
            U8 ("Garder cette piste : TIRER n'y touche plus") },
        add { Icon::Plus, [this] { addTrackMenu (st, &add); }, "Ajouter une piste" };
    Fader fader;
    MixStrip (State& s, int t);

    Track& data() const { return lab.project.tracks[(size_t) track]; }

    void edit (const std::function<void (Track&)>& f);
    void resized() override;
    void rebuild();
    void tick();
    void mouseDown (const juce::MouseEvent& e) override;
    void paint (juce::Graphics& g) override;
};

// un retour : reverbe ou delay
struct ReturnStrip final : juce::Component
{
    State& st;
    Lab& lab;
    const int bus;
    std::array<LineKnob, 5> lines;
    Btn set { U8 ("Régler"),
        [this]
        {
            st.pageM = 1;
            st.refresh();
        },
        U8 ("Les réglages de cet effet, dans Voix & Master") };
    Fader fader;
    ReturnStrip (State& s, int k);
    void resized() override;
    void rebuild();
    void tick();
    void paint (juce::Graphics& g) override;
};

// le master
struct MasterStrip final : juce::Component
{
    State& st;
    Lab& lab;
    std::array<Knob, 3> tone;
    Fader fader { true };
    explicit MasterStrip (State& s);
    void resized() override;
    void rebuild();

    void tick() { fader.meter (lab.core.masterPeak[0], lab.core.masterPeak[1], lab.core.masterHold); }

    void paint (juce::Graphics& g) override;
};
} // namespace proteon::ui
