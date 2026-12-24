// PROTEON - ANKS Labs
// ARRANGEMENT : les variantes posees sur les mesures.
#include "Editor.h"

namespace proteon::ui
{
struct Arrange final : Page
{
    std::vector<std::unique_ptr<Btn>> brush;
    Btn follow { "ARRANGEMENT",
        [this]
        {
            st.gridArrange = ! lab.core.arrangement;
            lab.setArrangement (! lab.core.arrangement);
        },
        U8 ("Allumé : la lecture suit ce plan. Éteint : la Session commande.") },
        autoB { "STRUCTURE AUTO", [this] { lab.structure(); },
            "Nouvelle structure selon les recettes de RANDOMIZER X" },
        shorter { "-", [this] { lab.setLength (lab.project.length - 8); } },
        longer { "+", [this] { lab.setLength (lab.project.length + 8); } };
    int head = -1;
    std::vector<int> rowsShown;

    explicit Arrange (State& s) : Page (s)
    {
        for (int i = 0; i < 9; ++i)
        {
            auto b = std::make_unique<Btn> (i < 8 ? letter (i) : String ("GOMME"),
                [this, i]
                {
                    st.brush = i < 8 ? i : -1;
                    rebuild();
                });
            b->size = 12;
            addAndMakeVisible (*b);
            brush.push_back (std::move (b));
        }
        for (auto* b : { &follow, &autoB, &shorter, &longer })
        {
            b->size = 12;
            addAndMakeVisible (b);
        }
    }

    void resized () override
    {
        follow.setBounds (8, 4, 120, 26);
        autoB.setBounds (134, 4, 130, 26);
        for (int i = 0; i < 9; ++i)
            brush[(size_t) i]->setBounds (360 + i * 36, 4, i < 8 ? 32 : 64, 26);
        shorter.setBounds (840, 4, 30, 26);
        longer.setBounds (966, 4, 30, 26);
    }

    void rebuild () override
    {
        for (int i = 0; i < 9; ++i)
            brush[(size_t) i]->setOn (st.brush == (i < 8 ? i : -1));
        follow.setOn (lab.core.arrangement);
        rowsShown.clear();
        for (int t = 0; t < kTracks; ++t)
            if (lab.project.tracks[(size_t) t].c)
                rowsShown.push_back (t);
        repaint();
    }

    juce::Rectangle<float> area () const { return { 110, 54, (float) getWidth() - 122, (float) getHeight() - 62 }; }

    float rowH () const
    {
        return std::min (24.0f, area().getHeight() / (float) std::max<size_t> (1, rowsShown.size()));
    }

    void tick () override
    {
        const int h = lab.core.arrangement && lab.core.playing ? (int) (lab.core.pos16 / 4) : -1;
        if (h != head)
        {
            head = h;
            repaint();
        }
    }

    bool where (juce::Point<float> p, int& t, int& bar) const
    {
        const auto a = area();
        const int r = (int) ((p.y - a.getY()) / rowH());
        if (p.y < a.getY() || r < 0 || r >= (int) rowsShown.size() || p.x < a.getX() || p.x >= a.getRight())
            return false;
        t = rowsShown[(size_t) r];
        bar = juce::jlimit (
            0, lab.project.length - 1, (int) ((p.x - a.getX()) / a.getWidth() * (float) lab.project.length));
        return true;
    }

    int unit () const { return lab.project.length >= 64 ? 4 : 2; }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const auto a = area();
        if (e.position.y > 32 && e.position.y < a.getY() && e.position.x > a.getX())
        {
            const int bar = (int) ((e.position.x - a.getX()) / a.getWidth() * (float) lab.project.length);
            st.gridArrange = true;
            lab.setArrangement (true);
            if (! lab.core.playing)
                lab.play (true);
            lab.core.seek (bar * 16.0);
            return;
        }
        int t, bar;
        if (! where (e.position, t, bar))
            return;
        if (e.mods.isPopupMenu())
        {
            juce::PopupMenu m;
            m.addItem (1, U8 ("Transition : glisser depuis la variante d'avant"));
            m.addItem (2, "Retirer ce bloc");
            m.showMenuAsync ({},
                [this, t, bar] (int r)
                {
                    if (r == 1)
                        lab.toggleTransition (t, bar);
                    if (r == 2)
                        if (const int k = lab.project.blockAt (t, bar); k >= 0)
                        {
                            lab.remember ("bloc");
                            const auto b = lab.project.tracks[(size_t) t].blocks[(size_t) k];
                            lab.paintBlock (t, b.from, b.len, -1);
                            st.refresh();
                        }
                });
            return;
        }
        lab.remember ("bloc" + String (juce::Time::getMillisecondCounter()));
        mouseDrag (e);
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        int t, bar;
        if (e.mods.isPopupMenu() || ! where (e.position, t, bar))
            return;
        bar = bar / unit() * unit();
        const int len = std::min (unit(), lab.project.length - bar), k = lab.project.blockAt (t, bar);
        if ((k >= 0 ? lab.project.tracks[(size_t) t].blocks[(size_t) k].slot : -1) == st.brush)
            return;
        lab.paintBlock (t, bar, len, st.brush);
        repaint();
    }

