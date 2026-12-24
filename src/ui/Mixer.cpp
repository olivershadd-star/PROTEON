// PROTEON - ANKS Labs
// La table de mixage en grand : une tranche par piste, les deux retours, le master et son limiteur.
#include "Editor.h"
#include "Fader.h"

namespace proteon::ui
{
namespace
{
ParamInfo knobInfo (const char* name, float lo, float hi, float def, float skew = 1)
{
    ParamInfo p;
    p.name = U8 (name);
    p.min = lo;
    p.max = hi;
    p.def = def;
    p.skew = skew;
    return p;
}

String hertz (float hz)
{
    if (hz <= Tone::kLowest * 1.02f || hz >= Tone::kHighest * 0.98f)
        return "non";
    return hz < 1000 ? String (juce::roundToInt (hz)) + " Hz"
                     : String (hz / 1000, 1).replaceCharacter ('.', ',') + " kHz";
}

String side (float pan)
{
    const int n = juce::roundToInt (std::abs (pan) * 100);
    return n == 0 ? String ("centre") : (pan < 0 ? "G " : "D ") + String (n);
}

String percent (float x)
{
    return String (juce::roundToInt (x * 100)) + " %";
}

const ParamInfo lowCutInfo = knobInfo ("COUPE-BAS", Tone::kLowest, 1000, Tone::kLowest, 0.33f),
                highCutInfo = knobInfo ("COUPE-HAUT", 1000, Tone::kHighest, Tone::kHighest, 0.44f);

// Un potard de la table : petit, valeur ecrite
void setUp (juce::Component& owner, Knob& k, const ParamInfo& i, std::function<String (float)> say,
    std::function<void()> start, std::function<void (float)> change)
{
    k.written = k.compact = true;
    k.say = std::move (say);
    k.set (i, i.def);
    k.onStart = std::move (start);
    k.onChange = std::move (change);
    owner.addAndMakeVisible (k);
}
} // namespace

// ====================================================================== une piste
struct MixStrip final : juce::Component
{
    State& st;
    Lab& lab;
    const int track;
    // gain, coupe-bas, graves, medium, aigus, pan, reverbe, delay
    std::array<Knob, 8> knobs;
    Btn solo { "S", [this] { edit ([] (Track& t) { t.solo = ! t.solo; }); }, "Solo" },
        mute { "M", [this] { edit ([] (Track& t) { t.mute = ! t.mute; }); }, "Muet" };
    Fader fader;

    MixStrip (State& s, int t) : st (s), lab (s.lab), track (t)
    {
        using Change = void (*) (Track&, float);
        auto knob = [this] (size_t i, const ParamInfo& p, std::function<String (float)> say, Change change)
        {
            setUp (
                *this, knobs[i], p, std::move (say), [this] { lab.remember ("mix"); },
                [this, change] (float v) { edit ([change, v] (Track& x) { change (x, v); }); });
        };
        knob (0, knobInfo ("GAIN", -30, 30, 0), decibels, [] (Track& x, float v)
            {
                x.c->trimDb = v;
                x.autoTrim = false; // regle a la main : le calcul n'y touchera plus
            });
        knob (1, lowCutInfo, hertz, [] (Track& x, float v) { x.tone.lowCut = v; });
        knob (2, knobInfo ("GRAVES", -15, 15, 0), decibels, [] (Track& x, float v) { x.tone.low = v; });
        knob (3, knobInfo ("MÉDIUM", -15, 15, 0), decibels, [] (Track& x, float v) { x.tone.mid = v; });
        knob (4, knobInfo ("AIGUS", -15, 15, 0), decibels, [] (Track& x, float v) { x.tone.high = v; });
        knob (5, knobInfo ("PAN", -1, 1, 0), side, [] (Track& x, float v) { x.pan = v; });
        knob (6, knobInfo ("RÉVERBE", 0, 1, 0), percent, [] (Track& x, float v) { x.sendA = v; });
        knob (7, knobInfo ("DELAY", 0, 1, 0), percent, [] (Track& x, float v) { x.sendB = v; });
        for (size_t i : { 1, 6, 7 })
            knobs[i].accent = col::amber;
        solo.size = mute.size = 11;
        solo.onColour = col::amber;
        addAndMakeVisible (solo);
        addAndMakeVisible (mute);
        fader.onStart = [this] { lab.remember ("mix"); };
        fader.onChange = [this] (float v) { edit ([v] (Track& x) { x.gainDb = v; }); };
        fader.onClearPeak = [this] { lab.core.hold[(size_t) track] = 0; };
        addAndMakeVisible (fader);
    }

