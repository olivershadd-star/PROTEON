#include "Catalog.h"
#include <map>

namespace proteon
{
namespace
{
String swapAccents (String s, const String& from, const String& to)
{
    for (int i = 0; i < from.length(); ++i)
        s = s.replaceCharacter (from[i], to[i]);
    return s;
}

const String& small()
{
    static const String s = U8 ("éèêëàâçùûôîï");
    return s;
}

const String& capital()
{
    static const String s = U8 ("ÉÈÊËÀÂÇÙÛÔÎÏ");
    return s;
}

// Les unites des moteurs, ecrites partout pareil
String unitName (const String& u)
{
    static const std::map<String, String> names { { "db", "dB" }, { "hz", "Hz" }, { "semitones", "dt" },
        { "demi-t.", "dt" }, { "cents", "ct" }, { "octaves", "oct" }, { "repeats", "fois" }, { "keys", "dt" },
        { "1", "" } };
    const auto it = names.find (u);
    return it == names.end() ? u : it->second;
}
} // namespace

String upper (String s)
{
    return swapAccents (s.toUpperCase(), small(), capital());
}

String calm (String s)
{
    if (s.length() < 3 || s != upper (s))
        return s;
    return s.substring (0, 1) + swapAccents (s.substring (1).toLowerCase(), capital(), small());
}

float ParamInfo::real (float v) const
{
    if (scale == Scale::Doubling)
        return std::pow (2.0f, v);
    return scale == Scale::Semitones ? 440 * std::pow (2.0f, v / 12) : v;
}

String ParamInfo::text (float v) const
{
    if (rest.isNotEmpty() && v == def)
        return rest;
    if (! choices.isEmpty())
    {
        const int i = juce::jlimit (0, choices.size() - 1, (int) std::lround (v - min));
        return choices[i];
    }
    if (step == 1.0f && min == 0.0f && max == 1.0f && unit.isEmpty())
        return v > 0.5f ? "Oui" : "Non";
    if (asPercent() || (unit == "%" && max <= 1 && min >= -1))
        return String ((int) std::lround (v * 100)) + " %";
    const auto own = unitName (unit);
    float x = real (v);
    String u = own;
    if (u == "Hz" && std::abs (x) >= 1000)
    {
        x /= 1000;
        u = "kHz";
    }
    if (u == "ms" && std::abs (x) >= 1000)
    {
        x /= 1000;
        u = "s";
    }
    if (u == "s" && scale != Scale::Plain && x < 0.1f)
    {
        x *= 1000;
        u = "ms";
    }
    const float a = std::abs (x);
    const int digits = a >= 100 ? 0 : (a >= 10 || u == "dB" ? 1 : 2);
    String s = step >= 1.0f && u == own ? String ((int) std::lround (x))
                                        : (digits == 0 ? String ((int) std::lround (x)) : String (x, digits));
    if (s.containsChar ('.') && a < (u == "dB" ? 0.05f : 0.005f))
        s = "0";
    s = s.replaceCharacter ('.', ',');
    return u.isEmpty() ? s : s + " " + u;
}

float ParamInfo::parse (const String& typed) const
{
    const auto t = typed.replaceCharacter (',', '.').toLowerCase();
    float x = t.retainCharacters ("0123456789.-").getFloatValue();
    if (asPercent() || (unit == "%" && max <= 1 && min >= -1))
        x /= 100;
    if (unit == "Hz" && t.containsChar ('k'))
        x *= 1000;
    if (unit == "s" && t.contains ("ms"))
        x /= 1000;
    if (scale == Scale::Doubling)
        x = std::log2 (std::max (x, 1e-6f));
    if (scale == Scale::Semitones)
        x = 12 * std::log2 (std::max (x, 1e-6f) / 440);
    return snap (x);
}

const std::vector<ModuleInfo>& catalog()
{
    static const std::vector<ModuleInfo> all = []
    {
        std::vector<ModuleInfo> v;
        registerModularCatalog (v);
        registerRxCatalog (v);
        nameInFrench (v);
        return v;
    }();
    return all;
}

const ModuleInfo* findInfo (const String& type)
{
    for (auto& i : catalog())
        if (i.type == type)
            return &i;
    return nullptr;
}

std::unique_ptr<AudioModule> createModule (const String& type, const std::vector<float>& p)
{
    if (type.startsWith ("modular."))
        return createModularModule (type, p);
    if (type.startsWith ("rx."))
        return createRxModule (type, p);
    return nullptr;
}

String originName (Origin o)
{
    return o == Origin::Modular ? "MODULAR" : (o == Origin::RandomizerX ? "RANDOMIZER X" : "PROTEON");
}
} // namespace proteon
