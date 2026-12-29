// PROTEON - ANKS Labs
// La vue MORCEAU : les variantes posees sur les mesures, seize pistes d'un coup.
#include "Editor.h"

namespace proteon::ui
{
void fileAction (State&, int id);

struct Song final : Part
{
    static constexpr float kLeft = 112, kTop = 66, kRow = 25;
    std::array<Btn, kVariants> brushes;
    Btn rubber { "Gomme", [this] { pick (-1); } },
        fade { "Fondu", [this] { pick (-2); }, U8 ("Clique un bloc : il glisse depuis la variante d'avant") },
        play { "Jouer le morceau", [this] { lab.setArrangement (! lab.core.arrangement); },
            U8 ("Allumé : la lecture suit ce plan. Éteint : les lettres des pistes commandent.") },
        structure { "Structure auto", [this] { lab.structure(); },
            "Nouvelle structure selon les recettes de RANDOMIZER X" },
        render { "Exporter", [this] { fileAction (st, 6); }, "Le morceau entier en WAV" };
    ValueBox length;
    int head = -1, lastTrack = -1, lastBar = 0;

    explicit Song (State& s) : Part (s)
    {
        for (int i = 0; i < kVariants; ++i)
        {
            auto& b = brushes[(size_t) i];
            b.onClick = [this, i] { pick (i); };
            b.setAlpha (0); // dessine par la page : une couleur par variante
            addAndMakeVisible (b);
        }
        ParamInfo p;
        p.name = "Longueur du morceau";
        p.min = 8;
        p.max = 256;
        p.def = 64;
        p.step = 8;
        p.unit = "mesures";
        length.set (p, 64);
        length.onChange = [this] (float v) { lab.setLength ((int) v); };
        rubber.colour = fade.colour = col::amber;
        for (auto* c : std::initializer_list<juce::Component*> { &rubber, &fade, &play, &structure, &render, &length })
            addAndMakeVisible (c);
    }

    void pick (int b)
    {
        st.brush = b;
        rebuild();
    }

    juce::Rectangle<float> brushBox (int i) const { return { 292.0f + (float) i * 29, 9, 26, 25 }; }

    void resized() override
    {
        for (int i = 0; i < kVariants; ++i)
            brushes[(size_t) i].setBounds (brushBox (i).toNearestInt());
        rubber.setBounds (528, 9, 60, 25);
        fade.setBounds (591, 9, 56, 25);
        length.setBounds (662, 9, 90, 25);
        play.setBounds (762, 9, 122, 25);
        structure.setBounds (888, 9, 104, 25);
        render.setBounds (996, 9, 72, 25);
    }

    void rebuild() override
    {
        rubber.setOn (st.brush == -1);
        fade.setOn (st.brush == -2);
        play.setOn (lab.core.arrangement);
        length.update ((float) lab.project.length);
        repaint();
    }

    float barW() const { return ((float) getWidth() - 14 - kLeft) / (float) lab.project.length; }

    float xOf (double bar) const { return kLeft + (float) bar * barW(); }

    void tick() override
    {
        play.setOn (lab.core.arrangement);
        const int now = lab.core.arrangement && lab.core.playing ? (int) xOf (lab.core.pos16 / 16) : -1;
        if (now == head)
            return;
        for (int x : { head, now })
            if (x >= 0)
                repaint (x - 7, 44, 15, 430);
        head = now;
    }

    bool where (juce::Point<float> p, int& t, int& bar) const
    {
        t = (int) std::floor ((p.y - kTop) / kRow);
        bar = (int) std::floor ((p.x - kLeft) / barW());
        return p.y >= kTop && t >= 0 && t < kTracks && bar >= 0 && bar < lab.project.length;
    }

