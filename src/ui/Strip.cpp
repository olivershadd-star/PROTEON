// PROTEON - ANKS Labs
// Le bandeau du bas, toujours visible : transport, tempo, pas choisi, GENERER, VARIER et les 16 pas.
#include "SeqModel.h"

namespace proteon::ui
{
struct FillBtn final : Btn // enfonce = FILL ; clic droit = le garder enfonce
{
    explicit FillBtn (Lab& l) : lab (l)
    {
        text = "Fill";
        colour = col::amber;
        setTooltip (
            U8 ("Maintenir : joue les pas marqués FILL, tait les !FILL. Clic droit : rester enfoncé. Touche F."));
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
        lab.say (U8 ("Aucun pas FILL dans ce qui joue : Générer > Ajouter un FILL, ou choisis FILL dans Condition."));
    }
};

struct Strip final : Part
{
    static constexpr int kTop = 45, kHeight = 53;
    SeqModel model { st };
    Btn stop { Icon::Stop, [this] { halt(); }, U8 ("Arrêter ; un deuxième clic revient au début") },
        play { Icon::Play, [this] { lab.play (! lab.core.playing); }, "Lecture (barre d'espace)" },
        metro { Icon::Metronome, [this] { lab.core.metronome = ! lab.core.metronome; }, U8 ("Métronome") },
        slower { Icon::Left, [this] { tempo (lab.project.bpm - 1); }, "Tempo moins" },
        faster { Icon::Right, [this] { tempo (lab.project.bpm + 1); }, "Tempo plus" };
    ValueBox bpm;
    std::array<ValueBox, 3> step; // note, velocite, duree
    std::array<Btn, 4> pages;
    Btn gen { U8 ("Générer"), [this] { generateMenu (st, &gen); }, U8 ("Le menu de KINETAKT, sur le motif affiché") },
        vary { "Varier", [this] { doVary(); },
            U8 ("Fabrique les autres variantes à partir de celle-ci. Force et étendue : vue KINETAKT") },
        rec { "Live rec", [this] { lab.setRecording (! lab.core.recording); },
            U8 ("Enregistre dans le motif ce que tu joues sur ton clavier MIDI") },
        direct { "Direct", [this] { lab.setDirect (! lab.directLatched()); },
            U8 ("La piste choisie joue en direct, clavier MIDI compris") };
    FillBtn fill { lab };
    int head = -1;

    explicit Strip (State& s) : Part (s)
    {
        ParamInfo t;
        t.name = "Tempo";
        t.min = 40;
        t.max = 250;
        t.def = 128;
        t.unit = "bpm";
        bpm.strong = true;
        bpm.size = 16;
        bpm.say = [] (float v) { return String (v, v == std::round (v) ? 0 : 1).replaceCharacter ('.', ','); };
        bpm.set (t, 128);
        bpm.onStart = [this] { lab.remember ("tempo"); };
        bpm.onChange = [this] (float v) { lab.setBpm (std::round (v)); };
        addAndMakeVisible (bpm);
        const auto infos = trigInfos();
        for (int i = 0; i < 3; ++i)
        {
            auto& b = step[(size_t) i];
            b.set (infos[(size_t) i], infos[(size_t) i].def);
            b.onStart = [this] { lab.remember ("motif"); };
            b.onChange = [this, i] (float v) { model.edit ([i, v] (Step& x) { setTrig (x, i, v); }, true); };
            addAndMakeVisible (b);
        }
        for (int i = 0; i < 4; ++i)
        {
            auto& b = pages[(size_t) i];
            b.text = String (i + 1);
            b.size = 10.5f;
            b.onClick = [this, i] { showPage (i); };
            b.setTooltip ("Pas " + String (i * 16 + 1) + U8 (" à ") + String (i * 16 + 16));
            addAndMakeVisible (b);
        }
        play.on = true;
        metro.colour = direct.colour = col::amber;
        for (auto* b :
            std::initializer_list<Btn*> { &stop, &play, &metro, &slower, &faster, &gen, &vary, &fill, &rec, &direct })
            addAndMakeVisible (b);
    }

    void halt()
    {
        if (! lab.core.playing)
            lab.core.seek (0);
        lab.play (false);
    }

    void tempo (double b)
    {
        lab.remember ("tempo");
        lab.setBpm (std::round (b));
    }

    void doVary()
    {
        lab.varySteps (st.wholeSong, st.amount);
        st.refresh();
    }

