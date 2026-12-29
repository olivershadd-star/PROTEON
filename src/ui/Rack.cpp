// PROTEON - ANKS Labs
// Le rack : six modules visibles sur dix, comme dans MODULAR. La lettre se glisse pour changer l'ordre.
#include "Editor.h"

namespace proteon::ui
{
// Ce que fait le menu d'un module. Ne garde aucun composant : l'ecran peut etre refait pendant qu'il est ouvert
std::function<void (int)> moduleMenu (State& st, int id, int place)
{
    return [&s = st, id, place] (int r)
    {
        if (r == 1)
            s.showModule (id);
        if (r == 2)
            s.choose (id, place);
        if (r == 3)
            s.lab.moveModule (id, -1);
        if (r == 4)
            s.lab.moveModule (id, 1);
        if (r == 5)
            s.lab.removeModule (id);
    };
}

struct Rack;

struct Slot final : juce::Component, juce::SettableTooltipClient
{
    State& st;
    Lab& lab;
    Rack& rack;
    int index = 0;       // place dans la chaine
    BlockView b;         // le module ; id 0 : emplacement libre
    BlockView face;      // ce que montrent les potards : lui, ou une brique de son sous-rack
    bool lifted = false; // en train d'etre deplace
    std::array<Knob, 8> knobs;
    Switch power { "ON", [this] { lab.setOn (b.id, ! b.on); }, "Actif / contourne" };
    Btn more { Icon::More, [this] { menu(); }, U8 ("Tous les réglages, remplacer, retirer") };
    std::array<Btn, 4> tabs; // briques d'un sous-rack
    std::array<Btn, 2> picks;
    std::array<Switch, 2> flips;
    std::array<int, 2> pickParam { -1, -1 }, flipParam { -1, -1 };
    Btn addModular { "Module MODULAR", [this] { choose (1); } },
        addRx { "Module RANDOMIZER X", [this] { choose (2); } }, addRack { "Sous-rack RX", [this] { choose (3); } };
    std::vector<float> drawn; // valeurs du dernier dessin

    Slot (State& s, Rack& r) : st (s), lab (s.lab), rack (r)
    {
        for (auto& k : knobs)
            addChildComponent (k);
        for (size_t i = 0; i < 2; ++i)
        {
            picks[i].menu = true;
            picks[i].onClick = [this, i] { pickMenu (i); };
            flips[i].onClick = [this, i] { flip (i); };
            addChildComponent (picks[i]);
            addChildComponent (flips[i]);
        }
        for (int i = 0; i < 4; ++i)
        {
            tabs[(size_t) i].onClick = [this, i]
            {
                st.facet[b.id] = i;
                st.refresh();
            };
            tabs[(size_t) i].colour = col::amber;
            addChildComponent (tabs[(size_t) i]);
        }
        addModular.under = col::red;
        addRx.under = addRack.under = col::amber;
        for (auto* x : std::initializer_list<Btn*> { &power, &more, &addModular, &addRx, &addRack })
            addChildComponent (x);
    }

    void resized() override
    {
        for (int i = 0; i < 8; ++i)
            knobs[(size_t) i].setBounds (12 + (int) ((float) i * 64.5f), 66, 60, 80);
        power.setBounds (430, 10, 56, 20);
        more.setBounds (494, 9, 26, 22);
        addModular.setBounds (54, 78, 130, 28);
        addRx.setBounds (194, 78, 150, 28);
        addRack.setBounds (354, 78, 124, 28);
    }

    bool filled() const { return b.id != 0; }

    // Le meme composant sert a tous les modules : rien n'est detruit sous la souris
    void show (int place, const BlockView* view)
    {
        index = place;
        b = view ? *view : BlockView();
        const bool on = filled();
        power.setVisible (on);
        more.setVisible (on);
        for (auto* x : { &addModular, &addRx, &addRack })
            x->setVisible (! on);
        for (auto& x : tabs)
            x.setVisible (false);
        for (size_t i = 0; i < 2; ++i)
        {
            picks[i].setVisible (false);
            flips[i].setVisible (false);
        }
        face = b;
        if (on)
        {
            power.colour = col::of (b.origin);
            power.setOn (b.on);
            power.setText (b.on ? "ON" : "OFF");
            if (b.isRack)
                showTabs();
            else
                showOptions();
        }
        for (int i = 0; i < 8; ++i)
        {
            auto& k = knobs[(size_t) i];
            const bool has = on && i < (int) face.face.size();
            k.setVisible (has);
            if (! has)
                continue;
            st.bind (k, face, face.face[(size_t) i]);
            k.setAlpha (b.on ? 1.0f : 0.45f);
        }
        repaint();
    }