    Track& data() const { return lab.project.tracks[(size_t) track]; }

    void edit (const std::function<void (Track&)>& f)
    {
        if (! data().c)
            return;
        lab.setMix (track, f);
        rebuild();
    }

    void resized() override
    {
        const int half = getWidth() / 2;
        for (int i = 0; i < 8; ++i)
            knobs[(size_t) i].setBounds (1 + (i % 2) * half, 42 + (i / 2) * 56, half - 1, 53);
        solo.setBounds (half - 29, 268, 26, 20);
        mute.setBounds (half + 3, 268, 26, 20);
        fader.setBounds (2, 293, getWidth() - 4, getHeight() - 297);
    }

    void rebuild()
    {
        const auto& t = data();
        const bool has = t.c != nullptr;
        for (auto& k : knobs)
            k.setVisible (has);
        solo.setVisible (has);
        mute.setVisible (has);
        fader.setVisible (has);
        if (has)
        {
            const float v[8] = { t.c->trimDb, t.tone.lowCut, t.tone.low, t.tone.mid, t.tone.high, t.pan, t.sendA,
                t.sendB };
            for (size_t i = 0; i < 8; ++i)
                knobs[i].update (v[i]);
            solo.setOn (t.solo);
            mute.setOn (t.mute);
            fader.update (t.gainDb);
        }
        repaint();
    }

    void tick()
    {
        const auto k = (size_t) track;
        if (data().c)
            fader.meter (lab.core.peaks[k * 2], lab.core.peaks[k * 2 + 1], lab.core.hold[k]);
    }

    void mouseDown (const juce::MouseEvent&) override
    {
        if (data().c)
            lab.select (track);
    }

    void paint (juce::Graphics& g) override
    {
        const auto& t = data();
        const bool chosen = t.c && lab.selected == track;
        frame (g, getLocalBounds().toFloat(), col::well, chosen ? col::red : col::line);
        if (chosen)
        {
            g.setGradientFill ({ col::redDim, 0, 0, col::redDim.withAlpha (0.0f), 0, 60, false });
            g.fillRect (1, 1, getWidth() - 2, 60);
        }
        g.setColour (t.c ? col::text : col::faint);
        g.setFont (titleFont (15));
        g.drawText (String (track + 1).paddedLeft ('0', 2), 7, 4, 40, 17, juce::Justification::left);
        g.setFont (font (11, true));
        g.drawText (t.c ? t.name : U8 ("—"), 7, 21, getWidth() - 10, 15, juce::Justification::left);
    }
};

// ====================================================================== un retour : reverbe ou delay
struct ReturnStrip final : juce::Component
{
    State& st;
    Lab& lab;
    const int bus;
    Knob low, high;
    Fader fader;

    ReturnStrip (State& s, int k) : st (s), lab (s.lab), bus (k)
    {
        auto start = [this] { lab.remember ("mix"); };
        setUp (*this, low, lowCutInfo, hertz, start,
            [this] (float v) { lab.setBus (bus, [v] (BusState& b) { b.tone.lowCut = v; }); });
        setUp (*this, high, highCutInfo, hertz, start,
            [this] (float v) { lab.setBus (bus, [v] (BusState& b) { b.tone.highCut = v; }); });
        low.accent = high.accent = col::amber;
        fader.onStart = start;
        fader.onChange = [this] (float v) { lab.setBus (bus, [v] (BusState& b) { b.db = v; }); };
        fader.onClearPeak = [this] { lab.core.returnHold[(size_t) bus] = 0; };
        addAndMakeVisible (fader);
    }

