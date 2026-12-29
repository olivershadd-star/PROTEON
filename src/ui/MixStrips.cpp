// PROTEON - ANKS Labs
// Les tranches de la table de mixage : une piste, un retour, le master.
#include "MixStrips.h"

namespace proteon::ui
{
namespace
{
// La courbe des filtres d'une tranche
void paintTone (juce::Graphics& g, juce::Rectangle<float> r, const Tone& t, juce::Colour c)
{
    g.setColour (col::well);
    g.fillRect (r);
    g.setColour (juce::Colour (0xff2a262c));
    g.fillRect (r.getX(), r.getCentreY(), r.getWidth(), 1.0f);
    for (int i = 1; i < 3; ++i)
        g.fillRect (r.getX() + r.getWidth() * (float) i / 3, r.getY(), 1.0f, r.getHeight());
    juce::Path p;
    for (int i = 0; i <= 60; ++i)
    {
        const float x = (float) i / 60, f = 20 * std::pow (1000.0f, x); // 20 Hz a 20 kHz
        float db = t.low / (1 + std::pow (f / 240, 2.0f)) + t.high / (1 + std::pow (4200 / f, 2.0f))
                   + t.mid * std::exp (-std::pow (std::log2 (f / 1100) / 1.2f, 2.0f));
        if (t.cutsLow())
            db -= 10 * std::log10 (1 + std::pow (t.lowCut / f, 8.0f));
        if (t.cutsHigh())
            db -= 10 * std::log10 (1 + std::pow (f / t.highCut, 8.0f));
        const juce::Point<float> q (r.getX() + x * r.getWidth(),
            juce::jlimit (r.getY() + 1, r.getBottom() - 1, r.getCentreY() - db * r.getHeight() / 38));
        if (i == 0)
            p.startNewSubPath (q);
        else
            p.lineTo (q);
    }
    g.setColour (c);
    g.strokePath (p, juce::PathStrokeType (1.7f));
    g.setColour (juce::Colour (0xff332d33));
    g.drawRect (r, 1);
}
} // namespace

// ====================================================================== une piste
MixStrip::MixStrip (State& s, int t) : st (s), lab (s.lab), track (t)
{
    using Change = void (*) (Track&, float);
    auto knob = [this] (Knob& k, const ParamInfo& p, Change change)
    {
        setUp (
            *this, k, p, [this] { lab.remember ("mix"); },
            [this, change] (float v) { edit ([change, v] (Track& x) { change (x, v); }); });
    };
    knob (lines[0], knobInfo ("Gain", -30, 30, 0, "dB"),
        [] (Track& x, float v)
        {
            x.c->trimDb = v;
            x.autoTrim = false; // regle a la main : le calcul n'y touchera plus
        });
    knob (lines[1], knobInfo ("Graves", -15, 15, 0, "dB"), [] (Track& x, float v) { x.tone.low = v; });
    knob (lines[2], knobInfo ("Médium", -15, 15, 0, "dB"), [] (Track& x, float v) { x.tone.mid = v; });
    knob (lines[3], knobInfo ("Aigus", -15, 15, 0, "dB"), [] (Track& x, float v) { x.tone.high = v; });
    knob (lines[4], lowCutInfo, [] (Track& x, float v) { x.tone.lowCut = v; });
    knob (lines[5], highCutInfo, [] (Track& x, float v) { x.tone.highCut = v; });
    knob (reverb, knobInfo ("Réverbe", 0, 1, 0), [] (Track& x, float v) { x.sendA = v; });
    knob (delay, knobInfo ("Delay", 0, 1, 0), [] (Track& x, float v) { x.sendB = v; });
    knob (pan, knobInfo ("Pan", -1, 1, 0), [] (Track& x, float v) { x.pan = v; });
    for (auto* k : { &reverb, &delay })
    {
        k->radius = 12;
        k->valued = false;
        k->accent = col::amber;
    }
    keep.colour = solo.colour = col::amber;
    for (auto* b : { &mute, &solo, &keep, &add })
        addAndMakeVisible (b);
    fader.onStart = [this] { lab.remember ("mix"); };
    fader.onChange = [this] (float v) { edit ([v] (Track& x) { x.gainDb = v; }); };
    fader.onClearPeak = [this] { lab.core.hold[(size_t) track] = 0; };
    addAndMakeVisible (fader);
}

void MixStrip::edit (const std::function<void (Track&)>& f)
{
    if (! data().c)
        return;
    lab.setMix (track, f);
    rebuild();
}

void MixStrip::resized()
{
    for (int i = 0; i < 6; ++i)
        lines[(size_t) i].setBounds (6, 69 + i * 17, 78, 17);
    delay.setBounds (4, 173, 40, 44);
    reverb.setBounds (46, 173, 40, 44);
    pan.setBounds (5, 218, 80, 16);
    fader.setBounds (7, 232, 76, 236);
    mute.setBounds (8, 472, 23, 22);
    solo.setBounds (33, 472, 23, 22);
    keep.setBounds (58, 472, 23, 22);
    add.setBounds (28, 262, 34, 26);
}

void MixStrip::rebuild()
{
    const auto& t = data();
    const bool has = t.c != nullptr;
    for (auto* c : getChildren())
        c->setVisible (has != (c == &add));
    if (has)
    {
        const float v[6] = { t.c->trimDb, t.tone.low, t.tone.mid, t.tone.high, t.tone.lowCut, t.tone.highCut };
        for (size_t i = 0; i < 6; ++i)
            lines[i].update (v[i]);
        reverb.update (t.sendA);
        delay.update (t.sendB);
        pan.update (t.pan);
        mute.setOn (t.mute);
        solo.setOn (t.solo);
        keep.setOn (t.locked);
        fader.accent = t.c->source == SourceKind::Rx ? col::amber : col::red;
        fader.update (t.gainDb);
    }
    repaint();
}

void MixStrip::tick()
{
    const auto k = (size_t) track;
    if (data().c)
        fader.meter (lab.core.peaks[k * 2], lab.core.peaks[k * 2 + 1], lab.core.hold[k]);
}

void MixStrip::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
        trackMenu (st, track);
    else if (data().c)
        lab.select (track);
}

