// PROTEON - ANKS Labs
// MIDI MIX : les potards des modules de la piste choisie.
#include "Editor.h"

namespace proteon::ui
{
struct MidiMix final : Part
{
    std::array<Knob, 24> k;
    std::array<const BlockView*, 3> shown {};

    explicit MidiMix (State& s) : Part (s)
    {
        title = "MIDI MIX";
        subtitle = U8 ("MODULES DE LA PISTE CHOISIE");
        for (auto& x : k)
            addChildComponent (x);
    }

    void resized () override
    {
        for (int i = 0; i < 24; ++i)
            k[(size_t) i].setBounds (8 + (i % 8) * 47, 64 + (i / 8) * 90, 46, 56);
    }

    void rebuild () override
    {
        for (int row = 0; row < 3; ++row)
        {
            const size_t bi = (size_t) (st.firstBlock + row);
            shown[(size_t) row] = bi < st.blocks.size() ? &st.blocks[bi] : nullptr;
            for (int i = 0; i < 8; ++i)
            {
                auto& x = k[(size_t) (row * 8 + i)];
                const auto* b = shown[(size_t) row];
                const bool ok = b && i < (int) b->face.size();
                x.setVisible (ok);
                if (ok)
                {
                    st.bind (x, *b, b->face[(size_t) i]);
                    x.compact = true;
                }
            }
        }
        repaint();
    }

    void tick () override
    {
        for (int row = 0; row < 3; ++row)
            if (const auto* b = shown[(size_t) row])
                for (int i = 0; i < 8 && i < (int) b->face.size(); ++i)
                    st.sync (k[(size_t) (row * 8 + i)], { b->id, b->face[(size_t) i] });
    }

    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override
    {
        const int n =
            juce::jlimit (0, std::max (0, (int) st.blocks.size() - 3), st.firstBlock + (w.deltaY > 0 ? -1 : 1));
        if (n != st.firstBlock)
        {
            st.firstBlock = n;
            st.refresh();
        }
    }

    void paint (juce::Graphics& g) override
    {
        Panel::paint (g);
        for (int row = 0; row < 3; ++row)
        {
            const juce::Rectangle<float> r (6, 38.0f + (float) row * 90, (float) getWidth() - 12, 87);
            frame (g, r, col::well, col::line);
            const auto* b = shown[(size_t) row];
            g.setColour (b ? (b->on ? col::red : col::faint) : col::line);
            g.fillRect (r.getX() + 8, r.getY() + 9, 7.0f, 7.0f);
            g.setColour (b ? col::text : col::faint);
            g.setFont (font (11.5f, true));
            g.drawText (String ("MODULE ") + String::charToString ((juce::juce_wchar) ('A' + row))
                            + (b ? U8 ("  ·  ") + b->title : String()),
                r.withTrimmedLeft (22).removeFromTop (25), juce::Justification::centredLeft);
        }
    }
};

std::unique_ptr<Part> makeMidiMix (State& s)
{
    return std::make_unique<MidiMix> (s);
}
} // namespace proteon::ui