    void showTabs()
    {
        std::vector<const BlockView*> kids;
        for (auto& x : st.blocks)
            if (x.parent == b.id)
                kids.push_back (&x);
        const int many = std::min (3, (int) kids.size()) + 1;
        auto it = st.facet.find (b.id);
        const int now = it == st.facet.end() || it->second >= many ? 0 : it->second;
        const int w = (300 - (many - 1) * 4) / many;
        for (int i = 0; i < many; ++i)
        {
            auto& t = tabs[(size_t) i];
            t.setText (i == 0 ? String ("Commandes") : String (i) + " " + kids[(size_t) i - 1]->title);
            t.setOn (i == now);
            t.setBounds (14 + i * (w + 4), 37, w, 22);
            t.setVisible (true);
        }
        if (now > 0)
            face = *kids[(size_t) now - 1];
    }

    // Les choix et interrupteurs qui n'ont pas de potard
    void showOptions()
    {
        int x = 14;
        size_t p = 0, f = 0;
        for (int pass = 0; pass < 2; ++pass)
            for (int i = 0; i < (int) b.params.size(); ++i)
            {
                const auto& q = b.params[(size_t) i];
                if (q.hidden || std::find (b.face.begin(), b.face.end(), i) != b.face.end())
                    continue;
                const bool list = q.choices.size() > 2,
                           flag = (q.choices.isEmpty() && q.step == 1 && q.min == 0 && q.max == 1)
                                  || q.choices.size() == 2;
                if (pass == 0 && list && p < 2 && x + 136 <= 314)
                {
                    pickParam[p] = i;
                    picks[p].setBounds (x, 37, 136, 22);
                    picks[p].setVisible (true);
                    ++p;
                    x += 144;
                }
                if (pass == 1 && flag && f < 2)
                {
                    flips[f].text = q.shown();
                    const int w = std::min (110, flips[f].wanted() + 6);
                    if (x + w > 316)
                        continue;
                    flipParam[f] = i;
                    flips[f].colour = col::of (b.origin);
                    flips[f].setBounds (x + 2, 38, w, 20);
                    flips[f].setVisible (true);
                    ++f;
                    x += w + 8;
                }
            }
        options();
    }

    void options()
    {
        for (size_t i = 0; i < 2; ++i)
        {
            if (picks[i].isVisible())
            {
                const auto& q = b.params[(size_t) pickParam[i]];
                picks[i].setText (q.text (lab.get ({ b.id, pickParam[i] })));
                picks[i].setTooltip (q.shown());
            }
            if (flips[i].isVisible())
                flips[i].setOn (lab.get ({ b.id, flipParam[i] }) > 0.5f + b.params[(size_t) flipParam[i]].min);
        }
    }

    void pickMenu (size_t i)
    {
        const int param = pickParam[i];
        const auto info = b.params[(size_t) param];
        const Target t { b.id, param };
        juce::PopupMenu m;
        m.addSectionHeader (info.shown());
        for (int k = 0; k < info.choices.size(); ++k)
            m.addItem (k + 1, info.choices[k], true, k == (int) std::lround (lab.get (t) - info.min));
        m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (picks[i].getScreenBounds()),
            [&s = st, t, info] (int r)
            {
                if (r == 0)
                    return;
                s.start (t);
                s.change (t, info, info.min + (float) (r - 1));
                s.refresh();
            });
    }

    void flip (size_t i)
    {
        const Target t { b.id, flipParam[i] };
        const auto info = b.params[(size_t) flipParam[i]];
        st.start (t);
        st.change (t, info, lab.get (t) > info.min + 0.5f ? info.min : info.max);
        st.refresh();
    }

    void choose (int family);
    void tick();

    void menu()
    {
        juce::PopupMenu m;
        m.addSectionHeader (b.title + U8 ("  ·  ") + (b.origin == Origin::Modular ? "MODULAR" : "RANDOMIZER X"));
        if (const auto* info = findInfo (b.type); info && info->help.isNotEmpty())
            m.addItem (99, info->help, false);
        m.addItem (1, U8 ("Tous les réglages sur les écrans"));
        m.addItem (2, U8 ("Remplacer par un autre module…"));
        m.addSeparator();
        m.addItem (3, "Avancer d'une place", index > 0);
        m.addItem (4, "Reculer d'une place", lab.current() && index + 1 < (int) lab.current()->chain.size());
        m.addSeparator();
        m.addItem (5, "Retirer");
        // pose sur l'ecran : la chaine peut etre redessinee pendant que le menu est ouvert
        m.showMenuAsync (
            juce::PopupMenu::Options().withTargetScreenArea (more.getScreenBounds()), moduleMenu (st, b.id, index));
    }