    void resized() override
    {
        const int half = getWidth() / 2;
        low.setBounds (1, 42, half - 1, 53);
        high.setBounds (half, 42, half - 1, 53);
        fader.setBounds (2, 293, getWidth() - 4, getHeight() - 297);
    }

    void rebuild()
    {
        const auto& b = lab.project.buses[(size_t) bus];
        low.update (b.tone.lowCut);
        high.update (b.tone.highCut);
        fader.update (b.db);
        repaint();
    }

    void tick()
    {
        const auto k = (size_t) bus;
        fader.meter (lab.core.returnPeaks[k * 2], lab.core.returnPeaks[k * 2 + 1], lab.core.returnHold[k]);
    }

    void paint (juce::Graphics& g) override
    {
        frame (g, getLocalBounds().toFloat(), col::well, col::amberDim);
        g.setColour (col::amber);
        g.setFont (titleFont (15));
        g.drawText (bus == 0 ? "A" : "B", 7, 4, 40, 17, juce::Justification::left);
        g.setColour (col::text);
        g.setFont (font (11, true));
        g.drawText (
            bus == 0 ? U8 ("RÉVERBE") : String ("DELAY"), 7, 21, getWidth() - 10, 15, juce::Justification::left);
    }
};

// ====================================================================== le master
struct MasterStrip final : juce::Component
{
    State& st;
    Lab& lab;
    Btn soft { "PROPRE", [this] { mode (true, false); },
        U8 ("Il voit venir les coups 5 ms à l'avance et baisse en douceur. Sous le plafond, il ne touche à rien.") },
        loud { "FORT", [this] { mode (true, true); },
            U8 ("Pousse le mix de 4 dB et relâche vite : plus fort, plus dense.") },
        off { U8 ("COUPÉ"), [this] { mode (false, lab.project.limiterLoud); },
            U8 ("Aucune protection : au-dessus de 0 dB, la carte son sature.") };
    Knob ceiling, push;
    Fader fader;
    float held = -1;

    explicit MasterStrip (State& s) : st (s), lab (s.lab)
    {
        for (auto* b : { &soft, &loud, &off })
        {
            b->size = 11.5f;
            b->onColour = col::amber;
            addAndMakeVisible (b);
        }
        auto start = [this] { lab.remember ("mix"); };
        setUp (*this, ceiling, knobInfo ("PLAFOND", -6, -0.1f, -1), decibels, start,
            [this] (float v) { lab.setMasterSettings ([v] (Project& p) { p.ceilingDb = v; }); });
        setUp (*this, push, knobInfo ("POUSSER", 0, 12, 0), decibels, start,
            [this] (float v) { lab.setMasterSettings ([v] (Project& p) { p.pushDb = v; }); });
        ceiling.accent = col::amber;
        fader.onStart = start;
        fader.onChange = [this] (float v) { lab.setMaster (v); };
        fader.onClearPeak = [this] { lab.core.masterHold = 0; };
        addAndMakeVisible (fader);
    }

    void mode (bool on, bool strong)
    {
        lab.remember ("limiteur");
        lab.setMasterSettings (
            [on, strong] (Project& p)
            {
                p.limiter = on;
                p.limiterLoud = strong;
            });
        st.refresh();
    }

    void resized() override
    {
        const int w = getWidth() - 20;
        soft.setBounds (10, 66, w / 2 - 3, 27);
        loud.setBounds (10 + w / 2 + 3, 66, w / 2 - 3, 27);
        off.setBounds (10, 98, w, 24);
        ceiling.setBounds (10, 134, w / 2 - 3, 66);
        push.setBounds (10 + w / 2 + 3, 134, w / 2 - 3, 66);
        fader.setBounds (getWidth() / 2 - 55, 293, 110, getHeight() - 297);
    }

    void rebuild()
    {
        const auto& p = lab.project;
        soft.setOn (p.limiter && ! p.limiterLoud);
        loud.setOn (p.limiter && p.limiterLoud);
        off.setOn (! p.limiter);
        ceiling.update (p.ceilingDb);
        push.update (p.pushDb);
        fader.update (p.masterDb);
        repaint();
    }

