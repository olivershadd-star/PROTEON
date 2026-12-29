// PROTEON - ANKS Labs
// Les lignes d'un ecran ambre : texte, titre, action, reglage.
#include "Screen.h"

namespace proteon::ui
{
Row textRow (const String& n, const String& v, juce::Colour c)
{
    Row r;
    r.name = n;
    r.value = v;
    r.colour = c;
    return r;
}

void addNote (Rows& rows, const String& phrase)
{
    constexpr int kWidest = 49; // caracteres par ligne
    String line;
    for (auto& w : juce::StringArray::fromTokens (phrase, " ", ""))
    {
        if (line.isNotEmpty() && line.length() + 1 + w.length() > kWidest)
        {
            rows.push_back (textRow (line, {}, col::glassTab));
            line.clear();
        }
        line += (line.isEmpty() ? "" : " ") + w;
    }
    rows.push_back (textRow (line, {}, col::glassTab));
}

Row headRow (const String& n)
{
    Row r;
    r.kind = Row::Head;
    r.name = n;
    return r;
}

Row gapRow()
{
    Row r;
    r.kind = Row::Gap;
    return r;
}

Row actionRow (const String& n, const String& v, std::function<void()> f)
{
    Row r;
    r.kind = Row::Action;
    r.name = n;
    r.value = v;
    r.act = std::move (f);
    return r;
}

Row paramRow (const ParamInfo& i, float v, std::function<void()> start, std::function<void (float)> change)
{
    Row r;
    r.kind = Row::Param;
    r.name = i.shown();
    r.info = i;
    r.v = v;
    r.value = i.text (v);
    r.start = std::move (start);
    r.change = std::move (change);
    return r;
}

Row soundRow (State& st, const BlockView& b, int param, const String& name)
{
    const Target t { b.id, param };
    const auto info = b.params[(size_t) param];
    bool locked = false;
    const float v = st.seen (t, info, locked);
    auto r = paramRow (info, v, [&st, t] { st.start (t); }, [&st, t, info] (float x) { st.change (t, info, x); });
    r.target = t;
    if (name.isNotEmpty())
        r.name = name;
    if (locked)
        r.colour = col::hot;
    return r;
}

ParamInfo range (const char* name, float lo, float hi, float def, const char* unit, float skew, float step)
{
    ParamInfo p;
    p.name = U8 (name);
    p.min = lo;
    p.max = hi;
    p.def = def;
    p.unit = unit;
    p.skew = skew;
    p.step = step;
    if (p.unit == "Hz")
        p.rest = "non"; // un coupe-bas ou un coupe-haut grand ouvert
    return p;
}

ParamInfo choice (const char* name, juce::StringArray c)
{
    ParamInfo p;
    p.name = U8 (name);
    p.max = (float) c.size() - 1;
    p.step = 1;
    p.choices = std::move (c);
    return p;
}

ParamInfo yesNo (const char* name)
{
    ParamInfo p;
    p.name = U8 (name);
    p.step = 1;
    return p;
}
} // namespace proteon::ui