void MixStrip::paint (juce::Graphics& g)
{
    const auto& t = data();
    const bool chosen = t.c && lab.selected == track;
    const auto r = getLocalBounds().toFloat();
    const auto c = t.c && t.c->source == SourceKind::Rx ? col::amber : col::red;
    frame (g, r, 13, t.c ? (chosen ? col::redDark : col::panel) : col::well, chosen ? col::red : col::edge);
    if (t.c)
        accents (g, r, 13, c, 20);
    g.setColour (t.c ? (chosen ? col::hot : col::redText) : col::faint);
    g.setFont (title (15, Weight::Bold));
    g.drawText (String (track + 1).paddedLeft ('0', 2), 12, 6, 24, 20, juce::Justification::centredLeft);
    if (! t.c)
    {
        g.setFont (title (13, Weight::Medium));
        g.drawText ("libre", 0, 234, getWidth(), 20, juce::Justification::centred);
        return;
    }
    g.setColour (col::text);
    g.setFont (title (13));
    g.drawFittedText (t.name, 35, 6, 52, 20, juce::Justification::centredLeft, 1, 0.6f);
    paintTone (g, { 7, 31, 76, 34 }, t.tone, c);
    g.setColour (c.withAlpha (t.mute ? 0.3f : 1.0f));
    g.fillRect (12, 499, 66, 4);
}

// ====================================================================== un retour : reverbe ou delay
ReturnStrip::ReturnStrip (State& s, int k) : st (s), lab (s.lab), bus (k)
{
    using Change = void (*) (Tone&, float);
    auto knob = [this] (size_t i, const ParamInfo& p, Change change)
    {
        setUp (
            *this, lines[i], p, [this] { lab.remember ("mix"); },
            [this, change] (float v)
            {
                lab.setBus (bus, [change, v] (BusState& b) { change (b.tone, v); });
                repaint();
            });
    };
    knob (0, knobInfo ("Graves", -15, 15, 0, "dB"), [] (Tone& t, float v) { t.low = v; });
    knob (1, knobInfo ("Médium", -15, 15, 0, "dB"), [] (Tone& t, float v) { t.mid = v; });
    knob (2, knobInfo ("Aigus", -15, 15, 0, "dB"), [] (Tone& t, float v) { t.high = v; });
    knob (3, lowCutInfo, [] (Tone& t, float v) { t.lowCut = v; });
    knob (4, highCutInfo, [] (Tone& t, float v) { t.highCut = v; });
    fader.accent = col::hot;
    fader.onStart = [this] { lab.remember ("mix"); };
    fader.onChange = [this] (float v) { lab.setBus (bus, [v] (BusState& b) { b.db = v; }); };
    fader.onClearPeak = [this] { lab.core.returnHold[(size_t) bus] = 0; };
    addAndMakeVisible (fader);
    addAndMakeVisible (set);
}

