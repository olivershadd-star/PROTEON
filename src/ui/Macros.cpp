// PROTEON - ANKS Labs
// A droite : les huit macros de la piste. Main, LFO, dessin ou geste enregistre, comme dans MODULAR.
#include "Editor.h"

namespace proteon::ui
{
// Le nom court d'une cible : « A · Frequence »
String macroTargetName (const State& st, Target t)
{
    const auto* c = st.lab.current();
    if (c && t.block == kMacroBlock && t.param >= 0 && t.param < kMacros)
        return "Macro " + String (t.param + 1) + U8 (" · ") + calm (c->macros[(size_t) t.param].name);
    const auto* i = paramInfo (st.blocks, t);
    if (! c || ! i)
        return U8 ("réglage absent");
    String place = "Source";
    for (int k = 0; k < (int) c->chain.size(); ++k)
    {
        const auto& m = c->chain[(size_t) k];
        bool here = m.id == t.block;
        for (auto& kid : m.kids)
            here |= kid.id == t.block;
        if (here)
            place = String::charToString ((juce::juce_wchar) ('A' + k));
    }
    if (place == "Source")
        if (const auto* b = st.block (t.block))
            place = b->title;
    return place + U8 (" · ") + i->shown();
}

// La courbe d'un macro sur sa duree : LFO, dessin ou geste
void paintMotion (juce::Graphics& g, juce::Rectangle<float> r, const Macro& m, juce::Colour c, float thick)
{
    const bool steps = m.move == Move::Drawing && m.drawing.shape == Drawing::Steps && ! m.drawing.empty();
    juce::Path p;
    auto y = [&] (float v) { return r.getBottom() - 1.5f - v * (r.getHeight() - 3); };
    const double period = m.period16();
    if (period <= 0)
    {
        g.setColour (c);
        g.fillRect (r.getX(), y (m.value) - thick / 2, r.getWidth(), thick);
        return;
    }
    // un LFO montre deux tours, le reste sa duree
    const double span = m.move == Move::Lfo ? period * 2 : period;
    const int n = steps ? m.drawing.bars * 16 : (int) r.getWidth();
    for (int i = 0; i <= n; ++i)
    {
        const float x = r.getX() + r.getWidth() * (float) i / (float) n;
        const float v = m.at (std::min (span * (i + (steps ? 0.5 : 0.0)) / n, span - 1e-6));
        if (i == 0)
            p.startNewSubPath (x, y (v));
        else if (steps)
        {
            p.lineTo (x, p.getCurrentPosition().y);
            if (i < n)
                p.lineTo (x, y (v));
        }
        else
            p.lineTo (x, y (v));
    }
    g.setColour (c);
    g.strokePath (p, juce::PathStrokeType (thick));
}

struct MacroCard final : juce::Component, juce::SettableTooltipClient
{
    State& st;
    Lab& lab;
    const int index;
    Knob knob;
    Btn pen { Icon::Pen,
        [this]
        {
            st.drawMacro = index;
            st.show (View::Draw);
        },
        "Dessiner son mouvement" },
        more { Icon::More, [this] { menu(); }, "LFO, cibles, nom" },
        rec { "Rec", [this] { lab.recordGesture (index); }, U8 ("Enregistre ton geste sur un tour de boucle") },
        clear { "Effacer", [this] { lab.stopMotion (index); }, U8 ("Arrête le mouvement : retour à la main") },
        midi { "MIDI", [this] { learn(); },
            U8 ("Clique, puis tourne un potard de ton contrôleur. Maj + clic : oublier") };
    int head = -1, blink = 0;

    MacroCard (State& s, int i) : st (s), lab (s.lab), index (i)
    {
        knob.radius = 26;
        knob.named = false;
        ParamInfo p;
        p.name = "Macro " + String (i + 1);
        knob.set (p, 0);
        knob.onStart = [this] { lab.remember ("macroval" + String (index)); };
        knob.onChange = [this] (float v) { st.change ({ kMacroBlock, index }, knob.info, v); };
        knob.extendMenu = [this] (juce::PopupMenu& m) { st.extend (m, { kMacroBlock, index }); };
        knob.onMenu = [this] (int r) { st.chosen ({ kMacroBlock, index }, r); };
        pen.colour = midi.colour = col::amber;
        for (auto* c : std::initializer_list<juce::Component*> { &knob, &pen, &more, &rec, &clear, &midi })
            addAndMakeVisible (c);
    }

    const Macro* data() const
    {
        const auto* c = lab.current();
        return c ? &c->macros[(size_t) index] : nullptr;
    }

    void learn()
    {
        if (juce::ModifierKeys::getCurrentModifiers().isShiftDown())
            lab.forgetController (index);
        else
            lab.learn (index);
    }

