// PROTEON - ANKS Labs
// L'editeur du bas : ses cinq onglets, GENERER, FILL et LIVE REC.
#include "Editor.h"

namespace proteon::ui
{
struct FillBtn final : Btn // enfonce = FILL ; clic droit = le garder enfonce
{
    explicit FillBtn (Lab& l) : lab (l)
    {
        text = "FILL";
        onColour = col::amber;
        setTooltip (U8 (
            "Maintenir : joue les pas marqués FILL, tait les !FILL. Clic droit : rester enfoncé. Clavier : touche F."));
    }

    Lab& lab;
    bool latched = false;

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
            latched = ! latched;
        press (e.mods.isPopupMenu() ? latched : true);
    }

    void mouseUp (const juce::MouseEvent&) override { press (latched); }

    void press (bool b)
    {
        lab.core.fill = b;
        setOn (b);
        if (! b)
            return;
        for (int t = 0; t < kTracks; ++t)
            if (lab.project.usesFill (t, lab.project.tracks[(size_t) t].variant))
                return;
        lab.say (U8 ("Aucun pas FILL dans ce qui joue : GÉNÉRER > Ajouter un FILL, ou choisis FILL dans CONDITION."));
    }
};

struct Bottom final : Part
{
    FillBtn fill { lab };
    Btn gen { U8 ("GÉNÉRER"), [this] { generateMenu(); }, U8 ("Le menu de KINETAKT, sur le motif affiché") },
        rec { "LIVE REC", [this] { lab.setRecording (! lab.core.recording); },
            U8 ("Enregistre dans le motif ce que tu joues sur ton clavier MIDI") };
    std::array<std::unique_ptr<Page>, 5> pages;
    std::array<std::unique_ptr<Btn>, 5> tabs;

    explicit Bottom (State& s) : Part (s)
    {
        header = 38;
        for (auto* b : { &gen, &rec })
        {
            b->size = 12;
            addAndMakeVisible (b);
        }
        gen.menu = true;
        fill.size = 12;
        addAndMakeVisible (fill);
        pages[0] = makeSearchPage (s);
        pages[1] = makeConstructPage (s);
        pages[2] = makeSequence (s);
        pages[3] = makeMacrosPage (s);
        pages[4] = makeArrangePage (s);
        const char* const n[] = { "RECHERCHE", "CONSTRUCTION", "SÉQUENCE", "MACROS", "ARRANGEMENT" };
        for (int i = 0; i < 5; ++i)
        {
            tabs[(size_t) i] = std::make_unique<Btn> (U8 (n[i]),
                [this, i]
                {
                    st.tab = i;
                    st.refresh();
                });
            tabs[(size_t) i]->size = 12.5f;
            addAndMakeVisible (*tabs[(size_t) i]);
            addChildComponent (*pages[(size_t) i]);
        }
    }

    void resized() override
    {
        gen.setBounds (1116, 6, 150, 27);
        fill.setBounds (1276, 6, 120, 27);
        rec.setBounds (1406, 6, 170, 27);
        for (int i = 0; i < 5; ++i)
        {
            tabs[(size_t) i]->setBounds (330 + i * 146, 6, 142, 27);
            pages[(size_t) i]->setBounds (0, 40, getWidth(), getHeight() - 42);
        }
    }

    void rebuild() override
    {
        title = U8 ("ÉDITEUR PISTE : ") + String (lab.selected + 1).paddedLeft ('0', 2);
        subtitle = {};
        for (int i = 0; i < 5; ++i)
        {
            tabs[(size_t) i]->setOn (st.tab == i);
            pages[(size_t) i]->setVisible (st.tab == i);
        }
        pages[(size_t) st.tab]->rebuild();
        repaint (0, 0, getWidth(), 40);
    }

    void tick() override
    {
        rec.setOn (lab.core.recording);
        fill.setOn (lab.core.fill);
        pages[(size_t) st.tab]->tick();
    }

    void generateMenu()
    {
        juce::PopupMenu m;
        String knob;
        const auto* info = paramInfo (st.blocks, st.touched);
        if (info && lockable (*info, st.touched))
            knob = " : " + info->name;
        for (auto& g : generators())
            if (g.id == 0)
                m.addSeparator();
            else
                m.addItem (g.id,
                    U8 (g.name)
                        + (g.id == genLocks ? (knob.isEmpty() ? U8 (" (touche d'abord un potard)") : knob) : String()),
                    lab.current() != nullptr);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&gen),
            [this] (int r)
            {
                if (r > 0)
                {
                    lab.generateSteps (r, st.touched);
                    st.tab = 2;
                    if (r == genLocks)
                        st.lockParam = st.touched;
                    st.refresh();
                }
            });
    }

    void paint (juce::Graphics& g) override
    {
        Panel::paint (g);
        if (lab.current())
        {
            g.setColour (col::redHi);
            g.setFont (titleFont (17));
            g.drawText (lab.track().name, 206, 0, 120, header, juce::Justification::centredLeft);
        }
        g.setColour (col::line);
        g.drawHorizontalLine (39, 1, (float) getWidth() - 1);
    }
};

std::unique_ptr<Part> makeBottom (State& s)
{
    return std::make_unique<Bottom> (s);
}
} // namespace proteon::ui
