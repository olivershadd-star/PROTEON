// PROTEON - ANKS Labs
// La vue DESSIN : ses outils, ses menus, et ce qui change dans le macro ou l'automation.
#include "Draw.h"

namespace proteon::ui
{
namespace
{
String stamp (const char* tag)
{
    return tag + String (juce::Time::getMillisecondCounter()) + "-";
}
} // namespace

Draw::Draw (State& s) : Part (s)
{
    for (int i = 0; i <= kMacros; ++i)
    {
        auto& b = tabs[(size_t) i];
        b.size = 12;
        b.onClick = [this, i]
        {
            st.drawMacro = i;
            chosenTarget = 0;
            st.refresh();
        };
        addAndMakeVisible (b);
    }
    static const char* const moves[] = { "Main", "LFO", "Dessin", "Geste" };
    static const char* const names[] = { "Paliers", "Courbe", "Main levée", "Crayon" };
    for (int i = 0; i < 4; ++i)
    {
        auto& m = modes[(size_t) i];
        m.text = moves[i];
        m.onClick = [this, i] { setMove (i); };
        addAndMakeVisible (m);
        auto& b = shapes[(size_t) i];
        b.text = U8 (names[i]);
        b.colour = col::amber;
        b.onClick = [this, i]
        {
            if (i == 3)
            {
                pencil = ! pencil;
                rebuild();
            }
            else
                edit ([i] (Drawing& d) { d.shape = i; });
        };
        addAndMakeVisible (b);
    }
    for (int i = 0; i < 5; ++i)
    {
        auto& b = bars[(size_t) i];
        b.text = String (1 << i);
        b.colour = col::amber;
        b.setTooltip (String (1 << i) + (i ? " mesures" : " mesure"));
        b.onClick = [this, i] { edit ([i] (Drawing& d) { d.setBars (1 << i); }); };
        addAndMakeVisible (b);
    }
    forms.menu = target.menu = true;
    ParamInfo w, c, d;
    w.name = "Forme du LFO";
    for (auto& n : lfoWaves())
        w.choices.add (calm (n));
    w.max = 5;
    w.step = 1;
    c.name = U8 ("Durée du LFO");
    c.choices = macroCycles();
    c.max = 6;
    c.step = 1;
    c.def = 2;
    d.name = "Amplitude du LFO";
    d.def = 0.5f;
    wave.set (w, 0);
    cycle.set (c, 2);
    depth.set (d, 0.5f);
    auto lfo = [this] (ValueBox& b, void (*f) (Macro&, float))
    { b.onChange = [this, f] (float v) { lab.setMacro (macro(), "lfo", [f, v] (Macro& m) { f (m, v); }); }; };
    lfo (wave, [] (Macro& m, float v) { m.wave = (int) v; });
    lfo (cycle, [] (Macro& m, float v) { m.cycle = (int) v; });
    lfo (depth, [] (Macro& m, float v) { m.depth = v; });
    from.onChange = [this] (float v) { edge (v, true); };
    to.onChange = [this] (float v) { edge (v, false); };
    for (auto* x : std::initializer_list<juce::Component*> {
             &forms, &smooth, &vary, &invert, &copy, &paste, &wipe, &target, &wave, &cycle, &depth, &from, &to })
        addAndMakeVisible (x);
}

const Macro* Draw::data() const
{
    const auto* c = lab.current();
    return c && ! automation() ? &c->macros[(size_t) macro()] : nullptr;
}

void Draw::setMove (int i)
{
    if (i == 3 && data() && data()->gesture.empty())
    {
        lab.say (U8 ("Aucun geste enregistré : utilise Rec sur la carte du macro."));
        return;
    }
    lab.setMacro (macro(), "mouvement",
        [i] (Macro& m)
        {
            m.move = (Move) i;
            if (i == 2 && m.drawing.empty())
                m.drawing.fill (m.value);
        });
    st.refresh();
}

void Draw::edit (const std::function<void (Drawing&)>& f)
{
    if (! data())
        return;
    if (work.empty())
        work.fill (data()->value);
    f (work);
    commit ("dessin");
}

void Draw::commit (const char* tag)
{
    lab.setMacro (macro(), stamp (tag).toRawUTF8(),
        [this] (Macro& m)
        {
            m.drawing = work;
            m.move = work.empty() ? Move::Hand : Move::Drawing;
        });
    st.refresh();
}

void Draw::pasteDrawing()
{
    if (copied.empty())
        return;
    work = copied;
    commit ("coller");
}

void Draw::wipeAll()
{
    if (automation())
    {
        lab.remember ("courbe");
        lab.setLane (st.lane, {});
        st.refresh();
        return;
    }
    work.clear();
    commit ("vider");
}

void Draw::formMenu()
{
    juce::PopupMenu m;
    static const int turns[] = { 1, 2, 4, 8 };
    for (int w = 0; w < 6; ++w)
    {
        juce::PopupMenu sub;
        for (int t : turns)
            sub.addItem (100 + w * 10 + t, String (t) + (t > 1 ? " tours" : " tour"));
        m.addSubMenu (calm (lfoWaves()[w]), sub);
    }
    m.addSeparator();
    m.addItem (1, "Tout en bas");
    m.addItem (2, "Tout au milieu");
    m.addItem (3, "Tout en haut");
    m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (forms.getScreenBounds()),
        [this] (int r)
        {
            if (r == 0)
                return;
            if (r < 100)
                edit ([r] (Drawing& d) { d.fill ((float) (r - 1) / 2); });
            else
                edit ([r] (Drawing& d) { d.wave ((r - 100) / 10, (r - 100) % 10); });
        });
}

