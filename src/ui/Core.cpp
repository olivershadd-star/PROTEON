// PROTEON - ANKS Labs
// Le noyau, entre les deux ecrans : TIRER, les seize pistes en anneau, la part de chaque machine.
#include "Editor.h"

namespace proteon::ui
{
struct Core final : Part
{
    static constexpr float kX = 124, kY = 122, kRing = 108;
    Btn again { "Refaire la piste", [this] { lab.redrawSelected(); },
        U8 ("Nouveau tirage pour la piste choisie seulement") },
        bad { "Mauvais tirage", [this] { lab.badDraw(); },
            U8 ("Ce mélange de style et de surprises sortira moins souvent") };
    int zone = 0, shownDot = -1, rxShare = 50; // zone sous la souris : 1 = tirer, 2 = style
    bool pressed = false;
    std::array<int, kTracks> origins {}; // -1 libre, 0 MODULAR, 1 RANDOMIZER X, + 2 gardee

    explicit Core (State& s) : Part (s)
    {
        for (auto* b : { &again, &bad })
            addAndMakeVisible (b);
        setBufferedToImage (false);
    }

    void resized() override
    {
        again.setBounds (6, 262, 116, 27);
        bad.setBounds (126, 262, 116, 27);
    }

    void rebuild() override
    {
        int rx = 0, modular = 0;
        for (int t = 0; t < kTracks; ++t)
        {
            const auto& tr = track (t);
            origins[(size_t) t] = -1;
            if (! tr.c)
                continue;
            const bool own = tr.c->source == SourceKind::Rx;
            origins[(size_t) t] = (own ? 1 : 0) + (tr.locked ? 2 : 0);
            (own ? rx : modular) += 2;
            for (auto& m : tr.c->chain)
                (m.type.startsWith ("modular.") ? modular : rx) += 1;
        }
        rxShare = rx + modular ? juce::roundToInt (100.0 * rx / (rx + modular)) : 50;
        repaint();
    }

    static juce::Point<float> at (float degrees, float radius)
    {
        const float a = juce::degreesToRadians (degrees);
        return { kX + radius * std::sin (a), kY - radius * std::cos (a) };
    }

    static float startOf (int t) { return (float) t * 22.5f - 90 + 1.6f; }

    void tick() override
    {
        // le point fait un tour par boucle de 4 mesures
        const int dot = lab.core.playing ? (int) (std::fmod (lab.core.pos16.load(), 64.0) / 64 * 360) : -1;
        if (dot == shownDot)
            return;
        for (int d : { shownDot, dot })
            if (d >= 0)
                repaint (juce::Rectangle<float> (12, 12).withCentre (at ((float) d - 90, kRing + 5)).toNearestInt());
        shownDot = dot;
    }

    int zoneAt (juce::Point<float> p) const
    {
        if (p.getDistanceFrom ({ kX, kY }) > 53)
            return 0;
        return p.y < kY - 16 ? 2 : 1;
    }