    void tick()
    {
        fader.meter (lab.core.masterPeak[0], lab.core.masterPeak[1], lab.core.masterHold);
        const float now = lab.core.reduction;
        if (std::abs (now - held) < 0.03f)
            return;
        held = now;
        repaint (0, 210, getWidth(), 60);
    }

    void paint (juce::Graphics& g) override
    {
        frame (g, getLocalBounds().toFloat(), col::well, col::red);
        g.setColour (col::text);
        g.setFont (titleFont (16));
        g.drawText ("MASTER", 10, 4, 120, 18, juce::Justification::left);
        g.setColour (col::dim);
        g.setFont (font (10.5f));
        g.drawText ("le mix complet", 10, 22, 160, 14, juce::Justification::left);
        g.drawText ("LIMITEUR", 10, 48, 160, 14, juce::Justification::left);
        g.drawText ("IL RETIENT EN CE MOMENT", 10, 214, 180, 14, juce::Justification::left);
        const juce::Rectangle<float> bar (10, 231, (float) getWidth() - 20, 8);
        g.setColour (col::raised);
        g.fillRoundedRectangle (bar, 3);
        const float shown = std::max (0.0f, held);
        g.setColour (shown > 6 ? col::redHi : col::amber);
        g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * std::min (1.0f, shown / 12)), 3);
        g.setColour (col::text);
        g.setFont (font (12.5f, true));
        g.drawText (shown < 0.05f ? String ("rien") : String (shown, 1).replaceCharacter ('.', ',') + " dB", 10, 243,
            120, 18, juce::Justification::left);
    }
};

// ====================================================================== la page
struct Mixer final : Part
{
    std::vector<std::unique_ptr<MixStrip>> tracks;
    std::vector<std::unique_ptr<ReturnStrip>> returns;
    MasterStrip master;
    Btn level { U8 ("REMETTRE LES NIVEAUX À PLAT"), [this] { lab.levelAll(); },
        U8 ("Tous les volumes à 0 dB et chaque son remis à son niveau. Les filtres, le pan et les envois restent. "
            "Annulable.") },
        peaks { U8 ("EFFACER LES CRÊTES"), [this] { lab.core.clearHolds(); } },
        back { "RETOUR AU MORCEAU", [this] { st.showMixer (false); }, U8 ("Échap") };

    explicit Mixer (State& s) : Part (s), master (s)
    {
        title = "TABLE DE MIXAGE";
        for (int t = 0; t < kTracks; ++t)
            addAndMakeVisible (*tracks.emplace_back (std::make_unique<MixStrip> (s, t)));
        for (int k = 0; k < 2; ++k)
            addAndMakeVisible (*returns.emplace_back (std::make_unique<ReturnStrip> (s, k)));
        addAndMakeVisible (master);
        for (auto* b : { &level, &peaks, &back })
        {
            b->size = 11.5f;
            addAndMakeVisible (b);
        }
        back.on = true;
        setOpaque (true);
    }

    void resized() override
    {
        const int y = 38, h = getHeight() - y - 6;
        int x = 6;
        for (auto& t : tracks)
        {
            t->setBounds (x, y, 73, h);
            x += 76;
        }
        for (auto& r : returns)
        {
            r->setBounds (x + 4, y, 76, h);
            x += 80;
        }
        master.setBounds (x + 6, y, getWidth() - x - 12, h);
        back.setBounds (getWidth() - 176, 7, 168, 24);
        level.setBounds (getWidth() - 392, 7, 208, 24);
        peaks.setBounds (getWidth() - 552, 7, 152, 24);
    }

    void rebuild() override
    {
        if (! isVisible())
            return;
        for (auto& t : tracks)
            t->rebuild();
        for (auto& r : returns)
            r->rebuild();
        master.rebuild();
    }

    void tick() override
    {
        if (! isVisible())
            return;
        for (auto& t : tracks)
            t->tick();
        for (auto& r : returns)
            r->tick();
        master.tick();
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (col::back);
        Panel::paint (g);
    }
};

std::unique_ptr<Part> makeMixer (State& s)
{
    return std::make_unique<Mixer> (s);
}
} // namespace proteon::ui
