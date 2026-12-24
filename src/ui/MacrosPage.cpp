// PROTEON - ANKS Labs
// MACROS : quatre potards qui en bougent d'autres.
#include "Editor.h"

namespace proteon::ui
{
struct Macros final : Page
{
    std::array<Knob, 4> k;
    std::vector<std::unique_ptr<Btn>> btn;

    explicit Macros (State& s) : Page (s)
    {
        for (int i = 0; i < 4; ++i)
        {
            auto& x = k[(size_t) i];
            x.accent = col::amber;
            addAndMakeVisible (x);
            x.onStart = [this] { lab.remember ("macroval"); };
            x.onChange = [this, i] (float v) { lab.set ({ kMacroBlock, i }, v); };
            auto b = std::make_unique<Btn> ("EFFACER", [this, i] { lab.clearMacro (i); });
            b->size = 11;
            addAndMakeVisible (*b);
            btn.push_back (std::move (b));
            auto d = std::make_unique<Btn> (
                "DESSINER",
                [this, i]
                {
                    st.lane = { kMacroBlock, i };
                    st.tab = 1;
                    st.refresh();
                },
                "Automation de ce macro");
            d->size = 11;
            addAndMakeVisible (*d);
            btn.push_back (std::move (d));
        }
    }

    void resized () override
    {
        for (int i = 0; i < 4; ++i)
        {
            const int x = 10 + i * 394;
            k[(size_t) i].setBounds (x + 14, 44, 96, 110);
            btn[(size_t) i * 2]->setBounds (x + 14, 172, 96, 24);
            btn[(size_t) i * 2 + 1]->setBounds (x + 14, 202, 96, 24);
        }
    }

    void rebuild () override
    {
        auto* c = lab.current();
        for (int i = 0; i < 4; ++i)
        {
            k[(size_t) i].setVisible (c != nullptr);
            if (c)
            {
                ParamInfo p;
                p.name = c->macros[(size_t) i].name;
                k[(size_t) i].set (p, c->macros[(size_t) i].value);
            }
        }
        for (auto& b : btn)
            b->setVisible (c != nullptr);
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        auto* c = lab.current();
        if (! c)
            return;
        const auto blocks = blocksOf (*c);
        for (int i = 0; i < 4; ++i)
        {
            const juce::Rectangle<float> r (10.0f + (float) i * 394, 6, 384, (float) getHeight() - 14);
            frame (g, r, col::well, col::line);
            g.setColour (col::text);
            g.setFont (titleFont (14));
            g.drawText (
                "MACRO " + String (i + 1), r.withTrimmedLeft (14).removeFromTop (30), juce::Justification::centredLeft);
            auto in = r.withTrimmedLeft (130).withTrimmedTop (38).toNearestInt();
            const auto& t = c->macros[(size_t) i].targets;
            g.setFont (font (12));
            if (t.empty())
            {
                g.setColour (col::dim);
                g.drawFittedText (
                    U8 ("Rien n'est relié. Dans CONSTRUCTION, clic droit sur un potard puis « Relier au macro ")
                        + String (i + 1) + U8 (" »."),
                    in.removeFromTop (70).withTrimmedRight (10), juce::Justification::topLeft, 4);
            }
            for (size_t n = 0; n < t.size() && n < 8; ++n)
            {
                const auto* p = paramInfo (blocks, t[n].t);
                String title;
                for (auto& b : blocks)
                    if (b.id == t[n].t.block)
                        title = b.title;
                auto l = in.removeFromTop (21);
                g.setColour (col::text);
                g.drawText (p ? title + " / " + p->name : String ("(module absent)"), l.removeFromLeft (170),
                    juce::Justification::left, true);
                g.setColour (col::dim);
                if (p)
                    g.drawText (p->text (p->fromNorm (t[n].lo)) + " > " + p->text (p->fromNorm (t[n].hi)),
                        l.withTrimmedRight (8), juce::Justification::right, true);
            }
        }
    }
};

std::unique_ptr<Page> makeMacrosPage (State& s)
{
    return std::make_unique<Macros> (s);
}
} // namespace proteon::ui
