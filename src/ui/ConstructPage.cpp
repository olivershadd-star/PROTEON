// PROTEON - ANKS Labs
// CONSTRUCTION : la chaine de modules et l'automation.
#include "Editor.h"
#include "BlockBox.h"
#include "CurveEditor.h"

namespace proteon::ui
{
struct Construct final : Page
{
    juce::Viewport view;
    juce::Component strip;
    std::vector<std::unique_ptr<BlockBox>> boxes;
    Btn source { "SOURCE", [this] { sourceMenu(); } },
        plus { "+", [this] { addMenu(); }, U8 ("Ajouter un module MODULAR, un module RANDOMIZER X ou un sous-rack") };
    Curve curve;
    std::array<Knob, 4> macro;
    int lastX = -1;
    std::unique_ptr<juce::FileChooser> chooser;

    explicit Construct (State& s) : Page (s), curve (s)
    {
        view.setViewedComponent (&strip, false);
        view.setScrollBarsShown (false, true);
        view.setScrollBarThickness (9);
        addAndMakeVisible (view);
        addAndMakeVisible (source);
        addAndMakeVisible (curve);
        strip.addAndMakeVisible (plus);
        plus.size = 24;
        source.menu = true;
        source.size = 12;
        for (int i = 0; i < 4; ++i)
        {
            auto& k = macro[(size_t) i];
            k.accent = col::amber;
            addAndMakeVisible (k);
            k.onStart = [this] { lab.remember ("macroval"); };
            k.onChange = [this, i] (float v) { lab.set ({ kMacroBlock, i }, v); };
        }
    }