// Une cible du macro : la choisir, l'ajouter, la detacher
void Draw::targets()
{
    if (automation())
    {
        targetMenu (st, &target, st.lane, false,
            [this] (Target t)
            {
                st.lane = t;
                st.refresh();
            });
        return;
    }
    const auto* m = data();
    if (! m)
        return;
    juce::PopupMenu p;
    for (int i = 0; i < (int) m->targets.size(); ++i)
        p.addItem (10 + i, macroTargetName (st, m->targets[(size_t) i].t), true, i == chosenTarget);
    if (! m->targets.empty())
        p.addSeparator();
    p.addItem (1, U8 ("Ajouter une cible…"));
    p.addItem (2, "Détacher celle-ci", ! m->targets.empty());
    p.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (target.getScreenBounds()),
        [this] (int r)
        {
            if (r >= 10)
            {
                chosenTarget = r - 10;
                rebuild();
            }
            if (r == 1)
                targetMenu (st, &target, {}, false,
                    [this] (Target t)
                    {
                        if (t.block == kMacroBlock)
                            return;
                        lab.assignMacro (macro(), t);
                        chosenTarget = (int) (data() ? data()->targets.size() : 1) - 1;
                        st.refresh();
                    });
            if (r == 2)
            {
                lab.setMacro (macro(), "cible",
                    [k = chosenTarget] (Macro& x)
                    {
                        if (k < (int) x.targets.size())
                            x.targets.erase (x.targets.begin() + k);
                    });
                chosenTarget = 0;
                st.refresh();
            }
        });
}

void Draw::edge (float v, bool low)
{
    const auto n = (low ? from : to).info.toNorm (v);
    lab.setMacro (macro(), "bornes",
        [k = chosenTarget, n, low] (Macro& m)
        {
            if (k < (int) m.targets.size())
                (low ? m.targets[(size_t) k].lo : m.targets[(size_t) k].hi) = n;
        });
}

void Draw::resized()
{
    for (int i = 0; i <= kMacros; ++i)
        tabs[(size_t) i].setBounds (12 + i * 118, 10, 114, 28);
    const int mw[] = { 48, 42, 56, 54 };
    int x = 14;
    for (int i = 0; i < 4; ++i)
    {
        modes[(size_t) i].setBounds (x, kTools, mw[i], 24);
        x += mw[i] + 3;
    }
    x = 250;
    const int sw[] = { 62, 62, 80, 62 };
    for (int i = 0; i < 3; ++i)
    {
        shapes[(size_t) i].setBounds (x, kTools, sw[i], 24);
        x += sw[i] + 3;
    }
    shapes[3].setBounds (250, kTools, 62, 24);
    x = 514;
    for (int i = 0; i < 5; ++i)
        bars[(size_t) i].setBounds (x + i * 29, kTools, 26, 24);
    forms.setBounds (668, kTools, 84, 24);
    smooth.setBounds (756, kTools, 58, 24);
    vary.setBounds (817, kTools, 58, 24);
    invert.setBounds (878, kTools, 66, 24);
    copy.setBounds (950, kTools, 56, 24);
    paste.setBounds (1009, kTools, 57, 24);
    wipe.setBounds (1009, kLine, 57, 24);
    wave.setBounds (250, kTools, 120, 24);
    cycle.setBounds (374, kTools, 120, 24);
    depth.setBounds (560, kTools, 64, 24);
    target.setBounds (62, kLine, 270, 24);
    from.setBounds (362, kLine, 84, 24);
    to.setBounds (470, kLine, 84, 24);
}

