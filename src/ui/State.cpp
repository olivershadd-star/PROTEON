// PROTEON - ANKS Labs
// Ce que l'ecran retient : liaison des potards, pas tenus, menu des reglages.
#include "Editor.h"

namespace proteon::ui
{
void State::bind (Knob& k, const BlockView& b, int param)
{
    const Target t { b.id, param };
    const auto info = b.params[(size_t) param];
    k.set (info, lab.get (t));
    k.automated = false;
    if (auto* c = lab.current())
        for (auto& l : c->lanes)
            k.automated |= l.target == t;
    sync (k, t);
    k.onStart = [this, t]
    {
        touched = t;
        lab.remember ((held.empty() ? "reglage" : "lock") + String (t.block) + ":" + String (t.param));
    };
    k.onChange = [this, t, rebuild = info.rebuild, can = lockable (info, t)] (float v)
    {
        touched = t;
        if (held.empty())
        {
            lab.set (t, v, rebuild);
            return;
        }
        if (! can)
        {
            lab.say (U8 ("Ce réglage ne peut pas changer pas par pas."));
            return;
        }
        lockParam = t;
        side = 1;
        lab.lockSteps (held, t, v);
    };
    if (t.block == kOutBlock)
    {
        k.extendMenu = nullptr;
        return;
    }
    k.extendMenu = [this] (juce::PopupMenu& m)
    {
        m.addSeparator();
        if (auto* c = lab.current())
            for (int i = 0; i < 4; ++i)
                m.addItem (101 + i, "Relier au macro " + String (i + 1) + "  (" + c->macros[(size_t) i].name + ")");
        m.addSeparator();
        m.addItem (110, "Dessiner son automation");
        m.addItem (111, "Effacer son automation");
        m.addSeparator();
        m.addItem (112, U8 ("Montrer dans la ligne LOCK"));
        m.addItem (113, "Le LFO de piste bouge ce potard");
    };
    k.onMenu = [this, t] (int r)
    {
        if (r >= 101 && r <= 104)
            lab.assignMacro (r - 101, t);
        if (r == 110)
        {
            lane = t;
            tab = 1;
            juce::MessageManager::callAsync ([this] { refresh(); });
        }
        if (r == 111)
        {
            lab.remember ("courbe");
            lab.setLane (t, {});
        }
        if (r == 112)
        {
            lockParam = t;
            tab = 2;
            juce::MessageManager::callAsync ([this] { refresh(); });
        }
        if (r == 113 && lab.current())
        {
            lab.remember ("lfo");
            auto p = lab.current()->patterns[(size_t) lab.variant()];
            p.lfo.dest = t;
            if (p.lfo.depth == 0)
                p.lfo.depth = 30;
            lab.setPattern (p);
            tab = 2;
            side = 2;
            juce::MessageManager::callAsync ([this] { refresh(); });
        }
    };
}

void State::sync (Knob& k, Target t)
{
    float v = lab.get (t);
    bool locked = false;
    if (! held.empty() && lab.current())
    {
        const auto& s = lab.current()->patterns[(size_t) lab.variant()].steps[(size_t) *held.begin()];
        if (const int i = s.findLock (t); i >= 0)
        {
            v = k.info.fromNorm (s.lock[(size_t) i].v);
            locked = true;
        }
    }
    if (locked != k.locked)
    {
        k.locked = locked;
        k.repaint();
    }
    k.update (v);
}

void State::showMixer (bool on)
{
    mixing = on;
    refresh();
}

void State::hold (int step)
{
    if (held.count (step))
        held.erase (step);
    else
        held.insert (step);
    heldFor = { lab.selected, lab.variant() };
    if (! held.empty())
    {
        this->step = step;
        lab.say (U8 ("Pas tenu : tourne n'importe quel potard, il ne changera que sur ce pas. Échap pour relâcher."));
    }
}

void targetMenu (State& st, juce::Component* at, Target now, bool none, std::function<void (Target)> done)
{
    auto* c = st.lab.current();
    if (! c)
        return;
    std::vector<Target> all;
    juce::PopupMenu m;
    if (none)
        m.addItem (1, "Aucun", true, now.block < 0);
    // d'abord ce qui est deja verrouille dans ce motif
    const auto blocks = blocksOf (*c);
    const auto& p = c->patterns[(size_t) st.lab.variant()];
    std::vector<Target> used;
    for (auto& s : p.steps)
        for (int k = 0; k < s.locks; ++k)
            if (std::find (used.begin(), used.end(), s.lock[(size_t) k].t) == used.end())
                used.push_back (s.lock[(size_t) k].t);
    auto item = [&] (juce::PopupMenu& to, Target t, const String& name)
    {
        all.push_back (t);
        to.addItem (99 + (int) all.size(), name, true, t == now);
    };
    for (auto t : used)
        if (const auto* i = paramInfo (blocks, t))
        {
            String title = t.block == kMacroBlock ? String ("Macro ") + String (t.param + 1) : String();
            for (auto& b : blocks)
                if (b.id == t.block)
                    title = b.title + " : " + i->name;
            item (m, t, title);
        }
    if (! used.empty())
        m.addSeparator();
    for (auto& b : blocks)
    {
        juce::PopupMenu sub;
        int n = 0;
        for (int i = 0; i < (int) b.params.size(); ++i)
            if (! b.params[(size_t) i].hidden && lockable (b.params[(size_t) i], { b.id, i }))
            {
                item (sub, { b.id, i }, b.params[(size_t) i].name);
                if (++n % 30 == 0)
                    sub.addColumnBreak();
            }
        if (n)
            m.addSubMenu ((b.parent ? U8 ("   ") : String()) + b.title, sub);
    }
    juce::PopupMenu macros;
    for (int i = 0; i < 4; ++i)
        item (macros, { kMacroBlock, i }, String (i + 1) + "  " + c->macros[(size_t) i].name);
    m.addSubMenu ("MACROS", macros);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (at),
        [all, done] (int r)
        {
            if (r == 1)
                done ({});
            else if (r >= 100)
                done (all[(size_t) r - 100]);
        });
}
} // namespace proteon::ui