    juce::Rectangle<float> nameZone() const
    {
        return { 52, 6, std::min (240.0f, widthOf (title (16.5f), b.title) + 30), 28 };
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        const bool grip = filled() && e.y < 34 && ! nameZone().contains (e.position);
        setMouseCursor (grip ? juce::MouseCursor::DraggingHandCursor
                             : (filled() && nameZone().contains (e.position) ? juce::MouseCursor::PointingHandCursor
                                                                             : juce::MouseCursor::NormalCursor));
    }

    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

    float normOf (int param) const { return face.params[(size_t) param].toNorm (lab.get ({ face.id, param })); }

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        const auto slot = String::charToString ((juce::juce_wchar) ('A' + index));
        if (! filled())
        {
            const auto p = cut (r.reduced (0.5f), 18);
            g.setColour (col::well);
            g.fillPath (p);
            juce::Path d;
            const float dash[] = { 5, 4 };
            juce::PathStrokeType (1).createDashedStroke (d, p, dash, 2);
            g.setColour (juce::Colour (0xff5a5058));
            g.fillPath (d);
            g.setColour (col::faint);
            g.setFont (title (15, Weight::Bold));
            g.drawText (slot, 20, 10, 20, 20, juce::Justification::centredLeft);
            g.setColour (col::text);
            g.setFont (title (15));
            g.drawText ("Emplacement libre", 0, 38, getWidth(), 24, juce::Justification::centred);
            return;
        }
        const auto c = col::of (b.origin);
        frame (g, r, 18, col::panel, col::edge);
        accents (g, r, 18, b.on ? c : col::faint, 60);
        juce::Path tag;
        tag.startNewSubPath (23, 8);
        tag.lineTo (46, 8);
        tag.lineTo (35, 32);
        tag.lineTo (12, 32);
        tag.closeSubPath();
        g.setColour (b.on ? c : col::faint);
        g.fillPath (tag);
        g.setColour (juce::Colour (0xff160a08));
        g.setFont (title (16, Weight::Bold));
        g.drawText (slot, 12, 8, 34, 24, juce::Justification::centred);
        const auto z = nameZone();
        g.setColour (b.on ? col::text : col::faint);
        g.setFont (title (16.5f));
        g.drawFittedText (b.title, z.withTrimmedRight (20).toNearestInt(), juce::Justification::centredLeft, 1, 0.75f);
        icon (g, Icon::Caret, { z.getRight() - 18, 14, 13, 13 }, col::textOf (b.origin));
        g.setColour (col::textOf (b.origin));
        g.setFont (title (11));
        g.drawText (b.origin == Origin::Modular ? "MODULAR" : "RANDOMIZER X", 300, 10, 118, 20,
            juce::Justification::centredRight);
        paintArt (g, { 326, 37, 194, 24 }, face, [this] (int p) { return normOf (p); });
        if (lifted)
        {
            g.setColour (col::back.withAlpha (0.6f));
            g.fillPath (cut (r.reduced (1), 18));
        }
    }
};

struct Rack final : Part
{
    std::array<std::unique_ptr<Slot>, 6> slots;
    int from = -1, to = -1; // module deplace, place visee

    struct Wires final : juce::Component // le fil du signal, par-dessus
    {
        explicit Wires (Rack& r) : rack (r) { setInterceptsMouseClicks (false, false); }

        Rack& rack;
        void paint (juce::Graphics&) override;
    } wires { *this };

    explicit Rack (State& s) : Part (s)
    {
        for (auto& x : slots)
        {
            x = std::make_unique<Slot> (s, *this);
            addAndMakeVisible (*x);
        }
        addAndMakeVisible (wires);
    }

    void resized() override
    {
        for (int i = 0; i < 6; ++i)
            slots[(size_t) i]->setBounds ((i % 2) * 548, (i / 2) * 164, 532, 156);
        wires.setBounds (getLocalBounds());
    }

    void rebuild() override
    {
        const auto* c = lab.current();
        st.firstRow = juce::jlimit (0, st.lastRow(), st.firstRow);
        for (int i = 0; i < 6; ++i)
        {
            const int place = st.firstRow * 2 + i;
            const bool in = c && place < (int) c->chain.size();
            slots[(size_t) i]->show (place, in ? st.block (c->chain[(size_t) place].id) : nullptr);
            slots[(size_t) i]->setVisible (c != nullptr && place < 10);
        }
        repaint();
    }

