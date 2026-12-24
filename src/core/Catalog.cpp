#include "Catalog.h"

namespace proteon
{
String upper (String s)
{
    s = s.toUpperCase();
    const auto from = U8 ("éèêëàâçùûôîï"), to = U8 ("ÉÈÊËÀÂÇÙÛÔÎÏ");
    for (int i = 0; i < from.length(); ++i)
        s = s.replaceCharacter (from[i], to[i]);
    return s;
}

String ParamInfo::text (float v) const
{
    if (! choices.isEmpty())
    {
        const int i = juce::jlimit (0, choices.size() - 1, (int) std::lround (v - min));
        return choices[i];
    }
    if (step == 1.0f && min == 0.0f && max == 1.0f && unit.isEmpty())
        return v > 0.5f ? "Oui" : "Non";
    const float a = std::abs (v);
    String s = step >= 1.0f ? String ((int) std::lround (v)) : String (v, a >= 100 ? 0 : (a >= 10 ? 1 : 2));
    return unit.isEmpty() ? s : s + " " + unit;
}

const std::vector<ModuleInfo>& catalog ()
{
    static const std::vector<ModuleInfo> all = []
    {
        std::vector<ModuleInfo> v;
        registerModularCatalog (v);
        registerRxCatalog (v);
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
