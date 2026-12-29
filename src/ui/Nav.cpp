// PROTEON - ANKS Labs
// La barre du milieu : les quatre vues, puis la chaine de la piste choisie.
#include "Editor.h"

namespace proteon::ui
{
struct Nav final : Part
{
    std::array<Btn, 4> views;
    Btn up { Icon::Up, [this] { st.rollRack (-1); }, U8 ("Rangée du dessus") },
        down { Icon::Down, [this] { st.rollRack (1); }, U8 ("Rangée du dessous") };

    struct Chip
    {
        juce::Rectangle<float> r;
        String slot, name;
        Origin origin = Origin::Modular;
        int id = 0, index = 0; // index : place dans la chaine, -1 = la source
        bool on = true;
    };

    std::vector<Chip> chips;

    explicit Nav (State& s) : Part (s)
    {
        static const char* const names[] = { "RACK", "KINETAKT", "DESSIN", "MORCEAU" };
        for (int i = 0; i < 4; ++i)
        {
            auto& b = views[(size_t) i];
            b.text = names[i];
            b.slanted = true;
            b.size = 12;
            b.onClick = [this, i] { st.show ((View) i); };
            addAndMakeVisible (b);
        }
        addAndMakeVisible (up);
        addAndMakeVisible (down);
    }

    void resized() override
    {
        for (int i = 0; i < 4; ++i)
            views[(size_t) i].setBounds (i * 92, 0, 98, 24);
        up.setBounds (1024, 0, 26, 24);
        down.setBounds (1053, 0, 26, 24);
    }

    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override
    {
        if (std::abs (w.deltaY) > 0.01f)
            st.rollRack (w.deltaY > 0 ? -1 : 1);
    }

    void rebuild() override
    {
        st.firstRow = juce::jlimit (0, st.lastRow(), st.firstRow);
        for (int i = 0; i < 4; ++i)
            views[(size_t) i].setOn ((int) st.view == i);
        up.setEnabled (st.firstRow > 0);
        down.setEnabled (st.firstRow < st.lastRow());
        chips.clear();
        const auto* c = lab.current();
        if (c)
        {
            static const char* const sources[] = { "Voix RX", "Osc A / B", "ZCR", "Wave" };
            chips.push_back ({ {}, {}, sources[(int) c->source],
                c->source == SourceKind::Rx ? Origin::RandomizerX : Origin::Modular, 0, -1, true });
            for (int i = 0; i < (int) c->chain.size(); ++i)
            {
                const auto& m = c->chain[(size_t) i];
                const auto* info = findInfo (m.type);
                chips.push_back ({ {}, String::charToString ((juce::juce_wchar) ('A' + i)), info ? info->title : m.name,
                    m.type.startsWith ("modular.") ? Origin::Modular : Origin::RandomizerX, m.id, i, m.on });
            }
        }
        layChips();
        repaint();
    }

    // Toute la chaine tient toujours : les noms se resserrent quand il y a beaucoup de modules
    void layChips()
    {
        const auto f = title (11);
        const float left = 456, right = 1018, gap = 8;
        const float empties = lab.current() ? (float) (10 - ((int) chips.size() - 1)) * 19 : 0.0f;
        float need = 0;
        for (auto& c : chips)
            need += widthOf (f, c.name) + (c.slot.isEmpty() ? 14 : 25) + gap;
        const float squeeze = std::min (1.0f, (right - left - empties) / std::max (1.0f, need));
        float x = left;
        for (auto& c : chips)
        {
            const float w = (widthOf (f, c.name) + (c.slot.isEmpty() ? 14 : 25) + gap) * squeeze - gap;
            c.r = { x, 1, w, 22 };
            x += w + gap;
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.position.x >= 372 && e.position.x < 454 && lab.current())
        {
            trackMenu (st, lab.selected);
            return;
        }
        for (auto& c : chips)
            if (c.r.contains (e.position))
            {
                if (c.index < 0)
                {
                    if (e.mods.isPopupMenu())
                        sourceMenu (st, nullptr);
                    else
                        st.showSource();
                    return;
                }
                st.firstRow = juce::jlimit (0, st.lastRow(), juce::jlimit (c.index / 2 - 2, c.index / 2, st.firstRow));
                st.show (View::Rack);
                return;
            }
        const float x = e.position.x - freeX();
        if (lab.current() && x >= 0 && chips.size() < 11 && x < (float) (11 - (int) chips.size()) * 19)
            st.choose (0, -1);
    }

    float freeX() const { return chips.empty() ? 456 : chips.back().r.getRight() + 8; }

    void paint (juce::Graphics& g) override
    {
        const auto* c = lab.current();
        g.setColour (c ? col::text : col::faint);
        g.setFont (title (13, Weight::Bold));
        g.drawFittedText (c ? String (lab.selected + 1).paddedLeft ('0', 2) + " " + lab.track().name
                            : String ("Piste vide : tire un morceau, ou ajoute une piste"),
            378, 0, c ? 72 : 420, 24, juce::Justification::centredLeft, 1, 0.65f);
        const auto f = title (11);
        for (size_t i = 0; i < chips.size(); ++i)
        {
            const auto& x = chips[i];
            const bool seen = x.index >= st.firstRow * 2 && x.index < st.firstRow * 2 + 6 && st.view == View::Rack;
            g.setColour (
                x.index < 0 ? col::of (x.origin).withMultipliedBrightness (0.22f) : (seen ? col::raised : col::well));
            g.fillRect (x.r);
            g.setColour (col::of (x.origin).withAlpha (x.on ? 1.0f : 0.35f));
            g.drawRect (x.r, 1);
            auto in = x.r.reduced (6, 0);
            g.setFont (f);
            if (x.slot.isNotEmpty())
            {
                g.setColour (col::textOf (x.origin));
                g.drawText (x.slot, in.removeFromLeft (11), juce::Justification::centredLeft, false);
            }
            g.setColour (x.on ? col::text : col::faint);
            g.drawFittedText (x.name, in.toNearestInt(), juce::Justification::centredLeft, 1, 0.55f);
            if (i + 1 < chips.size())
            {
                juce::Path p;
                const float a = x.r.getRight() + 1.5f;
                p.addTriangle (a, 8.5f, a + 5, 12, a, 15.5f);
                g.setColour (col::hot);
                g.fillPath (p);
            }
        }
        if (! c)
            return;
        float x = freeX();
        for (int i = (int) c->chain.size(); i < 10; ++i, x += 19)
        {
            const juce::Rectangle<float> r (x + 0.5f, 1.5f, 16, 21);
            const float dash[] = { 3, 3 };
            g.setColour (juce::Colour (0xff5a5058));
            for (auto l : { juce::Line<float> (r.getTopLeft(), r.getTopRight()),
                     juce::Line<float> (r.getBottomLeft(), r.getBottomRight()),
                     juce::Line<float> (r.getTopLeft(), r.getBottomLeft()),
                     juce::Line<float> (r.getTopRight(), r.getBottomRight()) })
                g.drawDashedLine (l, dash, 2, 1);
            g.setColour (col::dim);
            g.setFont (f);
            g.drawText (String::charToString ((juce::juce_wchar) ('A' + i)), r, juce::Justification::centred);
        }
    }
};

PartPtr makeNav (State& s)
{
    return std::make_unique<Nav> (s);
}
} // namespace proteon::ui