void ReturnStrip::resized()
{
    for (int i = 0; i < 5; ++i)
        lines[(size_t) i].setBounds (6, 69 + i * 17, 78, 17);
    set.setBounds (8, 472, 73, 22);
    fader.setBounds (7, 232, 76, 236);
}

void ReturnStrip::rebuild()
{
    const auto& b = lab.project.buses[(size_t) bus];
    const float v[5] = { b.tone.low, b.tone.mid, b.tone.high, b.tone.lowCut, b.tone.highCut };
    for (size_t i = 0; i < 5; ++i)
        lines[i].update (v[i]);
    fader.update (b.db);
    repaint();
}

void ReturnStrip::tick()
{
    const auto k = (size_t) bus;
    fader.meter (lab.core.returnPeaks[k * 2], lab.core.returnPeaks[k * 2 + 1], lab.core.returnHold[k]);
}

void ReturnStrip::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    const auto& b = lab.project.buses[(size_t) bus];
    frame (g, r, 13, col::panel, col::edge);
    accents (g, r, 13, col::hot, 20);
    g.setColour (col::amberText);
    g.setFont (title (15, Weight::Bold));
    g.drawText ("R" + String (bus + 1), 12, 6, 24, 20, juce::Justification::centredLeft);
    g.setColour (col::text);
    g.setFont (title (12.5f));
    g.drawFittedText (
        bus == 0 ? U8 ("Réverbe") : String ("Delay"), 34, 6, 52, 20, juce::Justification::centredLeft, 1, 0.7f);
    paintTone (g, { 7, 31, 76, 34 }, b.tone, col::hot);
    if (const auto* i = findInfo ("rx." + b.type))
    {
        g.setColour (col::dim);
        g.setFont (body (12));
        g.drawFittedText (i->title, 6, 172, 78, 34, juce::Justification::centred, 2, 0.8f);
    }
    g.setColour (col::hot);
    g.fillRect (12, 499, 66, 4);
}

// ====================================================================== le master
MasterStrip::MasterStrip (State& s) : st (s), lab (s.lab)
{
    using Change = void (*) (Tone&, float);
    static const Change changes[] = { [] (Tone& t, float v) { t.low = v; }, [] (Tone& t, float v) { t.mid = v; },
        [] (Tone& t, float v) { t.high = v; } };
    static const char* const names[] = { "Graves", "Médium", "Aigus" };
    for (size_t i = 0; i < 3; ++i)
    {
        setUp (
            *this, tone[i], knobInfo (names[i], -15, 15, 0, "dB"), [this] { lab.remember ("mix"); },
            [this, f = changes[i]] (float v)
            {
                lab.setMasterSettings ([f, v] (Project& p) { f (p.masterTone, v); });
                repaint();
            });
        tone[i].radius = 16;
    }
    fader.onStart = [this] { lab.remember ("mix"); };
    fader.onChange = [this] (float v) { lab.setMaster (v); };
    fader.onClearPeak = [this] { lab.core.masterHold = 0; };
    addAndMakeVisible (fader);
}

void MasterStrip::resized()
{
    const int w = (getWidth() - 12) / 3;
    for (int i = 0; i < 3; ++i)
        tone[(size_t) i].setBounds (6 + i * w, 96, w, 68);
    fader.setBounds (8, 158, getWidth() - 14, 350);
}

void MasterStrip::rebuild()
{
    const auto& p = lab.project;
    const float v[] = { p.masterTone.low, p.masterTone.mid, p.masterTone.high };
    for (size_t i = 0; i < 3; ++i)
        tone[i].update (v[i]);
    fader.update (p.masterDb);
    repaint();
}

void MasterStrip::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    frame (g, r, 16, juce::Colour (0xff1a1115), col::red);
    accents (g, r, 16, col::red, 60);
    g.setColour (col::text);
    g.setFont (title (16, Weight::Bold));
    g.drawText ("MASTER", 16, 6, 120, 22, juce::Justification::centredLeft);
    paintTone (g, { 12, 34, r.getWidth() - 24, 54 }, lab.project.masterTone, col::redText);
}
} // namespace proteon::ui
