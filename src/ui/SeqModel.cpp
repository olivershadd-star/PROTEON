#include "SeqModel.h"

namespace proteon::ui
{
String noteName (int n)
{
    static const char* names[] = { "Do", "Do#", "Ré", "Ré#", "Mi", "Fa", "Fa#", "Sol", "Sol#", "La", "La#", "Si" };
    return U8 (names[n % 12]) + " " + String (n / 12 - 2);
}

ParamInfo makeInfo (const char* n, float lo, float hi, float d, juce::StringArray c, const char* u, float step)
{
    ParamInfo p;
    p.name = U8 (n);
    p.min = lo;
    p.max = hi;
    p.def = d;
    p.step = step;
    p.choices = std::move (c);
    p.unit = u;
    return p;
}

Pattern* SeqModel::pat() const
{
    auto* c = lab.current();
    return c ? &c->patterns[(size_t) lab.variant()] : nullptr;
}

bool SeqModel::driven() const
{
    const auto* c = lab.current();
    return c && c->driven;
}

int SeqModel::shownStep() const
{
    return st.held.empty() ? st.step : *st.held.begin();
}

std::set<int> SeqModel::steps() const
{
    return st.held.empty() ? std::set<int> { st.step } : st.held;
}

int SeqModel::noteFor (const Pattern& p, int i)
{
    for (int b = 1; b <= p.length; ++b)
        if (const auto& o = p.steps[(size_t) ((i - b + p.length) % p.length)]; o.on)
            return o.note;
    return 48;
}

void SeqModel::change (const char* tag, const std::function<void (Pattern&)>& f)
{
    const auto* p = pat();
    if (! p)
        return;
    lab.remember (tag);
    auto q = *p;
    f (q);
    lab.setPattern (q);
    st.refresh();
}

void SeqModel::edit (const std::function<void (Step&)>& f, bool wake)
{
    change ("motif",
        [&] (Pattern& p)
        {
            for (int i : steps())
            {
                if (i >= p.length)
                    continue;
                auto& s = p.steps[(size_t) i];
                if (wake && ! s.on && driven())
                {
                    s.note = noteFor (p, i);
                    s.on = true;
                }
                f (s);
            }
        });
}

const ParamInfo* SeqModel::paramOf (Target t) const
{
    static const ParamInfo macro = []
    {
        ParamInfo p;
        p.name = "Macro";
        return p;
    }();
    if (t.block < 0)
        return nullptr;
    for (auto& b : st.blocks)
        if (b.id == t.block && t.param >= 0 && t.param < (int) b.params.size())
            return &b.params[(size_t) t.param];
    if (t.block == kMacroBlock)
        return &macro;
    // une brique d'un sous-rack ferme
    const auto* c = lab.current();
    const auto* m = c ? c->find (t.block) : nullptr;
    const auto* i = m ? findInfo (m->type) : nullptr;
    return i && t.param >= 0 && t.param < (int) i->params.size() ? &i->params[(size_t) t.param] : nullptr;
}

String SeqModel::nameOf (Target t, const String& none) const
{
    const auto* i = paramOf (t);
    if (! i)
        return none;
    if (t.block == kMacroBlock)
        return "MACRO " + String (t.param + 1);
    for (auto& b : st.blocks)
        if (b.id == t.block)
            return b.title + " : " + i->name;
    return i->name;
}

void SeqModel::chooseLock (juce::Component* at)
{
    targetMenu (st, at, st.lockParam, false,
        [this] (Target t)
        {
            st.lockParam = t;
            st.refresh();
        });
}

void SeqModel::tidy (Pattern& p)
{
    st.step = juce::jlimit (0, p.length - 1, st.step);
    st.stepPage = juce::jlimit (0, (p.length - 1) / 16, st.stepPage);
    st.held.erase (st.held.lower_bound (p.length), st.held.end());
    if (paramOf (st.lockParam))
        return;
    // le reglage montre a disparu : on prend le premier qui est verrouille dans ce motif
    st.lockParam = {};
    for (const auto& s : p.steps)
        for (int k = 0; k < s.locks; ++k)
            if (paramOf (s.lock[(size_t) k].t))
            {
                st.lockParam = s.lock[(size_t) k].t;
                return;
            }
}
} // namespace proteon::ui
