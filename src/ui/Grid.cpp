// PROTEON - ANKS Labs
// La grille de pads : Session ou Arrangement.
#include "Editor.h"

namespace proteon::ui
{
struct Grid final : Part
{
    Btn s1 { "SESSION",
        [this]
        {
            st.gridArrange = false;
            lab.setArrangement (false);
            st.refresh();
        },
        "Les pads lancent les variantes" },
        s2 { "ARRANGEMENT",
            [this]
            {
                st.gridArrange = true;
                lab.setArrangement (true);
                st.refresh();
            },
            "Le morceau suit ses sections ; les pads peignent les blocs" };
    std::array<int, 64> shown {};
    bool blink = false;
    int count = 0;

    explicit Grid (State& s) : Part (s)
    {
        header = 0;
        for (auto* b : { &s1, &s2 })
        {
            b->size = 12.5f;
            addAndMakeVisible (b);
        }
        shown.fill (-1);
    }

    void resized () override
    {
        const int w = (getWidth() - 20) / 2;
        s1.setBounds (8, 8, w, 28);
        s2.setBounds (12 + w, 8, w, 28);
    }

    juce::Rectangle<float> pad (int x, int y) const
    {
        const float w = ((float) getWidth() - 38) / 8, h = ((float) getHeight() - 66) / 8;
        return { 30 + (float) x * w, 58 + (float) y * h, w - 4, h - 4 };
    }

    int barsPerPad () const { return std::max (1, lab.project.length / 8); }

    int stateOf (int x, int y) const
    {
        if (st.gridArrange)
        {
            const int t = st.bank + y, bar = x * barsPerPad();
            const int k = lab.project.blockAt (t, bar);
            const bool here = lab.core.playing && (int) (lab.core.pos16 / 16) / barsPerPad() == x;
            return k < 0 ? (here ? 5 : 0)
                         : 100 + lab.project.tracks[(size_t) t].blocks[(size_t) k].slot + (here ? 100 : 0);
        }
        const int t = st.bank + x;
        const auto c = lab.cell (t, y);
        if (c == Lab::Cell::Empty)
            return 0;
        if (lab.core.sounding[(size_t) t] == y)
            return 1;
        if (lab.core.wanted[(size_t) t] == y && lab.core.playing)
            return blink ? 1 : 2;
        if (c == Lab::Cell::Rendering)
            return 2;
        return c == Lab::Cell::Ready ? 3 : (c == Lab::Cell::Stale ? 3 : 4);
    }

    void rebuild () override
    {
        s1.setOn (! st.gridArrange);
        s2.setOn (st.gridArrange);
        repaint();
    }

    void tick () override
    {
        if (++count % 8 == 0)
            blink = ! blink;
        bool d = false;
        for (int i = 0; i < 64; ++i)
        {
            const int v = stateOf (i % 8, i / 8);
            if (v != shown[(size_t) i])
            {
                shown[(size_t) i] = v;
                d = true;
            }
        }
        if (d)
            repaint();
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        for (int y = 0; y < 8; ++y)
        {
            if (! st.gridArrange && e.x < 28 && e.y > pad (0, y).getY() && e.y < pad (0, y).getBottom())
            {
                lab.launchRow (y);
                return;
            }
            for (int x = 0; x < 8; ++x)
                if (pad (x, y).contains (e.position))
                {
                    if (! st.gridArrange)
                    {
                        if (lab.project.tracks[(size_t) (st.bank + x)].c)
                        {
                            lab.select (st.bank + x);
                            lab.launch (st.bank + x, y);
                        }
                        return;
                    }
                    const int t = st.bank + y, n = barsPerPad(), bar = x * n;
                    if (! lab.project.tracks[(size_t) t].c)
                        return;
                    lab.remember ("bloc");
                    const int k = lab.project.blockAt (t, bar);
                    const bool same = k >= 0 && lab.project.tracks[(size_t) t].blocks[(size_t) k].slot == st.brush;
                    lab.paintBlock (
                        t, bar, x == 7 ? lab.project.length - bar : n, same || e.mods.isPopupMenu() ? -1 : st.brush);
                    st.refresh();
                    return;
                }
        }
    }

    void paint (juce::Graphics& g) override
    {
        Panel::paint (g);
        g.setFont (font (11));
        for (int i = 0; i < 8; ++i)
        {
            g.setColour (col::dim);
            g.drawText (st.gridArrange ? String (i * barsPerPad() + 1) : String (st.bank + i + 1),
                pad (i, 0).withY (40).withHeight (16), juce::Justification::centred);
            g.drawText (st.gridArrange ? String (st.bank + i + 1) : letter (i), pad (0, i).withX (6).withWidth (20),
                juce::Justification::centred);
        }
        for (int i = 0; i < 64; ++i)
        {
            const int v = shown[(size_t) i];
            const auto r = pad (i % 8, i / 8);
            juce::Colour c = col::raised;
            if (v == 1)
                c = col::redHi;
            else if (v == 2)
                c = col::amber;
            else if (v == 3)
                c = col::redDim;
            else if (v == 4)
                c = juce::Colour (0xff2a2a2f);
            else if (v == 5)
                c = juce::Colour (0xff34343a);
            if (v >= 100)
            {
                const int s = v % 100;
                c = (s % 2 ? col::amber : col::redHi)
                        .withMultipliedBrightness (v >= 200 ? 1.0f : 0.72f - 0.05f * (float) (s / 2));
            }
            g.setColour (c);
            g.fillRoundedRectangle (r, 3);
            g.setColour (col::back.withAlpha (0.5f));
            g.drawRoundedRectangle (r.reduced (0.5f), 3, 1);
            if (v >= 100)
            {
                g.setColour ((v % 100) % 2 ? col::back : col::text);
                g.setFont (font (11, true));
                g.drawText (letter (v % 100), r, juce::Justification::centred);
            }
        }
    }
};

std::unique_ptr<Part> makeGrid (State& s)
{
    return std::make_unique<Grid> (s);
}
} // namespace proteon::ui
