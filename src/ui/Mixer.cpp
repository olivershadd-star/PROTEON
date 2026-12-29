// PROTEON - ANKS Labs
// La table de mixage : spectre des pistes, seize tranches, deux retours, le master et son limiteur.
// La marque, Voix & Master et le bandeau des pas restent a leur place.
#include "MixStrips.h"
#include "Spectrum.h"

namespace proteon::ui
{
constexpr int kStrips = 308;

// ====================================================================== la page
struct Mixer final : Part
{
    std::vector<std::unique_ptr<MixStrip>> tracks;
    std::vector<std::unique_ptr<ReturnStrip>> returns;
    MasterStrip master;
    Spectrum spectrum;
    Btn level { U8 ("Niveaux à plat"), [this] { lab.levelAll(); },
        U8 ("Tous les volumes à 0 dB et chaque son remis à son niveau. Filtres, pan et envois restent. Annulable.") },
        peaks { U8 ("Effacer les crêtes"), [this] { lab.core.clearHolds(); } },
        soft { "Propre", [this] { mode (1); },
            U8 ("Il voit venir les coups et baisse en douceur. Sous le plafond, il ne touche à rien.") },
        loud { "Fort", [this] { mode (2); }, U8 ("Pousse le mix de 4 dB et relâche vite : plus fort, plus dense.") },
        off { U8 ("Coupé"), [this] { mode (0); }, U8 ("Aucune protection : au-dessus de 0 dB, la carte son sature.") };
    Knob push, ceiling, glue;
    float held = -1, glued = -1;
    int count = 0;

    explicit Mixer (State& s) : Part (s), master (s), spectrum (s.lab)
    {
        for (int t = 0; t < kTracks; ++t)
            addAndMakeVisible (*tracks.emplace_back (std::make_unique<MixStrip> (s, t)));
        for (int k = 0; k < 2; ++k)
            addAndMakeVisible (*returns.emplace_back (std::make_unique<ReturnStrip> (s, k)));
        addAndMakeVisible (master);
        addAndMakeVisible (spectrum);
        for (auto* b : { &level, &peaks, &soft, &loud, &off })
            addAndMakeVisible (b);
        auto start = [this] { lab.remember ("mix"); };
        auto knob = [&] (Knob& k, const ParamInfo& i, void (*f) (Project&, float))
        {
            setUp (
                *this, k, i, start, [this, f] (float v) { lab.setMasterSettings ([f, v] (Project& p) { f (p, v); }); });
            k.radius = 15;
        };
        knob (push, knobInfo ("Pousser", 0, 12, 0, "dB"), [] (Project& p, float v) { p.pushDb = v; });
        knob (ceiling, knobInfo ("Plafond", -6, -0.1f, -1, "dB"), [] (Project& p, float v) { p.ceilingDb = v; });
        knob (glue, knobInfo ("Colle", 0, 1, 0), [] (Project& p, float v) { p.glue = v; });
        glue.setTooltip (U8 ("Un compresseur doux sur tout le mix"));
    }

    void mode (int m)
    {
        lab.remember ("limiteur");
        lab.setMasterSettings (
            [m] (Project& p)
            {
                p.limiter = m > 0;
                p.limiterLoud = m > 1;
            });
        st.refresh();
    }

    // la marque et Voix & Master restent visibles et utilisables
    bool hitTest (int x, int y) override { return y >= 176 || (x >= 386 && x < 1474); }

    void resized() override
    {
        spectrum.setBounds (402, 34, 1056, 252);
        level.setBounds (1196, 7, 124, 22);
        peaks.setBounds (1326, 7, 130, 22);
        off.setBounds (1480 + 176, 187, 56, 22);
        soft.setBounds (1480 + 236, 187, 62, 22);
        loud.setBounds (1480 + 302, 187, 62, 22);
        push.setBounds (1492, 211, 80, 68);
        ceiling.setBounds (1578, 211, 80, 68);
        glue.setBounds (1664, 211, 80, 68);
        int x = 0;
        for (auto& t : tracks)
        {
            t->setBounds (x, kStrips, kStripW, kStripH);
            x += kStripW + 2;
        }
        x += 8;
        for (auto& r : returns)
        {
            r->setBounds (x, kStrips, kStripW, kStripH);
            x += kStripW + 2;
        }
        x += 8;
        master.setBounds (x, kStrips, getWidth() - x, kStripH);
    }