    void resized() override
    {
        pen.setBounds (126, 7, 22, 19);
        more.setBounds (151, 7, 22, 19);
        knob.setBounds (6, 42, 80, 78);
        rec.setBounds (92, 45, 81, 20);
        clear.setBounds (92, 69, 81, 20);
        midi.setBounds (92, 93, 81, 20);
    }

    juce::Rectangle<float> screen() const { return { 8, 128, 164, 36 }; }

    void rebuild()
    {
        const auto* m = data();
        for (auto* c : getChildren())
            c->setVisible (m != nullptr);
        if (m)
        {
            knob.accent = accent (*m);
            knob.update (m->value);
            knob.setAlpha (m->targets.empty() ? 0.45f : 1.0f);
            pen.setOn (m->move == Move::Drawing && m->moves());
            clear.setEnabled (m->moves());
        }
        tick();
        repaint();
    }

    juce::Colour accent (const Macro& m) const
    {
        if (m.targets.empty())
            return col::faint;
        const auto* b = st.block (m.targets.front().t.block);
        return col::of (b ? b->origin : Origin::RandomizerX);
    }

    void tick()
    {
        const auto* m = data();
        if (! m)
            return;
        knob.update (m->value);
        ++blink;
        const bool mine = lab.gestureMacro() == index;
        rec.setOn (mine && (lab.gestureRunning() || blink % 12 < 6));
        const int cc = lab.controllerOf (index);
        midi.setText (
            lab.learning() == index ? String ("tourne...") : (cc < 0 ? String ("MIDI") : "CC " + String (cc % 1000)));
        midi.setOn (lab.learning() == index && blink % 12 < 6);
        int now = -1;
        float ghost = -1;
        if (m->moves() && lab.core.playing)
        {
            const double clip = lab.current()->clipLen16 (lab.variant()), pos = lab.core.pos16;
            const double in = pos - std::floor (pos / clip) * clip,
                         span = m->period16() * (m->move == Move::Lfo ? 2 : 1);
            now = (int) (screen().getX() + std::fmod (in, span) / span * screen().getWidth());
            ghost = m->targets.empty() ? -1.0f : m->at (in);
        }
        knob.setGhost (ghost);
        if (now == head)
            return;
        for (int x : { head, now })
            if (x >= 0)
                repaint (x - 2, (int) screen().getY(), 5, (int) screen().getHeight());
        head = now;
    }

    void rename()
    {
        if (const auto* m = data())
            ask ("Nom du macro " + String (index + 1), {}, m->name,
                [&s = st, i = index] (const String& name)
                {
                    if (name.trim().isNotEmpty())
                        s.lab.setMacro (i, "nom", [&] (Macro& x) { x.name = name.trim().substring (0, 16); });
                });
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        if (e.y < 40)
            rename();
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (! data())
            return;
        if (e.mods.isPopupMenu())
            menu();
        else if (screen().contains (e.position))
        {
            st.drawMacro = index;
            st.show (View::Draw);
        }
    }

    void menu()
    {
        const auto* m = data();
        if (! m)
            return;
        juce::PopupMenu p, waves, cycles, depths, targets;
        for (int i = 0; i < 6; ++i)
            waves.addItem (20 + i, calm (lfoWaves()[i]), true, m->wave == i);
        for (int i = 0; i < macroCycles().size(); ++i)
            cycles.addItem (30 + i, macroCycles()[i], true, m->cycle == i);
        for (int d : { 10, 25, 50, 75, 100 })
            depths.addItem (100 + d, String (d) + " %", true, juce::roundToInt (m->depth * 100) == d);
        for (int i = 0; i < (int) m->targets.size(); ++i)
            targets.addItem (300 + i, U8 ("Détacher : ") + macroTargetName (st, m->targets[(size_t) i].t));
        p.addSectionHeader ("Macro " + String (index + 1) + "  " + m->name);
        p.addItem (1, U8 ("À la main"), true, m->move == Move::Hand);
        p.addItem (2, "LFO", true, m->move == Move::Lfo);
        p.addItem (3, "Dessin", true, m->move == Move::Drawing);
        p.addItem (4, U8 ("Geste enregistré"), ! m->gesture.empty(), m->move == Move::Gesture);
        p.addSeparator();
        p.addSubMenu ("Forme du LFO", waves);
        p.addSubMenu (U8 ("Durée du LFO"), cycles);
        p.addSubMenu ("Amplitude du LFO", depths);
        p.addSeparator();
        p.addSubMenu ("Cibles (" + String ((int) m->targets.size()) + ")", targets, ! m->targets.empty());
        p.addItem (5, "Renommer");
        p.addItem (6, "Oublier le potard MIDI", lab.controllerOf (index) >= 0);
        p.addItem (7, "Tout effacer");
        p.showMenuAsync (
            juce::PopupMenu::Options().withTargetScreenArea (more.getScreenBounds()), [this] (int r) { chosen (r); });
    }