    void tick() override
    {
        for (auto& x : slots)
            if (x->isVisible())
                x->tick();
    }

    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override
    {
        if (std::abs (w.deltaY) > 0.01f)
            st.rollRack (w.deltaY > 0 ? -1 : 1);
    }

    void lift (int place, juce::Point<int> at)
    {
        from = place;
        to = -1;
        for (auto& x : slots)
        {
            x->lifted = x->index == from;
            if (x->isVisible() && x->getBounds().contains (at))
                to = std::min (x->index, (int) lab.current()->chain.size() - 1);
            x->repaint();
        }
        wires.repaint();
    }

    void drop()
    {
        const auto* c = lab.current();
        const int a = from, z = to;
        from = to = -1;
        for (auto& x : slots)
            x->lifted = false;
        repaint();
        if (c && a >= 0 && z >= 0 && a != z && a < (int) c->chain.size())
            lab.placeModule (c->chain[(size_t) a].id, z);
        st.refresh();
    }

    void paint (juce::Graphics& g) override
    {
        if (lab.current())
            return;
        const auto r = getLocalBounds().toFloat();
        frame (g, r, 18, col::panel, col::edge);
        accents (g, r, 18, col::red, 60);
        g.setColour (col::text);
        g.setFont (title (20));
        g.drawText (U8 ("Aucun son sur cette piste"), 0, 190, getWidth(), 30, juce::Justification::centred);
        g.setColour (col::dim);
        g.setFont (body (15));
        g.drawText (
            U8 ("Choisis un style dans le bouton rouge et clique TIRER, ou « + Piste » à gauche pour un seul son."), 0,
            224, getWidth(), 24, juce::Justification::centred);
    }
};

void Rack::Wires::paint (juce::Graphics& g)
{
    const auto* c = rack.lab.current();
    if (! c)
        return;
    const int first = rack.st.firstRow * 2, last = (int) c->chain.size() - 1;
    auto arrow = [&] (float x, float y)
    {
        juce::Path p;
        p.startNewSubPath (x + 1, y);
        p.lineTo (x + 14, y);
        p.startNewSubPath (x + 5, y - 4.5f);
        p.lineTo (x + 11, y);
        p.lineTo (x + 5, y + 4.5f);
        g.strokePath (p, juce::PathStrokeType (2));
    };
    for (int row = 0; row < 3; ++row)
    {
        const int left = first + row * 2;
        const float y = 78 + (float) row * 164;
        if (left >= 10)
            continue;
        g.setColour (col::hot.withAlpha (left + 1 <= last ? 1.0f : 0.22f));
        arrow (532, y);
        if (row == 2 || left + 2 > last)
            continue;
        juce::Path p;
        const float b = 156 + (float) row * 164;
        p.startNewSubPath (814, b);
        p.lineTo (814, b + 4);
        p.lineTo (266, b + 4);
        p.lineTo (266, b + 8);
        g.strokePath (p, juce::PathStrokeType (1.6f));
    }
    if (rack.from < 0 || rack.to < 0)
        return;
    for (auto& s : rack.slots)
        if (s->isVisible() && s->index == rack.to)
        {
            g.setColour (col::hot);
            g.strokePath (cut (s->getBounds().toFloat().reduced (1.5f), 18), juce::PathStrokeType (3));
        }
}

void Slot::choose (int family)
{
    st.choose (0, -1, family);
}

void Slot::tick()
{
    if (! filled())
        return;
    for (size_t i = 0; i < 8 && i < face.face.size(); ++i)
        st.sync (knobs[i], { face.id, face.face[i] });
    options();
    std::vector<float> now;
    for (int p : face.face)
        now.push_back (normOf (p));
    if (now != drawn)
    {
        drawn = std::move (now);
        repaint (326, 36, 196, 26);
    }
}

void Slot::mouseDrag (const juce::MouseEvent& e)
{
    const bool grip = e.getMouseDownY() < 34;
    if (! filled() || ! grip || e.mods.isPopupMenu() || (rack.from < 0 && e.getDistanceFromDragStart() < 8))
        return;
    rack.lift (index, rack.getLocalPoint (this, e.getPosition()));
}

void Slot::mouseUp (const juce::MouseEvent& e)
{
    if (rack.from >= 0)
    {
        rack.drop();
        return;
    }
    if (! filled())
        return;
    if (e.mods.isPopupMenu())
        menu();
    else if (nameZone().contains (e.position) && e.getDistanceFromDragStart() < 8)
        st.choose (b.id, index);
}

PartPtr makeRack (State& s)
{
    return std::make_unique<Rack> (s);
}
} // namespace proteon::ui
