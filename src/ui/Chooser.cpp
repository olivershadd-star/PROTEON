// PROTEON - ANKS Labs
// Le menu des modules : 25 de MODULAR, 46 de RANDOMIZER X et 10 sous-racks, classes par famille.
#include "Editor.h"

namespace proteon::ui
{
struct Chooser final : Part
{
    struct Item
    {
        String type, name, help, family, params;
        Origin origin = Origin::Modular;
        int rack = -1; // numero du sous-rack
        juce::Rectangle<float> r {};
        bool seen = false;
    };

    struct Head
    {
        String text;
        juce::Rectangle<float> r;
    };

    std::vector<Item> items;
    std::vector<Head> heads;
    juce::TextEditor search;
    std::array<Btn, 4> filters;
    Btn random { "Au hasard", [this] { pickRandom(); },
        U8 ("Un module au hasard dans la liste, mis en place aussitôt") },
        close { Icon::Close, [this] { leave(); }, U8 ("Fermer (Échap)") },
        hear { U8 ("Écouter en place"), [this] { place (false); },
            U8 ("Le met dans la chaîne sans fermer ce menu : essaie-en plusieurs de suite") },
        put { "Poser", [this] { place (true); } };
    int filter = 0, chosen = -1, over = -1;
    int target = 0; // module deja en place, remplace par l'essai suivant
    bool wasOpen = false;

    explicit Chooser (State& s) : Part (s)
    {
        for (auto& f : moduleFamilies())
            for (auto& m : catalog())
                if (m.insertable && m.family == f)
                    items.push_back ({ m.type, m.title, m.help, m.family, listOf (m), m.origin });
        const auto names = rackNames();
        for (int i = 0; i < names.size(); ++i)
        {
            Project none;
            const auto r = makeNamedRack (none, i);
            juce::StringArray kids;
            for (auto& k : r.kids)
                if (const auto* info = findInfo (k.type))
                    kids.add (info->title);
            items.push_back ({ "rack", names[i], U8 ("Un petit rack tout prêt : ") + kids.joinIntoString (" + "),
                "Sous-racks RX", U8 ("8 commandes, chaque brique reste réglable"), Origin::RandomizerX, i });
        }
        int counts[4] {};
        for (auto& i : items)
        {
            ++counts[0];
            ++counts[i.rack >= 0 ? 3 : (i.origin == Origin::Modular ? 1 : 2)];
        }
        static const char* const labels[] = { "Tout", "MODULAR", "RANDOMIZER X", "Sous-racks" };
        for (int i = 0; i < 4; ++i)
        {
            auto& b = filters[(size_t) i];
            b.text = labels[i] + U8 (" · ") + String (counts[i]);
            b.colour = i == 1 ? col::red : (i == 0 ? col::hot : col::amber);
            b.under = i == 0 ? col::hot : (i == 1 ? col::red : col::amber);
            b.onClick = [this, i]
            {
                filter = i;
                lay();
            };
            addAndMakeVisible (b);
        }
        search.setFont (body (14));
        search.setTextToShowWhenEmpty (U8 ("Chercher un nom ou un effet"), col::dim);
        search.setIndents (8, 5);
        search.onTextChange = [this] { lay(); };
        search.onEscapeKey = [this] { leave(); };
        search.onReturnKey = [this]
        {
            for (int i = 0; chosen < 0 && i < (int) items.size(); ++i)
                if (items[(size_t) i].seen)
                    chosen = i;
            place (true);
        };
        addAndMakeVisible (search);
        put.on = true;
        for (auto* b : { &random, &close, &hear, &put })
            addAndMakeVisible (b);
    }

    static String listOf (const ModuleInfo& m)
    {
        juce::StringArray a;
        for (auto& p : m.params)
            if (! p.hidden && a.size() < 9)
                a.add (p.shown());
        return a.joinIntoString (U8 (" · "));
    }

    void leave()
    {
        st.choosing = false;
        st.later();
    }

    void resized() override
    {
        search.setBounds (226, 9, 220, 28);
        const int w[] = { 76, 104, 138, 112 };
        int x = 458;
        for (int i = 0; i < 4; ++i)
        {
            filters[(size_t) i].setBounds (x, 9, w[i], 28);
            x += w[i] + 5;
        }
        random.setBounds (922, 9, 106, 28);
        close.setBounds (1034, 9, 32, 28);
        hear.setBounds (812, 437, 116, 28);
        put.setBounds (934, 437, 122, 28);
        lay();
    }