    void chosen (int r)
    {
        if (r == 0 || ! data())
            return;
        if (r == 3 && data()->drawing.empty())
        {
            st.drawMacro = index;
            st.show (View::Draw);
            return;
        }
        if (r <= 4)
            lab.setMacro (index, "mouvement", [r] (Macro& m) { m.move = (Move) (r - 1); });
        else if (r == 5)
            rename();
        else if (r == 6)
            lab.forgetController (index);
        else if (r == 7)
            lab.clearMacro (index);
        else if (r >= 300)
            lab.setMacro (index, "cible",
                [r] (Macro& m)
                {
                    if (r - 300 < (int) m.targets.size())
                        m.targets.erase (m.targets.begin() + (r - 300));
                });
        else
            lab.setMacro (index, "lfo",
                [r] (Macro& m)
                {
                    m.move = Move::Lfo;
                    if (r >= 100)
                        m.depth = (float) (r - 100) / 100;
                    else if (r >= 30)
                        m.cycle = r - 30;
                    else
                        m.wave = r - 20;
                });
        st.refresh();
    }

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        const bool shown = st.view == View::Draw && st.drawMacro == index;
        frame (g, r, 14, col::well, shown ? col::red : col::edge);
        const auto* m = data();
        if (! m)
        {
            g.setColour (col::faint);
            g.setFont (title (13));
            g.drawText ("Macro " + String (index + 1), 14, 5, 110, 20, juce::Justification::centredLeft);
            return;
        }
        const bool tied = ! m->targets.empty();
        g.setColour (tied ? col::text : col::dim);
        g.setFont (title (13.5f));
        const auto name = m->name.isEmpty() ? "Macro " + String (index + 1) : m->name;
        g.drawFittedText (calm (name), 14, 5, 108, 20, juce::Justification::centredLeft, 1, 0.75f);
        String to = U8 ("non assignée");
        if (tied)
        {
            to = macroTargetName (st, m->targets.front().t);
            if (m->targets.size() > 1)
                to += "  + " + String ((int) m->targets.size() - 1);
        }
        g.setColour (tied ? (accent (*m) == col::amber ? col::amberText : col::redText) : col::faint);
        g.setFont (body (11.5f));
        g.drawFittedText (to, 14, 25, 160, 15, juce::Justification::centredLeft, 1, 0.75f);
        const auto s = screen();
        g.setColour (juce::Colour (0xff2c272d));
        g.fillRect (s.getX(), s.getBottom() - 1, s.getWidth(), 1.0f);
        for (int i = 1; i < 4; ++i)
            g.fillRect (s.getX() + s.getWidth() * (float) i / 4, s.getY(), 1.0f, s.getHeight());
        paintMotion (
            g, s, *m, tied ? (accent (*m) == col::amber ? col::amber : col::redText) : juce::Colour (0xff4a434a), 1.6f);
        if (head >= 0)
        {
            g.setColour (col::hot);
            g.fillRect ((float) head - 0.7f, s.getY(), 1.4f, s.getHeight());
        }
    }
};

struct Macros final : Part
{
    std::array<std::unique_ptr<MacroCard>, kMacros> cards;

    explicit Macros (State& s) : Part (s)
    {
        for (int i = 0; i < kMacros; ++i)
        {
            cards[(size_t) i] = std::make_unique<MacroCard> (s, i);
            addAndMakeVisible (*cards[(size_t) i]);
        }
    }

    void resized() override
    {
        for (int i = 0; i < kMacros; ++i)
            cards[(size_t) i]->setBounds (8 + (i % 2) * 184, 40 + (i / 2) * 179, 180, 173);
    }

    void rebuild() override
    {
        for (auto& c : cards)
            c->rebuild();
    }

    void tick() override
    {
        for (auto& c : cards)
            c->tick();
    }

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        frame (g, r, 18, col::panel, col::edge);
        accents (g, r, 18, col::red);
        g.setColour (col::text);
        g.setFont (title (16, Weight::Bold));
        g.drawText ("MACROS", 14, 6, 80, 22, juce::Justification::centredLeft);
        g.setColour (col::dim);
        g.setFont (body (11.5f));
        g.drawText (U8 ("geste · LFO · dessin"), 92, 9, 200, 18, juce::Justification::centredLeft);
    }
};

PartPtr makeMacros (State& s)
{
    return std::make_unique<Macros> (s);
}
} // namespace proteon::ui
