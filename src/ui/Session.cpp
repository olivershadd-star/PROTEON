// PROTEON - ANKS Labs
// La console et ses cases : une colonne par piste.
#include "Editor.h"
#include "Strip.h"

namespace proteon::ui
{
struct Session final : Part
{
    std::vector<std::unique_ptr<Strip>> strips;
    Btn b1 { "01-08",
        [this]
        {
            st.bank = 0;
            st.refresh();
        } },
        b2 { "09-16",
            [this]
            {
                st.bank = 8;
                st.refresh();
            } },
        c1 { "A-D",
            [this]
            {
                st.cells = 0;
                st.refresh();
            } },
        c2 { "E-H",
            [this]
            {
                st.cells = 4;
                st.refresh();
            } },
        mixer { "TABLE DE MIXAGE", [this] { st.showMixer (true); },
            U8 ("Toutes les pistes en grand : volumes, filtres, retours, limiteur") },
        halt { U8 ("TOUT ARRÊTER"), [this] { lab.stopAll(); } };

    explicit Session (State& s) : Part (s)
    {
        title = "SESSION";
        for (int i = 0; i < 8; ++i)
        {
            strips.push_back (std::make_unique<Strip> (s, i));
            addAndMakeVisible (*strips.back());
        }
        for (auto* b : { &b1, &b2, &c1, &c2, &halt, &mixer })
        {
            b->size = 11.5f;
            addAndMakeVisible (b);
        }
    }

    void resized() override
    {
        const int w = (getWidth() - 12) / 8;
        for (int i = 0; i < 8; ++i)
            strips[(size_t) i]->setBounds (6 + i * w, 38, w - 3, getHeight() - 44);
        mixer.setBounds (112, 7, 140, 23);
        halt.setBounds (getWidth() - 488, 7, 108, 23);
        c1.setBounds (getWidth() - 306, 7, 46, 23);
        c2.setBounds (getWidth() - 257, 7, 46, 23);
        b1.setBounds (getWidth() - 142, 7, 64, 23);
        b2.setBounds (getWidth() - 75, 7, 64, 23);
    }

    void rebuild() override
    {
        b1.setOn (st.bank == 0);
        b2.setOn (st.bank == 8);
        c1.setOn (st.cells == 0);
        c2.setOn (st.cells == 4);
        for (auto& s : strips)
            s->rebuild();
    }

    void tick() override
    {
        for (auto& s : strips)
            s->tick();
    }

    void paint (juce::Graphics& g) override
    {
        Panel::paint (g);
        g.setColour (col::dim);
        g.setFont (font (11));
        g.drawText ("VARIANTES", getWidth() - 366, 0, 58, 36, juce::Justification::centredLeft);
        g.drawText ("BANQUE", getWidth() - 194, 0, 50, 36, juce::Justification::centredLeft);
    }
};

std::unique_ptr<Part> makeSession (State& s)
{
    return std::make_unique<Session> (s);
}
} // namespace proteon::ui
