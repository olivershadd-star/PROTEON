// PROTEON - ANKS Labs
// Un module de la chaine, avec ses potards.
#pragma once
#include "Editor.h"

namespace proteon::ui
{
struct BlockBox final : juce::Component
{
    State& st;
    Lab& lab;
    BlockView b;
    bool all;
    std::vector<std::unique_ptr<Knob>> knobs;
    std::vector<int> params;
    Btn power { "", [this] { lab.setOn (b.id, ! b.on); }, "Actif / contourne" },
        more { U8 ("•••"), [this] { menu(); } };
    static constexpr int kW = 56, kH = 66;

    BlockBox (State& s, BlockView v) : st (s), lab (s.lab), b (std::move (v))
    {
        all = st.open.count (b.id) && ! b.isRack;
        if (all)
        {
            for (int i = 0; i < (int) b.params.size(); ++i)
                if (! b.params[(size_t) i].hidden)
                    params.push_back (i);
        }
        else
            params = b.face;
        for (int p : params)
        {
            auto k = std::make_unique<Knob>();
            st.bind (*k, b, p);
            addAndMakeVisible (*k);
            knobs.push_back (std::move (k));
        }
        const bool inst = b.id >= kFirstInst;
        if (inst)
            addAndMakeVisible (power);
        power.on = b.on;
        power.size = 1;
        more.flat = true;
        more.size = 10;
        addAndMakeVisible (more);
    }

    int columns() const
    {
        return all ? std::max (4, ((int) params.size() + 2) / 3)
                   : (params.size() > 4 ? 4 : std::max (3, (int) params.size()));
    }

    int width() const { return columns() * kW + 12; }

    void resized() override
    {
        power.setBounds (8, 8, 13, 13);
        more.setBounds (getWidth() - 32, 4, 28, 20);
        const int rows = all ? 3 : 2, h = std::min (kH + 12, (getHeight() - 32) / rows);
        for (size_t i = 0; i < knobs.size(); ++i)
            knobs[i]->setBounds (6 + (int) i % columns() * kW, 30 + (int) i / columns() * h, kW, h - 6);
    }

    void tick()
    {
        for (size_t i = 0; i < knobs.size(); ++i)
            st.sync (*knobs[i], { b.id, params[i] });
    }

    void menu()
    {
        juce::PopupMenu m;
        const bool inst = b.id >= kFirstInst;
        m.addSectionHeader (b.title + U8 ("  ·  ") + originName (b.origin));
        if (b.isRack)
            m.addItem (1, "Ouvrir le sous-rack", true, st.open.count (b.id) > 0);
        else if ((int) b.params.size() > (int) b.face.size())
            m.addItem (1, U8 ("Tous les réglages"), true, all);
        if (inst)
        {
            m.addItem (2, U8 ("Déplacer à gauche"));
            m.addItem (3, U8 ("Déplacer à droite"));
            m.addItem (4, "Retirer");
        }
        // pose sur l'ecran, pas sur ce module : la chaine peut etre redessinee pendant que le menu est ouvert
        m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (more.getScreenBounds()), choice());
    }

    // Ce que fait le menu. Ne garde rien de ce composant, qui peut avoir disparu entre-temps
    std::function<void (int)> choice() const
    {
        return [&s = st, id = b.id] (int r)
        {
            if (r == 1)
            {
                if (s.open.count (id))
                    s.open.erase (id);
                else
                    s.open.insert (id);
                juce::MessageManager::callAsync ([&s] { s.refresh(); });
            }
            if (r == 2)
                s.lab.moveModule (id, -1);
            if (r == 3)
                s.lab.moveModule (id, 1);
            if (r == 4)
                s.lab.removeModule (id);
        };
    }

    void paint (juce::Graphics& g) override
    {
        frame (g, getLocalBounds().toFloat(), b.parent ? col::raised : col::well,
            b.isRack ? col::amberDim : (b.parent ? col::amberDim : col::lineHi));
        const bool inst = b.id >= kFirstInst;
        if (! inst)
        {
            g.setColour (b.isSource ? col::amber : col::red);
            g.fillRect (10, 11, 8, 8);
        }
        g.setColour (b.on ? col::text : col::faint);
        g.setFont (font (11.5f, true));
        g.drawText (b.title, 26, 4, getWidth() - 60, 21, juce::Justification::centredLeft, true);
        g.setColour (
            b.origin == Origin::Modular ? col::redHi : (b.origin == Origin::RandomizerX ? col::amber : col::dim));
        g.fillRect (8, 25, getWidth() - 16, 2);
    }
};
} // namespace proteon::ui