    int trackAt (juce::Point<float> p) const
    {
        const float d = p.getDistanceFrom ({ kX, kY });
        if (d < kRing - 34 || d > kRing + 3)
            return -1;
        float a = juce::radiansToDegrees (std::atan2 (p.x - kX, kY - p.y)) + 90;
        if (a < 0)
            a += 360;
        return juce::jlimit (0, 15, (int) (a / 22.5f));
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        const int z = zoneAt (e.position);
        setMouseCursor (
            z || trackAt (e.position) >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
        if (z != zone)
        {
            zone = z;
            repaint();
        }
    }

    void mouseExit (const juce::MouseEvent&) override
    {
        zone = 0;
        repaint();
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const int z = zoneAt (e.position);
        if (z == 2 || (z == 1 && e.mods.isPopupMenu()))
            styleMenu (st, nullptr);
        else if (z == 1)
        {
            pressed = true;
            repaint();
        }
        else if (const int t = trackAt (e.position); t >= 0)
        {
            if (e.mods.isPopupMenu())
                trackMenu (st, t);
            else if (track (t).c)
            {
                lab.select (t);
                st.firstTrack = juce::jlimit (std::max (0, t - 7), std::min (8, t), st.firstTrack);
            }
            else
                addTrackMenu (st, nullptr);
        }
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        const bool go = pressed && zoneAt (e.position) == 1;
        pressed = false;
        repaint();
        if (go)
            lab.random();
    }

    void paint (juce::Graphics& g) override
    {
        g.setColour (col::amber);
        g.fillRect (0.0f, kY - 1, 12.0f, 2.0f);
        g.setColour (col::red);
        g.fillRect (236.0f, kY - 1, 12.0f, 2.0f);
        paintRing (g);
        for (int i = 0; i < 72; ++i)
        {
            const float a = (float) i * 5 - 90;
            g.setColour (i < rxShare * 72 / 100 ? col::amber : col::red);
            g.drawLine ({ at (a, 66), at (a, 72.5f) }, 2.2f);
        }
        paintButton (g);
        g.setFont (title (11));
        g.setColour (col::amberText);
        g.drawText ("RANDOMIZER X " + String (rxShare) + " %", 0, 236, 122, 15, juce::Justification::centred);
        g.setColour (col::redText);
        g.drawText ("MODULAR " + String (100 - rxShare) + " %", 126, 236, 122, 15, juce::Justification::centred);
        if (shownDot >= 0)
        {
            g.setColour (col::hot);
            g.fillEllipse (juce::Rectangle<float> (8, 8).withCentre (at ((float) shownDot - 90, kRing + 5)));
        }
    }

    void paintRing (juce::Graphics& g) const
    {
        for (int t = 0; t < kTracks; ++t)
        {
            const float a = juce::degreesToRadians (startOf (t)), b = juce::degreesToRadians (startOf (t) + 19.3f);
            juce::Path p;
            p.addCentredArc (kX, kY, kRing, kRing, 0, a, b, true);
            p.addCentredArc (kX, kY, kRing - 13, kRing - 13, 0, b, a, false);
            p.closeSubPath();
            const int o = origins[(size_t) t];
            const bool chosen = t == lab.selected && o >= 0;
            g.setColour (
                o < 0 ? juce::Colour (0xff1d1a20) : (o % 2 ? col::amber : col::red).withAlpha (chosen ? 1.0f : 0.86f));
            g.fillPath (p);
            if (o < 0 || chosen)
            {
                g.setColour (chosen ? col::hot : juce::Colour (0xff443d44));
                g.strokePath (p, juce::PathStrokeType (chosen ? 2.0f : 1.0f));
            }
            if (o >= 2)
                icon (g, Icon::Lock, juce::Rectangle<float> (11, 11).withCentre (at (startOf (t) + 9.6f, kRing - 6.5f)),
                    juce::Colour (0xff140a0b));
            g.setColour (chosen ? col::hot : (o >= 0 ? col::text : col::faint));
            g.setFont (title (10));
            g.drawText (String (t + 1),
                juce::Rectangle<float> (20, 14).withCentre (at (startOf (t) + 9.6f, kRing - 23)),
                juce::Justification::centred);
        }
    }

    void paintButton (juce::Graphics& g) const
    {
        const auto circle = [] (float r) { return juce::Rectangle<float> (r * 2, r * 2).withCentre ({ kX, kY }); };
        g.setColour (juce::Colour (0xff1a0d11));
        g.fillEllipse (circle (60));
        g.setColour (juce::Colour (0xff5a2a31));
        g.drawEllipse (circle (60), 1);
        g.setColour (juce::Colour (0xff7d1c25));
        g.fillEllipse (circle (53));
        const auto fill =
            pressed ? col::redFill.darker (0.25f) : (zone == 1 ? col::redFill.brighter (0.15f) : col::redFill);
        g.setColour (fill);
        g.fillEllipse (circle (48));
        g.setColour (juce::Colour (0xffff7a83));
        g.drawEllipse (circle (53), 1);
        String style = "style";
        for (auto& s : styles())
            if (s.id == lab.draw.styleId)
                style = s.name;
        g.setColour (zone == 2 ? juce::Colours::white : juce::Colour (0xffffe3d0));
        g.setFont (title (10.5f));
        g.drawFittedText (style, (int) kX - 36, (int) kY - 35, 72, 14, juce::Justification::centred, 1, 0.7f);
        icon (
            g, Icon::Caret, { kX - 5, kY - 23, 10, 10 }, zone == 2 ? juce::Colours::white : juce::Colour (0xffffe3d0));
        g.setColour (juce::Colours::white);
        g.setFont (title (25, Weight::Bold));
        g.drawText ("TIRER", (int) kX - 48, (int) kY - 13, 96, 28, juce::Justification::centred);
        g.setColour (juce::Colour (0xffffe3d0));
        g.setFont (title (10.5f));
        g.drawText ("un morceau", (int) kX - 40, (int) kY + 18, 80, 14, juce::Justification::centred);
    }
};

PartPtr makeCore (State& s)
{
    return std::make_unique<Core> (s);
}
} // namespace proteon::ui