    void visibilityChanged() override
    {
        if (! isVisible())
            wasOpen = false;
    }

    void rebuild() override
    {
        if (! wasOpen)
        {
            wasOpen = true;
            target = st.chooseId;
            chosen = -1;
            if (const auto* c = lab.current(); c && target)
                if (const auto* m = c->find (target))
                    for (int i = 0; i < (int) items.size(); ++i)
                        if (items[(size_t) i].rack >= 0 ? m->type == "rack" && m->name == items[(size_t) i].name
                                                        : m->type == items[(size_t) i].type)
                            chosen = i;
            search.setText ({}, false);
            filter = st.chooseFilter;
        }
        lay();
    }

    String slot() const
    {
        const auto* c = lab.current();
        int at = c ? (int) c->chain.size() : 0;
        for (int i = 0; c && i < (int) c->chain.size(); ++i)
            if (c->chain[(size_t) i].id == target)
                at = i;
        return String::charToString ((juce::juce_wchar) ('A' + std::min (9, at)));
    }

    // Range les familles dans les colonnes ; une famille trop longue continue dans la suivante
    void lay()
    {
        const auto words = juce::StringArray::fromTokens (search.getText().toLowerCase(), " ", "");
        for (auto& i : items)
        {
            i.seen = filter == 0
                     || (filter == 3 ? i.rack >= 0 : i.rack < 0 && (i.origin == Origin::Modular) == (filter == 1));
            const auto all = (i.name + " " + i.family + " " + i.help + " " + i.params + " " + i.type).toLowerCase();
            for (auto& w : words)
                i.seen &= all.contains (w);
        }
        heads.clear();
        static const juce::StringArray order { "Filtres", U8 ("Résonance"), "Texture", "Distorsion", "Rythme, niveau",
            "Modulation", "Espace", "Sous-racks RX" };
        constexpr float top = 50, bottom = 424, line = 21.6f, w = 174;
        float x = 13, y = top;
        for (auto& f : order)
        {
            int left = 0;
            for (auto& i : items)
                left += i.seen && i.family == f;
            if (left == 0)
                continue;
            const float need = 20 + (float) std::min (left, 16) * line;
            if (y > top && y + need > bottom)
            {
                x += w + 2;
                y = top;
            }
            heads.push_back ({ f, { x + 3, y, w - 12, 16 } });
            y += 20;
            for (auto& i : items)
            {
                if (! i.seen || i.family != f)
                    continue;
                if (y + line > bottom + 4)
                {
                    x += w + 2;
                    y = top;
                    heads.push_back ({ f + ", suite", { x + 3, y, w - 12, 16 } });
                    y += 20;
                }
                i.r = { x, y, w - 8, 20 };
                y += line;
            }
            y += 9;
        }
        if (chosen >= 0 && ! items[(size_t) chosen].seen)
            chosen = -1;
        for (int i = 0; i < 4; ++i)
            filters[(size_t) i].setOn (i == filter);
        put.setText (target ? "Remplacer en " + slot() : "Poser en " + slot());
        put.setEnabled (chosen >= 0);
        hear.setEnabled (chosen >= 0);
        repaint();
    }

    int itemAt (juce::Point<float> p) const
    {
        for (int i = 0; i < (int) items.size(); ++i)
            if (items[(size_t) i].seen && items[(size_t) i].r.contains (p))
                return i;
        return -1;
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        const int i = itemAt (e.position);
        if (i == over)
            return;
        over = i;
        repaint();
    }

    void mouseExit (const juce::MouseEvent&) override
    {
        over = -1;
        repaint();
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (const int i = itemAt (e.position); i >= 0)
        {
            chosen = i;
            lay();
        }
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        if (itemAt (e.position) >= 0)
            place (true);
    }

    void pickRandom()
    {
        std::vector<int> seen;
        for (int i = 0; i < (int) items.size(); ++i)
            if (items[(size_t) i].seen)
                seen.push_back (i);
        if (seen.empty())
            return;
        chosen = seen[(size_t) juce::Random::getSystemRandom().nextInt ((int) seen.size())];
        place (false);
    }