    void rebuild() override
    {
        for (auto& t : tracks)
            t->rebuild();
        for (auto& r : returns)
            r->rebuild();
        master.rebuild();
        const auto& p = lab.project;
        off.setOn (! p.limiter);
        soft.setOn (p.limiter && ! p.limiterLoud);
        loud.setOn (p.limiter && p.limiterLoud);
        push.update (p.pushDb);
        ceiling.update (p.ceilingDb);
        glue.update (p.glue);
        repaint();
    }

    void tick() override
    {
        for (auto& t : tracks)
            t->tick();
        for (auto& r : returns)
            r->tick();
        master.tick();
        if (++count % 3 == 0)
            spectrum.refresh();
        const float a = lab.core.reduction, b = lab.core.glued;
        if (std::abs (a - held) < 0.03f && std::abs (b - glued) < 0.03f)
            return;
        held = a;
        glued = b;
        repaint (1754, 212, 104, 66);
    }

    void paint (juce::Graphics& g) override
    {
        const auto box = [&g] (juce::Rectangle<float> r, juce::Colour c)
        {
            frame (g, r, 18, col::panel, col::edge);
            accents (g, r, 18, c);
        };
        box ({ 390, 0, 1080, 298 }, juce::Colour (0xff8a6223));
        box ({ 0, 180, 380, 118 }, col::red);
        box ({ 1480, 180, 380, 118 }, col::red);
        g.setFont (title (12.5f, Weight::Bold));
        g.setColour (col::redText);
        g.drawText (U8 ("ÉCRAN"), 404, 8, 50, 18, juce::Justification::centredLeft);
        g.drawText ("NIVEAU AUTOMATIQUE", 14, 188, 200, 18, juce::Justification::centredLeft);
        g.drawText ("LIMITEUR", 1494, 188, 120, 18, juce::Justification::centredLeft);
        g.setColour (col::text);
        g.setFont (title (12.5f));
        g.drawText ("Ce qui sort, piste par piste", 456, 8, 300, 18, juce::Justification::centredLeft);
        g.setColour (col::dim);
        g.setFont (body (13));
        g.drawFittedText (
            U8 ("Chaque son tiré arrive à la bonne force : c'est la ligne Gain de sa tranche. Niveaux à plat "
                "remet tout comme au départ, sans toucher aux filtres ni aux envois."),
            14, 210, 352, 50, juce::Justification::topLeft, 3);
        g.drawText (U8 ("Un pic rouge = trop fort. Clique-le pour l'effacer."), 14, 266, 352, 20,
            juce::Justification::centredLeft);
        paintHeld (g, 214, "Il retient", held);
        paintHeld (g, 246, "Colle", glued);
    }

    static void paintHeld (juce::Graphics& g, int y, const String& name, float db)
    {
        db = std::max (0.0f, db);
        g.setColour (col::dim);
        g.setFont (body (11.5f));
        g.drawText (name, 1756, y, 60, 14, juce::Justification::centredLeft);
        g.setColour (col::text);
        g.setFont (title (11.5f, Weight::Medium));
        g.drawText (decibels (db) + " dB", 1796, y, 58, 14, juce::Justification::centredRight);
        segments (g, { 1756, (float) y + 17, 98, 6 }, std::min (1.0f, db / 12), 18, db > 6 ? col::redText : col::amber);
    }
};

PartPtr makeMixer (State& s)
{
    return std::make_unique<Mixer> (s);
}
} // namespace proteon::ui