    int unit() const { return lab.project.length >= 128 ? 4 : (lab.project.length >= 64 ? 2 : 1); }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.position.y >= 38 && e.position.y < kTop && e.position.x >= kLeft)
        {
            pressRuler (e);
            return;
        }
        int t = 0, bar = 0;
        if (e.position.x < kLeft && e.position.y >= kTop)
        {
            t = (int) ((e.position.y - kTop) / kRow);
            if (t >= kTracks)
                return;
            if (e.mods.isPopupMenu())
                trackMenu (st, t);
            else if (track (t).c)
                lab.select (t);
            else
                addTrackMenu (st, nullptr);
            return;
        }
        if (! where (e.position, t, bar) || ! track (t).c)
            return;
        if (e.mods.isPopupMenu())
        {
            blockMenu (t, bar);
            return;
        }
        if (st.brush == -2)
        {
            lab.toggleTransition (t, bar);
            st.refresh();
            return;
        }
        lab.remember ("bloc" + String (juce::Time::getMillisecondCounter()));
        lastTrack = -1;
        mouseDrag (e);
    }

    // La regle : un clic joue une section en boucle, un deuxieme la libere. Entre les sections : aller la
    void pressRuler (const juce::MouseEvent& e)
    {
        const int bar = juce::jlimit (0, lab.project.length - 1, (int) ((e.position.x - kLeft) / barW()));
        const Section* s = nullptr;
        for (auto& x : lab.project.sections)
            if (bar >= x.from && bar < x.from + x.len)
                s = &x;
        if (s && e.position.y < 57)
        {
            const bool looped = lab.core.loopEnd > lab.core.loopStart && lab.core.loopStart == s->from;
            lab.core.loopStart = looped ? 0 : s->from;
            lab.core.loopEnd = looped ? 0 : s->from + s->len;
            lab.say (looped ? U8 ("Boucle retirée : tout le morceau défile.")
                            : U8 ("Boucle sur ") + s->name + U8 (" : reclique pour la retirer."));
            if (looped)
            {
                repaint();
                return;
            }
        }
        lab.setArrangement (true);
        if (! lab.core.playing)
            lab.play (true);
        lab.core.seek (s && e.position.y < 57 ? s->from * 16.0 : bar * 16.0);
        repaint();
    }

    void blockMenu (int t, int bar)
    {
        const int k = lab.project.blockAt (t, bar);
        juce::PopupMenu m;
        m.addItem (1, U8 ("Fondu : glisser depuis la variante d'avant"), k >= 0,
            k >= 0 && track (t).blocks[(size_t) k].transition);
        m.addItem (2, "Retirer ce bloc", k >= 0);
        m.showMenuAsync ({},
            [&s = st, t, bar] (int r)
            {
                auto& l = s.lab;
                if (r == 1)
                    l.toggleTransition (t, bar);
                if (const int b = l.project.blockAt (t, bar); r == 2 && b >= 0)
                {
                    l.remember ("bloc");
                    const auto x = l.project.tracks[(size_t) t].blocks[(size_t) b];
                    l.paintBlock (t, x.from, x.len, -1);
                }
                if (r)
                    s.refresh();
            });
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        int t = 0, bar = 0;
        if (e.mods.isPopupMenu() || st.brush == -2 || e.getMouseDownY() < kTop || e.getMouseDownX() < kLeft
            || ! where (e.position, t, bar) || ! track (t).c)
            return;
        bar = bar / unit() * unit();
        // un geste rapide saute des mesures : on peint aussi celles du milieu
        const int from = t == lastTrack ? std::min (bar, lastBar) : bar,
                  to = t == lastTrack ? std::max (bar, lastBar) : bar;
        lastTrack = t;
        lastBar = bar;
        for (int b = from; b <= to; b += unit())
            paintAt (t, b);
        repaint();
    }

    void paintAt (int t, int bar)
    {
        const int len = std::min (unit(), lab.project.length - bar), k = lab.project.blockAt (t, bar);
        const int now = k >= 0 ? track (t).blocks[(size_t) k].slot : -1;
        const bool whole = k < 0 || track (t).blocks[(size_t) k].from + track (t).blocks[(size_t) k].len >= bar + len;
        if (now != st.brush || ! whole)
            lab.paintBlock (t, bar, len, st.brush);
    }

    void mouseUp (const juce::MouseEvent&) override { st.refresh(); }

    static juce::Colour inkOn (int v)
    {
        return v == 1 || v == 2 || v == 5 || v == 7 ? juce::Colour (0xff140d08) : juce::Colours::white;
    }

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        const auto& p = lab.project;
        frame (g, r, 18, col::panel, col::edge);
        accents (g, r, 18, col::red, 60);
        g.setColour (col::text);
        g.setFont (title (15, Weight::Bold));
        g.drawFittedText (upper (p.name), 20, 9, 124, 25, juce::Justification::centredLeft, 1, 0.6f);
        const int seconds = (int) std::lround (p.length * 240.0 / p.bpm);
        g.setColour (col::dim);
        g.setFont (body (12));
        g.drawText (String (seconds / 60) + " min " + String (seconds % 60).paddedLeft ('0', 2), 150, 9, 70, 25,
            juce::Justification::centredLeft);
        g.drawText ("Pinceau", 240, 9, 48, 25, juce::Justification::centredLeft);
        for (int i = 0; i < kVariants; ++i)
        {
            const auto b = brushBox (i);
            g.setColour (col::variant (i));
            g.fillRect (b);
            if (st.brush == i)
            {
                g.setColour (col::hot);
                g.drawRect (b, 2);
            }
            g.setColour (inkOn (i));
            g.setFont (title (13, Weight::Bold));
            g.drawText (letter (i), b, juce::Justification::centred);
        }
        paintRuler (g);
        for (int t = 0; t < kTracks; ++t)
            paintTrack (g, t);
        g.setColour (juce::Colour (0xff4a424a).withAlpha (0.7f));
        for (int b = 0; b <= p.length; b += 8)
            g.fillRect (xOf (b), kTop - 4, 1.0f, kRow * kTracks + 2);
        if (head < 0)
            return;
        const float x = xOf (lab.core.pos16 / 16);
        juce::Path tip;
        tip.addTriangle (x - 6, 47, x + 6, 47, x, 57);
        g.setColour (col::hot);
        g.fillPath (tip);
        g.fillRect (x - 1, 52.0f, 2.0f, kTop + kRow * kTracks - 54);
    }

    void paintRuler (juce::Graphics& g) const
    {
        const auto& p = lab.project;
        for (auto& s : p.sections)
        {
            if (s.from >= p.length)
                continue;
            const juce::Rectangle<float> r (xOf (s.from), 40, (float) s.len * barW() - 3, 17);
            const bool loop = lab.core.loopEnd > lab.core.loopStart && lab.core.loopStart == s.from;
            if (loop)
            {
                g.setColour (col::redFill);
                g.fillRect (r);
            }
            g.setColour (col::red);
            g.fillRect (r.getX(), r.getY() + 1, 2.0f, 14.0f);
            g.setColour (col::text);
            g.setFont (title (11.5f));
            g.drawFittedText (s.name + " " + String (s.from + 1), r.withTrimmedLeft (7).toNearestInt(),
                juce::Justification::centredLeft, 1, 0.6f);
        }
        if (! p.sections.empty())
            return;
        g.setColour (col::dim);
        g.setFont (body (13));
        g.drawText (U8 ("Peins avec une lettre, ou clique « Structure auto »."), (int) kLeft, 40, 500, 17,
            juce::Justification::centredLeft);
    }

    void paintTrack (juce::Graphics& g, int t) const
    {
        const auto& tr = track (t);
        const float y = kTop + (float) t * kRow;
        g.setColour (tr.c ? juce::Colour (0xff0c0b0f) : juce::Colour (0xff0f0e12));
        g.fillRect (kLeft, y, (float) lab.project.length * barW(), kRow - 2);
        if (tr.c && t == lab.selected)
        {
            g.setColour (juce::Colour (0xff3a171d));
            g.fillRect (12.0f, y, kLeft - 16, kRow - 2);
            g.setColour (col::red);
            g.drawRect (12.0f, y, kLeft - 16, kRow - 2, 1.0f);
        }
        g.setFont (title (12.5f, Weight::Bold));
        g.setColour (tr.c ? col::redText : col::faint);
        g.drawText (
            String (t + 1).paddedLeft ('0', 2), 17, (int) y, 22, (int) kRow - 2, juce::Justification::centredLeft);
        g.setFont (title (12.5f));
        g.setColour (tr.c ? (tr.mute ? col::dim : col::text) : col::faint);
        g.drawFittedText (tr.c ? tr.name : String ("libre"), 39, (int) y, 68, (int) kRow - 2,
            juce::Justification::centredLeft, 1, 0.65f);
        for (auto& b : tr.blocks)
        {
            if (b.from >= lab.project.length)
                continue;
            const int len = std::min (b.len, lab.project.length - b.from);
            const juce::Rectangle<float> r (xOf (b.from) + 0.8f, y + 1, (float) len * barW() - 1.6f, kRow - 4);
            const auto c = col::variant (b.slot).withAlpha (tr.mute ? 0.45f : 1.0f);
            if (b.transition)
                g.setGradientFill ({ c.withMultipliedAlpha (0.25f), r.getX(), 0, c, r.getRight(), 0, false });
            else
                g.setColour (c);
            g.fillRect (r);
            if (const auto& a = tr.assets[(size_t) b.slot]; a && r.getWidth() > 24)
            {
                g.setColour (juce::Colour (0xff0a0709).withAlpha (0.38f));
                paintWave (
                    g, r.withTrimmedLeft (15).reduced (1, 4), a, juce::jlimit (4, 160, (int) (r.getWidth() - 16) / 3));
            }
            if (b.transition)
            {
                g.setColour (juce::Colour (0xff0a0709).withAlpha (0.6f));
                g.drawLine (r.getX(), r.getBottom(), r.getX() + 22, r.getY(), 1.6f);
            }
            g.setColour (b.transition ? juce::Colours::white : inkOn (b.slot)); // un fondu commence sombre
            g.setFont (title (12, Weight::Bold));
            g.drawText (letter (b.slot), r.withTrimmedLeft (4), juce::Justification::centredLeft, false);
        }
    }
};

PartPtr makeSong (State& s)
{
    return std::make_unique<Song> (s);
}
} // namespace proteon::ui