    void sourceMenu ()
    {
        auto* c = lab.current();
        if (! c)
            return;
        juce::PopupMenu m;
        m.addItem (1, U8 ("Voix RANDOMIZER X (celle du tirage)"), (bool) c->rx, c->source == SourceKind::Rx);
        m.addItem (2, "Oscillateurs A / B de MODULAR", true, c->source == SourceKind::Oscillators);
        m.addItem (3, "ZCR : les 200 presets de MODULAR", true, c->source == SourceKind::Zcr);
        m.addItem (4, "Wave : charger un son (WAV)...", true, c->source == SourceKind::Wave);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&source),
            [this] (int r)
            {
                if (r == 1)
                    lab.setSource (SourceKind::Rx);
                if (r == 2)
                    lab.setSource (SourceKind::Oscillators);
                if (r == 3)
                    lab.setSource (SourceKind::Zcr);
                if (r == 4)
                {
                    chooser = std::make_unique<juce::FileChooser> ("Choisir un son",
                        juce::File::getSpecialLocation (juce::File::userMusicDirectory), "*.wav;*.aif;*.aiff;*.flac");
                    chooser->launchAsync (
                        juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                        [this] (const juce::FileChooser& f)
                        {
                            if (f.getResult() != juce::File())
                                lab.loadWave (f.getResult());
                        });
                }
            });
    }

    void addMenu ()
    {
        if (! lab.current())
            return;
        juce::PopupMenu m, mod, rx, rk;
        std::map<String, juce::PopupMenu> a, b;
        const auto& all = catalog();
        for (int i = 0; i < (int) all.size(); ++i)
            if (all[(size_t) i].insertable)
                (all[(size_t) i].origin == Origin::Modular ? a : b)[all[(size_t) i].category].addItem (
                    100 + i, all[(size_t) i].name);
        for (auto& [n, x] : a)
            mod.addSubMenu (n, x);
        for (auto& [n, x] : b)
            rx.addSubMenu (n, x);
        const auto names = rackNames();
        for (int i = 0; i < names.size(); ++i)
            rk.addItem (1 + i, names[i]);
        m.addSubMenu ("MODULAR", mod);
        m.addSubMenu ("RANDOMIZER X", rx);
        m.addSubMenu (U8 ("Sous-racks RX (2 ou 3 briques)"), rk);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&plus),
            [this] (int r)
            {
                if (r >= 100)
                    lab.addModule (catalog()[(size_t) (r - 100)].type);
                else if (r > 0)
                    lab.addRack (r - 1);
            });
    }

    void resized () override
    {
        source.setBounds (8, 4, 190, 24);
        view.setBounds (8, 32, 1000, getHeight() - 36);
        curve.setBounds (1022, 2, 384, getHeight() - 8);
        for (int i = 0; i < 4; ++i)
            macro[(size_t) i].setBounds (1422 + (i % 2) * 78, 34 + (i / 2) * 104, 70, 88);
    }

    void rebuild () override
    {
        boxes.clear();
        auto* c = lab.current();
        int x = 0;
        const int h = view.getHeight() - 10;
        for (auto& b : st.blocks)
        {
            auto box = std::make_unique<BlockBox> (st, b);
            strip.addAndMakeVisible (*box);
            box->setBounds (x, 0, box->width(), h);
            x += box->width() + (b.parent ? 8 : 16);
            boxes.push_back (std::move (box));
        }
        plus.setVisible (c != nullptr);
        plus.setBounds (x, h / 2 - 30, 40, 60);
        strip.setSize (std::max (view.getWidth(), x + 50), h);
        static const char* const names[] = { "SOURCE : RANDOMIZER X", "SOURCE : OSCILLATEURS", "SOURCE : ZCR",
            "SOURCE : WAVE" };
        source.setText (c ? names[(int) c->source] : "SOURCE");
        source.setVisible (c != nullptr);
        for (int i = 0; i < 4; ++i)
        {
            auto& k = macro[(size_t) i];
            k.setVisible (c != nullptr);
            if (! c)
                continue;
            ParamInfo p;
            p.name = c->macros[(size_t) i].name;
            k.set (p, c->macros[(size_t) i].value);
        }
        curve.rebuild();
        scrollTo();
        repaint();
    }

    void scrollTo ()
    {
        if (st.firstBlock < (int) boxes.size() && ! boxes.empty())
        {
            const int x = boxes[(size_t) st.firstBlock]->getX();
            const int m = std::max (0, strip.getWidth() - view.getWidth());
            if (lastX < 0
                || std::abs (view.getViewPositionX() - std::min (x, m)) > boxes[(size_t) st.firstBlock]->getWidth())
                view.setViewPosition (std::min (x, m), 0);
            lastX = view.getViewPositionX();
        }
    }

    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override
    {
        view.setViewPosition (view.getViewPositionX() - (int) ((w.deltaY + w.deltaX) * 500), 0);
    }

    void tick () override
    {
        for (auto& b : boxes)
            b->tick();
        curve.tick();
        if (view.getViewPositionX() != lastX && ! boxes.empty())
        {
            // le MIDI Mix suit les modules visibles
            lastX = view.getViewPositionX();
            int f = 0;
            while (f + 1 < (int) boxes.size() && boxes[(size_t) f]->getRight() < lastX + 40)
                ++f;
            f = juce::jlimit (0, std::max (0, (int) boxes.size() - 3), f);
            if (f != st.firstBlock)
            {
                st.firstBlock = f;
                if (auto* r = findParentComponentOfClass<Root>())
                    for (auto* p : r->getChildren())
                        if (auto* part = dynamic_cast<Part*> (p); part && part->title == "MIDI MIX")
                            part->rebuild();
            }
        }
    }

    void paint (juce::Graphics& g) override
    {
        g.setColour (col::line);
        g.drawVerticalLine (1014, 4, (float) getHeight() - 8);
        g.drawVerticalLine (1412, 4, (float) getHeight() - 8);
        g.setColour (col::text);
        g.setFont (font (11.5f, true));
        g.drawText ("MACROS (PISTE)", 1424, 2, 150, 24, juce::Justification::centredLeft);
        if (! lab.current())
        {
            g.setColour (col::dim);
            g.setFont (font (14));
            g.drawText (
                U8 ("Cette piste est vide. Va dans RECHERCHE, ou clic droit sur son nom pour ajouter une piste."), 10,
                60, 990, 60, juce::Justification::centred);
            return;
        }
        g.setColour (col::dim);
        g.setFont (font (11));
        g.drawText (U8 ("Molette ou barre du bas pour parcourir la chaîne. Ambre = RANDOMIZER X, rouge = MODULAR."),
            212, 4, 640, 24, juce::Justification::centredLeft);
    }
};

std::unique_ptr<Page> makeConstructPage (State& s)
{
    return std::make_unique<Construct> (s);
}
} // namespace proteon::ui