void Draw::rebuild()
{
    const auto* c = lab.current();
    for (int i = 0; i <= kMacros; ++i)
    {
        auto& b = tabs[(size_t) i];
        b.setOn (st.drawMacro == i);
        const auto name = c && i < kMacros ? c->macros[(size_t) i].name : String();
        b.setText (i == kAuto ? U8 ("Un réglage…")
                              : String (i + 1) + "  " + (name.isEmpty() ? String ("Macro") : calm (name)));
    }
    const auto* m = data();
    const bool lfo = m && m->move == Move::Lfo, draws = m && ! lfo, autoTab = automation() && c;
    for (int i = 0; i < 4; ++i)
    {
        modes[(size_t) i].setVisible (m != nullptr);
        modes[(size_t) i].setOn (m && (int) m->move == i);
    }
    if (! drawing && m)
        work = m->move == Move::Gesture ? m->gesture : m->drawing;
    for (int i = 0; i < 3; ++i)
    {
        shapes[(size_t) i].setVisible (draws);
        shapes[(size_t) i].setOn (! work.empty() && work.shape == i);
    }
    shapes[3].setVisible (autoTab);
    shapes[3].setOn (pencil);
    for (int i = 0; i < 5; ++i)
    {
        bars[(size_t) i].setVisible (draws);
        bars[(size_t) i].setOn (work.bars == 1 << i);
    }
    for (auto* b : { &forms, &smooth, &vary, &invert, &copy, &paste })
        b->setVisible (draws);
    wipe.setVisible (draws || autoTab);
    for (auto* b : { &wave, &cycle, &depth })
        b->setVisible (lfo);
    target.setVisible (c != nullptr);
    if (lfo)
    {
        wave.update ((float) m->wave);
        cycle.update ((float) m->cycle);
        depth.update (m->depth);
    }
    chosenTarget = juce::jlimit (0, m ? std::max (0, (int) m->targets.size() - 1) : 0, chosenTarget);
    const auto* t = m && ! m->targets.empty() ? &m->targets[(size_t) chosenTarget] : nullptr;
    const auto* info = t ? paramInfo (st.blocks, t->t) : nullptr;
    from.setVisible (info != nullptr);
    to.setVisible (info != nullptr);
    if (info)
    {
        from.set (*info, info->fromNorm (t->lo));
        to.set (*info, info->fromNorm (t->hi));
    }
    if (autoTab)
        loadLane (*c);
    else
        target.setText (t ? macroTargetName (st, t->t)
                                + (m->targets.size() > 1 ? "  (" + String (chosenTarget + 1) + "/"
                                                               + String ((int) m->targets.size()) + ")"
                                                         : String())
                          : U8 ("aucune cible : choisis un réglage"));
    repaint();
}

void Draw::loadLane (const Construction& c)
{
    if (! paramInfo (st.blocks, st.lane))
        st.lane = c.lanes.empty() ? Target() : c.lanes.front().target;
    if (drag == -1)
    {
        points.clear();
        for (auto& l : c.lanes)
            if (l.target == st.lane)
                points = l.points;
    }
    target.setText (st.lane.block < 0 ? U8 ("choisir un réglage") : macroTargetName (st, st.lane));
}

double Draw::span16() const
{
    const auto* c = lab.current();
    if (! c)
        return 64;
    if (automation())
        return c->loopLen16 (lab.variant());
    const auto* m = data();
    return m && m->move == Move::Lfo ? m->period16() * 2 : (work.empty() ? 16 : work.length16());
}

void Draw::tick()
{
    int now = -1;
    const auto* c = lab.current();
    if (c && lab.core.playing)
    {
        const double clip = c->clipLen16 (lab.variant()), pos = lab.core.pos16,
                     in = pos - std::floor (pos / clip) * clip;
        now = (int) (kArea.getX() + std::fmod (in, span16()) / span16() * kArea.getWidth());
    }
    if (now == head)
        return;
    for (int x : { head, now })
        if (x >= 0)
            repaint (x - 2, (int) kArea.getY() - 12, 5, (int) kArea.getHeight() + 14);
    head = now;
}

PartPtr makeDraw (State& s)
{
    return std::make_unique<Draw> (s);
}
} // namespace proteon::ui