    void place (bool done)
    {
        auto* c = lab.current();
        if (! c || chosen < 0)
            return;
        const auto& i = items[(size_t) chosen];
        const auto* now = target ? c->find (target) : nullptr;
        const bool same = now && (i.rack >= 0 ? now->type == "rack" && now->name == i.name : now->type == i.type);
        const int next = lab.project.nextId;
        if (now && ! same)
        {
            if (i.rack >= 0)
                lab.swapForRack (target, i.rack);
            else
                lab.swapModule (target, i.type);
        }
        else if (! now)
        {
            if (i.rack >= 0)
                lab.addRack (i.rack, st.chooseAt);
            else
                lab.addModule (i.type, st.chooseAt);
        }
        if (lab.project.nextId != next && lab.current()->find (next))
            target = next; // l'essai suivant prend sa place
        st.chooseId = target;
        // le module pose est a l'ecran quand on ferme
        for (int k = 0; k < (int) c->chain.size(); ++k)
            if (c->chain[(size_t) k].id == target)
                st.firstRow = juce::jlimit (std::max (0, k / 2 - 2), std::max (0, k / 2), st.firstRow);
        if (done)
        {
            st.view = View::Rack;
            leave();
        }
        else
            st.later();
    }

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        frame (g, r, 18, col::panel, col::hot);
        juce::Path tag;
        tag.startNewSubPath (25, 10);
        tag.lineTo (48, 10);
        tag.lineTo (37, 36);
        tag.lineTo (14, 36);
        tag.closeSubPath();
        g.setColour (col::hot);
        g.fillPath (tag);
        g.setColour (juce::Colour (0xff160a08));
        g.setFont (title (16, Weight::Bold));
        g.drawText (slot(), 14, 10, 34, 26, juce::Justification::centred);
        g.setColour (col::text);
        g.setFont (title (16));
        g.drawText ("Choisir un module", 58, 10, 164, 26, juce::Justification::centredLeft);
        g.setFont (title (11.5f, Weight::Bold));
        for (auto& h : heads)
        {
            g.setColour (col::dim);
            g.drawText (upper (h.text), h.r, juce::Justification::centredLeft);
            g.setColour (col::lineHi);
            g.fillRect (h.r.getX() - 3, h.r.getBottom() + 1, h.r.getWidth() + 4, 1.0f);
        }
        g.setFont (body (13));
        for (int i = 0; i < (int) items.size(); ++i)
        {
            const auto& x = items[(size_t) i];
            if (! x.seen)
                continue;
            g.setColour (i == chosen ? juce::Colour (x.origin == Origin::Modular ? 0xff5a1f28 : 0xff5a3c12)
                                     : (i == over ? col::raised : col::well));
            g.fillRect (x.r);
            g.setColour (col::of (x.origin));
            g.fillRect (x.r.withWidth (3));
            g.setColour (i == chosen ? col::hot : col::text);
            g.drawText (x.name, x.r.withTrimmedLeft (11), juce::Justification::centredLeft, true);
        }
        if (heads.empty())
        {
            g.setColour (col::dim);
            g.setFont (body (15));
            g.drawText (U8 ("Aucun module ne correspond."), 0, 180, getWidth(), 30, juce::Justification::centred);
        }
        const juce::Rectangle<float> foot (13, 430, 1054, 42);
        g.setColour (col::glass);
        g.fillRect (foot);
        g.setColour (col::glassLine);
        g.drawRect (foot, 1);
        const int shown = over >= 0 ? over : chosen;
        if (shown < 0)
        {
            g.setColour (col::glassTab);
            g.setFont (body (13.5f));
            g.drawText (U8 ("Rouge : MODULAR. Ambre : RANDOMIZER X. Double-clic pour poser."), 26, 430, 700, 42,
                juce::Justification::centredLeft);
            return;
        }
        const auto& x = items[(size_t) shown];
        g.setColour (col::textOf (x.origin));
        g.setFont (title (15, Weight::Bold));
        g.drawFittedText (x.name, 26, 433, 170, 19, juce::Justification::centredLeft, 1, 0.7f);
        g.setColour (col::glassTab);
        g.setFont (body (11.5f));
        g.drawText ((x.origin == Origin::Modular ? "MODULAR" : "RANDOMIZER X") + U8 (" · ") + x.family, 26, 452, 170,
            16, juce::Justification::centredLeft);
        g.setColour (col::text);
        g.setFont (body (13.5f));
        g.drawFittedText (x.help, 204, 433, 596, 19, juce::Justification::centredLeft, 1, 0.75f);
        g.setColour (col::dim);
        g.setFont (body (12));
        g.drawFittedText (x.params, 204, 452, 596, 16, juce::Justification::centredLeft, 1, 0.75f);
    }
};

PartPtr makeChooser (State& s)
{
    return std::make_unique<Chooser> (s);
}
} // namespace proteon::ui
