// PROTEON - ANKS Labs
// Ce que l'ecran retient : ou l'on est, liaison des potards, pas tenus.
#include "Editor.h"

namespace proteon::ui
{
// ====================================================================== ou aller
void State::later() const
{
    juce::MessageManager::callAsync ([f = refresh] { f(); });
}

void State::show (View v)
{
    view = v;
    mixing = choosing = false;
    refresh();
}

void State::showMixer (bool on)
{
    mixing = on;
    choosing = false;
    refresh();
}

void State::showA (int page)
{
    pageA = page;
    const bool two = page != paDraw;
    if (two)
        pageB = pbMore;
    else if (pageB == pbMore)
        pageB = pbSheet;
    refresh();
}

void State::showB (int page)
{
    pageB = page;
    refresh();
}

void State::showSource()
{
    const auto* c = lab.current();
    if (! c)
        return;
    static const int pages[] = { paVoice, paOsc, paZcr, paWave };
    mixing = false;
    showA (pages[(int) c->source]);
}

void State::showModule (int id)
{
    detail = id;
    showA (paModule);
}

void State::choose (int id, int at, int filter)
{
    if (! lab.current())
    {
        lab.say (U8 ("Cette piste est vide : tire un morceau, ou ajoute une piste."));
        return;
    }
    chooseId = id;
    chooseAt = at;
    chooseFilter = filter;
    choosing = true;
    mixing = false;
    refresh();
}

void State::showStep (int s)
{
    step = s;
    stepPage = s / 16;
    refresh();
}

int State::lastRow() const
{
    const auto* c = lab.current();
    return c ? std::max (0, (std::min (10, (int) c->chain.size() + 1) + 1) / 2 - 3) : 0;
}

void State::rollRack (int d)
{
    firstRow = juce::jlimit (0, lastRow(), firstRow + d);
    show (View::Rack);
}

// ====================================================================== un reglage
const BlockView* State::block (int id) const
{
    for (auto& b : blocks)
        if (b.id == id)
            return &b;
    return nullptr;
}

void State::start (Target t)
{
    touched = t;
    lab.remember ((held.empty() ? "reglage" : "lock") + String (t.block) + ":" + String (t.param));
}

void State::change (Target t, const ParamInfo& info, float v)
{
    touched = t;
    if (held.empty())
    {
        lab.set (t, v, info.rebuild);
        return;
    }
    if (! lockable (info, t))
    {
        lab.say (U8 ("Ce réglage ne peut pas changer pas par pas."));
        return;
    }
    lockParam = t;
    lab.lockSteps (held, t, v);
}

void State::extend (juce::PopupMenu& m, Target t) const
{
    const auto* c = lab.current();
    if (! c || t.block == kOutBlock)
        return;
    juce::PopupMenu macros;
    for (int i = 0; i < kMacros; ++i)
    {
        const auto& x = c->macros[(size_t) i];
        const bool tied = std::any_of (x.targets.begin(), x.targets.end(), [t] (auto& y) { return y.t == t; });
        macros.addItem (101 + i, String (i + 1) + "  " + x.name, true, tied);
    }
    m.addSeparator();
    if (t.block != kMacroBlock)
        m.addSubMenu ("Relier au macro", macros);
    m.addItem (110, "Dessiner son automation");
    m.addItem (111, "Effacer son automation",
        std::any_of (c->lanes.begin(), c->lanes.end(), [t] (auto& l) { return l.target == t; }));
    m.addSeparator();
    m.addItem (112, U8 ("Montrer dans la ligne LOCK"));
    m.addItem (113, "Le LFO de piste bouge ce potard");
}

void State::chosen (Target t, int r)
{
    if (r >= 101 && r < 101 + kMacros)
        lab.assignMacro (r - 101, t);
    if (r == 110)
    {
        lane = t;
        drawMacro = kMacros;
        view = View::Draw;
        mixing = choosing = false;
        later();
    }
    if (r == 111)
    {
        lab.remember ("courbe");
        lab.setLane (t, {});
    }
    if (r == 112)
    {
        lockParam = t;
        view = View::Kinetakt;
        mixing = choosing = false;
        later();
    }
    if (r == 113 && lab.current())
    {
        lab.remember ("lfo");
        auto p = lab.current()->patterns[(size_t) lab.variant()];
        p.lfo.dest = t;
        if (p.lfo.depth == 0)
            p.lfo.depth = 30;
        lab.setPattern (p);
        view = View::Kinetakt;
        mixing = choosing = false;
        side = 0;
        later();
    }
}

void State::bind (Knob& k, const BlockView& b, int param)
{
    const Target t { b.id, param };
    const auto info = b.params[(size_t) param];
    k.set (info, lab.get (t));
    k.accent = col::of (b.origin);
    k.automated = false;
    if (auto* c = lab.current())
        for (auto& l : c->lanes)
            k.automated |= l.target == t;
    sync (k, t);
    k.onStart = [this, t] { start (t); };
    k.onChange = [this, t, info] (float v) { change (t, info, v); };
    k.extendMenu = [this, t] (juce::PopupMenu& m) { extend (m, t); };
    k.onMenu = [this, t] (int r) { chosen (t, r); };
}

float State::seen (Target t, const ParamInfo& info, bool& locked) const
{
    locked = false;
    if (! held.empty() && lab.current())
    {
        const auto& s = lab.current()->patterns[(size_t) lab.variant()].steps[(size_t) *held.begin()];
        if (const int i = s.findLock (t); i >= 0)
        {
            locked = true;
            return info.fromNorm (s.lock[(size_t) i].v);
        }
    }
    return lab.get (t);
}

void State::sync (Knob& k, Target t)
{
    bool locked = false;
    const float v = seen (t, k.info, locked);
    if (locked != k.locked)
    {
        k.locked = locked;
        k.repaint();
    }
    k.update (v);
    // un reglage tenu par un macro qui bouge montre ou il en est
    float ghost = -1;
    if (const auto* c = lab.current(); c && lab.core.playing)
        for (auto& m : c->macros)
            if (m.moves())
                for (auto& x : m.targets)
                    if (x.t == t)
                    {
                        const double clip = c->clipLen16 (lab.variant()), p = lab.core.pos16;
                        ghost = x.lo + (x.hi - x.lo) * m.at (p - std::floor (p / clip) * clip);
                    }
    k.setGhost (ghost);
}

void State::hold (int s)
{
    if (held.count (s))
        held.erase (s);
    else
        held.insert (s);
    heldFor = { lab.selected, lab.variant() };
    if (! held.empty())
    {
        step = s;
        lab.say (U8 ("Pas tenu : tourne n'importe quel potard, il ne changera que sur ce pas. Échap pour relâcher."));
    }
}
} // namespace proteon::ui