    void resized() override
    {
        stop.setBounds (16, 9, 32, 27);
        play.setBounds (51, 9, 50, 27);
        metro.setBounds (104, 9, 28, 27);
        bpm.setBounds (140, 9, 56, 27);
        slower.setBounds (199, 9, 20, 27);
        faster.setBounds (221, 9, 20, 27);
        step[0].setBounds (337, 9, 56, 27);
        step[1].setBounds (432, 9, 42, 27);
        step[2].setBounds (519, 9, 62, 27);
        for (int i = 0; i < 4; ++i)
            pages[(size_t) i].setBounds (590 + i * 23, 9, 21, 27);
        const int ex = getWidth() - 1080;
        gen.setBounds (694 + ex, 9, 80, 27);
        vary.setBounds (778 + ex, 9, 80, 27);
        fill.setBounds (862 + ex, 9, 58, 27);
        rec.setBounds (924 + ex, 9, 78, 27);
        direct.setBounds (1006 + ex, 9, 62, 27);
    }

    void rebuild() override
    {
        play.setOn (lab.core.playing);
        bpm.update ((float) lab.project.bpm);
        auto* p = model.pat();
        if (p)
            model.tidy (*p);
        const bool notes = p && model.driven();
        for (auto& b : step)
        {
            b.setEnabled (notes);
            b.setAlpha (notes ? 1.0f : 0.4f);
        }
        for (int i = 0; i < 4; ++i)
        {
            auto& b = pages[(size_t) i];
            b.setEnabled (p != nullptr);
            b.setOn (p && st.stepPage == i);
            b.setAlpha (p && i * 16 < p->length ? 1.0f : 0.45f);
        }
        if (p)
            for (int i = 0; i < 3; ++i)
                step[(size_t) i].update (valueOf (*p, i));
        for (auto* b : { &gen, &vary, &rec, &direct })
            b->setEnabled (p != nullptr);
        repaint();
    }

    float valueOf (const Pattern& p, int knob) const
    {
        const int i = model.shownStep();
        const auto& s = p.steps[(size_t) i];
        if (knob == 0 && ! s.on)
            return (float) SeqModel::noteFor (p, i);
        return getTrig (s, knob);
    }

    void tick() override
    {
        metro.setOn (lab.core.metronome);
        rec.setOn (lab.core.recording);
        fill.setOn (lab.core.fill);
        direct.setOn (lab.liveActive());
        play.setOn (lab.core.playing);
        const auto* p = model.pat();
        int now = -1;
        if (p && lab.core.playing && lab.core.sounding[(size_t) lab.selected] == lab.variant())
            now = (int) ((juce::int64) std::floor (lab.core.pos16 * speedFactor (p->speed)) % p->length);
        if (now == head)
            return;
        const int old = head;
        head = now;
        for (int i : { old, now })
            if (i >= model.first() && i < model.first() + 16)
                repaint (cell (i - model.first()).expanded (3).withTrimmedBottom (-6).toNearestInt());
    }

    void showPage (int i)
    {
        const auto* p = model.pat();
        if (! p)
            return;
        if (i * 16 < p->length)
        {
            st.showStep (i * 16);
            return;
        }
        const int end = i * 16 + 16;
        juce::PopupMenu m;
        m.addItem (1, U8 ("Allonger jusqu'à ") + String (end) + U8 (" pas, en recopiant le motif"));
        m.addItem (2, "Allonger avec des pas vides");
        m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (pages[(size_t) i].getScreenBounds()),
            [this, end] (int r)
            {
                if (r == 0)
                    return;
                model.change ("allonger",
                    [end, r] (Pattern& q)
                    {
                        const int old = q.length;
                        q.length = end;
                        for (int k = old; k < end; ++k)
                            q.steps[(size_t) k] = r == 1 ? q.steps[(size_t) (k % old)] : Step();
                    });
                st.showStep (end - 16);
            });
    }

    juce::Rectangle<float> cell (int i) const
    {
        const float w = stepWidth (getWidth());
        return { kStepLeft + (float) i * w, (float) kTop, w - 5, (float) kHeight };
    }

    // Une touche : clic droit la tient, clic l'allume et la choisit, reclic l'eteint
    void mouseDown (const juce::MouseEvent& e) override
    {
        const auto* p = model.pat();
        if (! p)
            return;
        for (int k = 0; k < 16; ++k)
        {
            if (! cell (k).expanded (2, 0).contains (e.position))
                continue;
            const int s = model.first() + k;
            if (s >= p->length)
            {
                lab.say (U8 ("Ce pas est après la fin du motif : augmente la longueur dans KINETAKT."));
                return;
            }
            if (e.mods.isPopupMenu())
            {
                st.hold (s);
                st.refresh();
                return;
            }
            const bool was = p->steps[(size_t) s].on, chosen = st.step == s;
            st.step = s;
            if (! model.driven() || (was && ! chosen))
            {
                st.refresh();
                return;
            }
            model.change (was ? "pas-" : "pas+",
                [s, was] (Pattern& q)
                {
                    auto& x = q.steps[(size_t) s];
                    if (! was)
                        x.note = SeqModel::noteFor (q, s);
                    x.on = ! was;
                });
            return;
        }
    }

