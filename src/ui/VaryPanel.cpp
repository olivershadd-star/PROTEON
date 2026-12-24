// PROTEON - ANKS Labs
// Page SEQUENCE, a gauche : les huit variantes, VARIER et les gestes sur tout le motif.
#include "SeqModel.h"

namespace proteon::ui
{
namespace
{
// Le curseur "leger - mechant"
struct Amount final : juce::Component, juce::SettableTooltipClient
{
    explicit Amount (State& s) : st (s) { setTooltip (U8 ("De presque pareil à méconnaissable")); }

    State& st;

    void set (float v)
    {
        st.amount = juce::jlimit (0.0f, 1.0f, v);
        repaint();
    }

    void mouseDown (const juce::MouseEvent& e) override { mouseDrag (e); }

    void mouseDrag (const juce::MouseEvent& e) override { set (((float) e.x - 8) / (float) (getWidth() - 16)); }

    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override
    {
        set (st.amount + (w.deltaY > 0 ? 0.05f : -0.05f));
    }

    void paint (juce::Graphics& g) override
    {
        const float y = (float) getHeight() / 2, w = (float) getWidth() - 16, x = 8 + w * st.amount;
        g.setColour (col::lineHi);
        g.fillRoundedRectangle (8, y - 2, w, 4, 2);
        g.setColour (col::amber);
        g.fillRoundedRectangle (8, y - 2, x - 8, 4, 2);
        g.setColour (col::text);
        g.fillEllipse (x - 7, y - 7, 14, 14);
    }
};

// Une lettre de variante, avec son petit cadenas
struct VariantBtn final : Btn
{
    bool kept = false;

    void paint (juce::Graphics& g) override
    {
        Btn::paint (g);
        if (! kept)
            return;
        g.setColour (col::amber);
        g.fillRect (getWidth() - 10, 4, 6, 5);
        g.drawRoundedRectangle ((float) getWidth() - 9, 1.5f, 4, 5, 2, 1);
    }
};
} // namespace

struct VaryPanel final : Page
{
    SeqModel& model;
    std::array<VariantBtn, 8> vars;
    Btn vary, one, song, up, down, wipe;
    Amount amount { st };

    explicit VaryPanel (SeqModel& m) : Page (m.st), model (m)
    {
        for (int i = 0; i < 8; ++i)
        {
            auto& b = vars[(size_t) i];
            b.text = letter (i);
            b.setTooltip ("Variante " + letter (i) + U8 (". Clic droit : verrouiller, copier"));
            b.onClick = [this, i]
            {
                lab.selectVariant (i);
                st.refresh();
            };
            b.onRight = [this, i] { menu (i); };
            addAndMakeVisible (b);
        }
        auto button = [this] (Btn& b, const String& text, const String& tip, std::function<void()> f)
        {
            b.text = text;
            b.size = 11;
            b.onClick = std::move (f);
            b.setTooltip (tip);
            addAndMakeVisible (b);
        };
        button (vary, "VARIER",
            U8 ("Fabrique les autres variantes à partir de celle qui est choisie. Celles que tu verrouilles (clic "
                "droit) ne bougent pas."),
            [this]
            {
                lab.varySteps (st.wholeSong, st.amount);
                st.refresh();
            });
        vary.size = 15;
        vary.on = true;
        button (one, "PISTE", U8 ("VARIER agit sur la piste choisie"), [this] { scope (false); });
        button (song, "MORCEAU",
            U8 ("VARIER agit sur toutes les pistes, sauf le kick techno et les pistes verrouillées"),
            [this] { scope (true); });
        button (up, "OCT +", {}, [this] { shift (12); });
        button (down, "OCT -", {}, [this] { shift (-12); });
        button (wipe, "VIDER", "Efface les pas de cette variante",
            [this] { model.change ("vider", [] (Pattern& p) { p.steps = {}; }); });
        addAndMakeVisible (amount);
    }

    void scope (bool wholeSong)
    {
        st.wholeSong = wholeSong;
        model.rebuild();
    }

    void shift (int d)
    {
        model.change ("octave",
            [this, d] (Pattern& p)
            {
                for (auto& s : p.steps)
                    if (s.on)
                        s.note = juce::jlimit (0, 127, s.note + d);
                model.low = juce::jlimit (0, 127 - SeqModel::kRows, model.low + d);
            });
    }

    void menu (int v)
    {
        if (! lab.current())
            return;
        juce::PopupMenu m, copy;
        for (int i = 0; i < 8; ++i)
            copy.addItem (10 + i, "Variante " + letter (i), i != v);
        m.addItem (1, U8 ("Verrouiller : VARIER n'y touche plus"), true, (lab.track().kept >> v & 1) != 0);
        m.addSubMenu ("Copier vers", copy);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&vars[(size_t) v]),
            [this, v] (int r)
            {
                if (r == 1)
                    lab.keepVariant (v);
                if (r >= 10)
                    lab.copyVariant (v, r - 10);
                if (r)
                    st.refresh();
            });
    }

    void resized() override
    {
        for (int i = 0; i < 8; ++i)
            vars[(size_t) i].setBounds (10 + (i % 4) * 42, 8 + (i / 4) * 34, 38, 29);
        vary.setBounds (10, 84, 164, 34);
        amount.setBounds (6, 124, 172, 22);
        one.setBounds (10, 168, 80, 26);
        song.setBounds (94, 168, 80, 26);
        up.setBounds (10, 226, 52, 26);
        down.setBounds (66, 226, 52, 26);
        wipe.setBounds (122, 226, 52, 26);
    }

    void rebuild() override
    {
        const bool has = model.pat() != nullptr;
        for (int i = 0; i < 8; ++i)
        {
            auto& b = vars[(size_t) i];
            b.setVisible (has);
            b.setOn (lab.variant() == i);
            const bool kept = lab.track().kept >> i & 1;
            if (kept != b.kept)
            {
                b.kept = kept;
                b.repaint();
            }
        }
        one.setOn (! st.wholeSong);
        song.setOn (st.wholeSong);
        for (auto* b : { &up, &down, &wipe })
            b->setVisible (model.driven());
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        g.setColour (col::dim);
        g.setFont (font (11));
        g.drawText (U8 ("léger"), 10, 146, 60, 14, juce::Justification::left);
        g.drawText (U8 ("méchant"), 100, 146, 74, 14, juce::Justification::right);
        const auto* c = lab.current();
        const bool foundation = c && isFoundation (lab.project, *c);
        String note = U8 ("Depuis ") + letter (lab.variant()) + U8 (", vers les 7 autres");
        if (foundation)
            note = U8 ("Kick techno : socle, intact");
        if (st.wholeSong)
            note = U8 ("Kick techno : jamais touché");
        g.setColour (foundation ? col::amber : col::dim);
        g.drawFittedText (note, 10, 200, 166, 18, juce::Justification::centredLeft, 1);
    }
};

std::unique_ptr<Page> makeVaryPanel (SeqModel& m)
{
    return std::make_unique<VaryPanel> (m);
}
} // namespace proteon::ui
