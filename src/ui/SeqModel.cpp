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
    for (auto& n : c)
        n = n.length() > 4 ? calm (n) : n; // ALLER-RETOUR, SINUS... mais pas FILL
    p.choices = std::move (c);
    p.unit = u;
    return p;
}

String tagOf (const Step& s)
{
    if (s.cond)
        return conditionNames()[s.cond];
    if (s.retrig > 1)
        return U8 ("×") + String (s.retrig);
    if (s.prob < 100)
        return String (s.prob) + " %";
    return "v" + String (s.vel);
}

// ====================================================================== les huit reglages d'un pas
std::array<ParamInfo, 8> trigInfos()
{
    juce::StringArray notes;
    for (int i = 0; i < 128; ++i)
        notes.add (noteName (i));
    auto duration = makeInfo ("Durée", 0.05f, 64, 1, {}, "pas", 0);
    duration.skew = 0.35f;
    const auto conditions = conditionNames();
    return { makeInfo ("Note", 0, 127, 48, notes), makeInfo ("Vélocité", 1, 127, 100), duration,
        makeInfo ("Chance", 0, 100, 100, {}, "%"),
        makeInfo ("Condition", 0, (float) conditions.size() - 1, 0, conditions), makeInfo ("Décalage", -23, 23, 0),
        makeInfo ("Répéter", 1, 8, 1), makeInfo ("Glisser", 0, 1, 0, { "non", "oui" }) };
}

void setTrig (Step& s, int knob, float v)
{
    switch (knob)
    {
        case trNote: s.note = (int) v; break;
        case trVelocity: s.vel = (int) v; break;
        case trLength:
            s.len = juce::jlimit (1, 64, (int) std::ceil (v - 1e-4f));
            s.gate = juce::jlimit (5, 100, juce::roundToInt (v / (float) s.len * 100));
            break;
        case trChance: s.prob = (int) v; break;
        case trCondition: s.cond = (int) v; break;
        case trMicro: s.micro = (int) v; break;
        case trRepeat: s.retrig = (int) v; break;
        default: s.slide = v > 0.5f;
    }
}

float getTrig (const Step& s, int knob)
{
    const float v[] = { (float) s.note, (float) s.vel, (float) s.len * (float) s.gate / 100, (float) s.prob,
        (float) s.cond, (float) s.micro, (float) s.retrig, s.slide ? 1.0f : 0.0f };
    return v[knob];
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
    return t.block < 0 ? nullptr : paramInfo (st.blocks, t);
}

String SeqModel::nameOf (Target t, const String& none) const
{
    const auto* i = paramOf (t);
    if (! i)
        return none;
    if (t.block == kMacroBlock)
        return "Macro " + String (t.param + 1);
    const auto* b = st.block (t.block);
    return b ? b->title + " : " + i->shown() : i->shown();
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