    // comme sur KINETAKT : la molette sur un pas verrouille le dernier potard touche
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        const auto* p = model.pat();
        const Target t = st.touched.block >= 0 ? st.touched : st.lockParam;
        const auto* i = p ? model.paramOf (t) : nullptr;
        if (! i)
            return;
        for (int k = 0; k < 16; ++k)
            if (const int s = model.first() + k; cell (k).contains (e.position) && s < p->length)
            {
                const auto& x = p->steps[(size_t) s];
                const int at = x.findLock (t);
                const float now = at >= 0 ? x.lock[(size_t) at].v : i->toNorm (lab.get (t));
                lab.remember ("molette");
                lab.lockSteps ({ s }, t, i->fromNorm (now + (w.deltaY > 0 ? 0.04f : -0.04f)));
                st.step = s;
                st.lockParam = t;
                st.refresh();
            }
    }

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        frame (g, r, 16, col::panel, col::edge);
        accents (g, r, 16, col::red);
        const auto* p = model.pat();
        const int held = (int) st.held.size();
        g.setColour (held ? col::hot : (p ? col::text : col::faint));
        g.setFont (title (13, Weight::Bold));
        g.drawFittedText (held > 1 ? String (held) + " pas" : "Pas " + String (model.shownStep() + 1), 250, 9, 46, 27,
            juce::Justification::centredLeft, 1, 0.7f);
        g.setColour (col::dim);
        g.setFont (body (11.5f));
        g.drawText ("Note", 306, 9, 30, 27, juce::Justification::centredLeft);
        g.drawText (U8 ("Vélo"), 404, 9, 28, 27, juce::Justification::centredLeft);
        g.drawText (U8 ("Durée"), 484, 9, 34, 27, juce::Justification::centredLeft);
        for (int k = 0; k < 16; ++k)
            paintCell (g, p, k);
    }

    void paintCell (juce::Graphics& g, const Pattern* p, int k) const
    {
        const auto r = cell (k).reduced (0.5f);
        const int i = model.first() + k;
        const bool in = p && i < p->length;
        const Step empty, &s = in ? p->steps[(size_t) i] : empty;
        const bool on = in && s.on && model.driven(), lonely = in && ! on && s.locks > 0, playing = in && i == head,
                   held = in && st.held.count (i) > 0, chosen = in && i == st.step;
        auto fill = on ? col::redFill : (lonely ? juce::Colour (0xff3b2a10) : juce::Colour (0xff17161b));
        if (playing)
            fill = fill.brighter (0.25f);
        g.setColour (in ? fill : col::well);
        g.fillRoundedRectangle (r, 2);
        auto edge = on ? col::red : (k % 4 == 0 ? juce::Colour (0xff4a424a) : col::edge);
        if (held)
            edge = juce::Colours::white;
        else if (chosen)
            edge = col::hot;
        g.setColour (in ? edge : col::edge.withAlpha (0.5f));
        g.drawRoundedRectangle (r.reduced (held || chosen ? 0.5f : 0), 2, held ? 3.0f : (chosen ? 2.0f : 1.0f));
        if (playing)
        {
            g.setColour (col::hot);
            g.fillRect (r.getX(), (float) kTop + kHeight + 3, r.getWidth(), 3.0f);
        }
        g.setColour (on || lonely ? juce::Colours::white : (in ? col::dim : col::faint.withAlpha (0.5f)));
        g.setFont (title (14, Weight::Bold));
        if (! on && ! lonely)
        {
            g.drawText (String (i + 1), r, juce::Justification::centred);
            return;
        }
        g.drawText (String (i + 1), r.withHeight (22), juce::Justification::centred);
        g.setColour (juce::Colour (0xffffe9dc));
        g.setFont (title (11.5f));
        g.drawText (on ? noteName (s.note) : String ("lock"), r.withTrimmedTop (20).withHeight (16),
            juce::Justification::centred);
        if (on)
        {
            g.setFont (body (11));
            g.drawText (tagOf (s), r.withTrimmedTop (35).withHeight (15), juce::Justification::centred);
        }
        if (s.locks > 0)
        {
            g.setColour (col::amber);
            g.fillEllipse (r.getRight() - 9, r.getY() + 4, 5.5f, 5.5f);
        }
    }
};

PartPtr makeStrip (State& s)
{
    return std::make_unique<Strip> (s);
}
} // namespace proteon::ui