    void mouseUp (const juce::MouseEvent&) override { st.refresh(); }

    void paint (juce::Graphics& g) override
    {
        g.setColour (col::dim);
        g.setFont (font (11.5f));
        g.drawText ("PINCEAU", 290, 4, 66, 26, juce::Justification::centredLeft);
        g.drawText ("LONGUEUR", 770, 4, 70, 26, juce::Justification::centredLeft);
        g.setColour (col::text);
        g.drawText (String (lab.project.length) + " mesures", 872, 4, 92, 26, juce::Justification::centred);
        g.setColour (col::dim);
        g.drawText (U8 ("Clic : peindre. Clic droit : transition. Règle : aller à cet endroit."), 1016, 4, 560, 26,
            juce::Justification::centredLeft);
        const auto a = area();
        const float w = a.getWidth() / (float) lab.project.length, h = rowH();
        for (auto& s : lab.project.sections)
        {
            const juce::Rectangle<float> r (a.getX() + (float) s.from * w, 34, (float) s.len * w - 2, 17);
            const bool loop = lab.core.loopEnd > lab.core.loopStart && lab.core.loopStart == s.from;
            g.setColour (loop ? col::red : col::raised);
            g.fillRect (r);
            g.setColour (col::text);
            g.setFont (font (11, true));
            g.drawText (s.name, r.withTrimmedLeft (5), juce::Justification::centredLeft, true);
        }
        for (size_t i = 0; i < rowsShown.size(); ++i)
        {
            const int t = rowsShown[i];
            const auto& tr = lab.project.tracks[(size_t) t];
            const float y = a.getY() + (float) i * h;
            g.setColour (t == lab.selected ? col::redDim : (i % 2 ? col::well : juce::Colour (0xff16161a)));
            g.fillRect (4.0f, y, 102.0f, h - 1);
            g.setColour (i % 2 ? col::well : juce::Colour (0xff16161a));
            g.fillRect (a.getX(), y, a.getWidth(), h - 1);
            g.setColour (col::text);
            g.setFont (font (std::min (12.0f, h - 1)));
            g.drawText (String (t + 1).paddedLeft ('0', 2) + "  " + tr.name, 10, (int) y, 94, (int) h,
                juce::Justification::centredLeft, true);
            for (auto& b : tr.blocks)
            {
                const juce::Rectangle<float> r (
                    a.getX() + (float) b.from * w + 0.5f, y + 1, (float) b.len * w - 1.5f, h - 3);
                const auto c = (b.slot % 2 ? col::amber : col::redHi)
                                   .withMultipliedBrightness (0.85f - 0.1f * (float) (b.slot / 2));
                if (b.transition)
                    g.setGradientFill ({ c.withMultipliedAlpha (0.25f), r.getX(), 0, c, r.getRight(), 0, false });
                else
                    g.setColour (c);
                g.fillRoundedRectangle (r, 2);
                g.setColour (b.slot % 2 ? col::back : col::text);
                g.setFont (font (std::min (12.0f, h - 2), true));
                g.drawText (letter (b.slot) + (b.transition ? U8 ("  ↗") : String()), r.withTrimmedLeft (5),
                    juce::Justification::centredLeft);
            }
        }
        for (int b = 0; b <= lab.project.length; b += 8)
        {
            g.setColour (col::lineHi.withAlpha (0.55f));
            g.drawVerticalLine ((int) (a.getX() + (float) b * w), a.getY(), a.getY() + h * (float) rowsShown.size());
        }
        if (head >= 0)
        {
            g.setColour (col::text);
            g.fillRect (a.getX() + (float) (lab.core.pos16 / 16) * w, 34.0f, 1.6f,
                a.getY() - 34 + h * (float) rowsShown.size());
        }
    }
};

std::unique_ptr<Page> makeArrangePage (State& s)
{
    return std::make_unique<Arrange> (s);
}
} // namespace proteon::ui
