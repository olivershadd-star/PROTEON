#include "Blocks.h"
#include "../engines/ModularBridge.h"
#include "../engines/RxBridge.h"

namespace proteon
{
static std::vector<int> firstEight (const std::vector<ParamInfo>& p)
{
    std::vector<int> f;
    for (int pass = 0; pass < 2; ++pass)
        for (int i = 0; i < (int) p.size() && f.size() < 8; ++i)
            if (! p[(size_t) i].hidden && (pass == 1 || p[(size_t) i].choices.isEmpty())
                && std::find (f.begin(), f.end(), i) == f.end())
                f.push_back (i);
    std::sort (f.begin(), f.end());
    return f;
}

std::vector<BlockView> blocksOf (const Construction& c, bool openRacks)
{
    std::vector<BlockView> v;
    auto source = [&] (int id, const char* name, std::vector<ParamInfo> infos, Origin o)
    {
        BlockView b;
        b.id = id;
        b.title = U8 (name);
        b.params = std::move (infos);
        b.origin = o;
        b.isSource = true;
        b.face = firstEight (b.params);
        v.push_back (std::move (b));
    };
    if (c.source == SourceKind::Oscillators)
    {
        source (kOscBlock, "OSCILLATEURS A / B", oscInfos (c.osc), Origin::Modular);
        v.back().face = { opLevelA, opLevelB, kOscCommon, kOscCommon + 1, kOscCommon + 16, opAttack, opDecay,
            opRelease };
    }
    else if (c.source == SourceKind::Zcr)
        source (kZcrBlock, "ZCR", zcrInfos(), Origin::Modular);
    else if (c.source == SourceKind::Wave)
        source (kWaveBlock, "WAVE", waveInfos(), Origin::Modular);
    else
        for (auto& r : rxBlocks (c))
        {
            BlockView b;
            b.id = r.id;
            b.type = r.type;
            b.origin = Origin::RandomizerX;
            b.isSource = true;
            b.title = r.name == "OUT" ? String ("SORTIE RX") : r.name;
            if (r.info && r.name != "OUT")
            {
                // deux briques pareilles gardent leur numero : VCO 2 > Oscillateur 2
                const auto number = r.name.getTrailingIntValue();
                b.title = r.info->title;
                if (number > 1 && r.info->type.getTrailingIntValue() != number)
                    b.title += " " + String (number);
            }
            if (r.info)
                b.params = r.info->params;
            b.face = firstEight (b.params);
            v.push_back (std::move (b));
        }
    auto module = [&] (const ModuleInst& m, int parent)
    {
        const auto* info = findInfo (m.type);
        if (! info)
            return;
        BlockView b;
        b.id = m.id;
        b.type = m.type;
        b.title = info->title;
        b.origin = info->origin;
        b.params = info->params;
        b.on = m.on;
        b.parent = parent;
        b.face = firstEight (b.params);
        if (info->origin == Origin::Modular)
        {
            b.face.clear();
            for (int i = 0; i < std::min (8, (int) b.params.size()); ++i)
                b.face.push_back (i);
        }
        v.push_back (std::move (b));
    };
    for (auto& m : c.chain)
    {
        if (m.type != "rack")
        {
            module (m, 0);
            continue;
        }
        BlockView b;
        b.id = m.id;
        b.type = m.type;
        b.title = m.name;
        b.origin = Origin::RandomizerX;
        b.on = m.on;
        b.isRack = true;
        for (auto& f : m.face)
            if (f.first < (int) m.kids.size())
                if (const auto* info = findInfo (m.kids[(size_t) f.first].type))
                {
                    auto p = info->params[(size_t) f.second];
                    p.label = String (f.first + 1) + " " + p.shown();
                    p.name = String (f.first + 1) + U8 ("·") + p.name;
                    b.face.push_back ((int) b.params.size());
                    b.params.push_back (p);
                }
        v.push_back (std::move (b));
        if (openRacks)
            for (auto& k : m.kids)
                module (k, m.id);
    }
    BlockView out;
    out.id = kOutBlock;
    out.title = "SORTIE";
    ParamInfo t;
    t.name = U8 ("Niveau");
    t.min = -30;
    t.max = 30;
    t.def = 0;
    t.unit = "dB";
    out.params.push_back (t);
    out.face = { 0 };
    v.push_back (std::move (out));
    return v;
}

static const ModuleInst* rackKid (const Construction& c, Target t, int& param)
{
    const auto* m = c.find (t.block);
    if (! m || m->type != "rack" || t.param < 0 || t.param >= (int) m->face.size())
        return nullptr;
    const auto f = m->face[(size_t) t.param];
    param = f.second;
    return f.first < (int) m->kids.size() ? &m->kids[(size_t) f.first] : nullptr;
}

float getParam (const Construction& c, Target t, int variant)
{
    auto at = [&] (const std::vector<float>& v)
    { return t.param >= 0 && t.param < (int) v.size() ? v[(size_t) t.param] : 0.0f; };
    if (t.block == kOscBlock)
        return at (c.osc);
    if (t.block == kZcrBlock)
        return at (c.zcr);
    if (t.block == kWaveBlock)
        return at (c.wave);
    if (t.block == kOutBlock)
        return c.trimDb;
    if (t.block == kMacroBlock)
        return t.param >= 0 && t.param < kMacros ? c.macros[(size_t) t.param].value : 0;
    if (t.block >= kRxBlock && t.block < kFirstInst)
        return rxGet (c, t.block, t.param, variant);
    int p = 0;
    if (const auto* k = rackKid (c, t, p))
        return k->p[(size_t) p];
    if (const auto* m = c.find (t.block))
        return at (m->p);
    return 0;
}

void setParam (Construction& c, Target t, float value, int variant)
{
    auto put = [&] (std::vector<float>& v)
    {
        if (t.param >= 0 && t.param < (int) v.size())
            v[(size_t) t.param] = value;
    };
    if (t.block == kOscBlock)
    {
        if (t.param == opTypeA || t.param == opTypeB)
        {
            setOscType (c.osc, t.param, (int) std::lround (value));
            return;
        }
        put (c.osc);
    }
    else if (t.block == kZcrBlock)
        put (c.zcr);
    else if (t.block == kWaveBlock)
        put (c.wave);
    else if (t.block == kOutBlock)
        c.trimDb = value;
    else if (t.block == kMacroBlock)
    {
        if (t.param >= 0 && t.param < kMacros)
            c.macros[(size_t) t.param].value = value;
    }
    else if (t.block >= kRxBlock && t.block < kFirstInst)
        rxSet (c, t.block, t.param, value, variant);
    else
    {
        int p = 0;
        if (const auto* k = rackKid (c, t, p))
            const_cast<ModuleInst*> (k)->p[(size_t) p] = value;
        else if (auto* m = c.find (t.block))
            put (m->p);
    }
}

const ParamInfo* paramInfo (const std::vector<BlockView>& blocks, Target t)
{
    static const ParamInfo macro = []
    {
        ParamInfo p;
        p.name = "Macro";
        return p;
    }();
    if (t.block == kMacroBlock)
        return &macro;
    for (auto& b : blocks)
        if (b.id == t.block && t.param >= 0 && t.param < (int) b.params.size())
            return &b.params[(size_t) t.param];
    return nullptr;
}

bool lockable (const ParamInfo& p, Target t)
{
    if (p.rebuild || t.block == kOutBlock)
        return false;
    return ! (t.block == kOscBlock && (t.param == opTypeA || t.param == opTypeB));
}

ModuleInst makeInst (Project& p, const String& type)
{
    ModuleInst m;
    m.id = p.nextId++;
    m.type = type;
    if (const auto* i = findInfo (type))
    {
        m.name = i->name;
        m.p = defaultsOf (i->params);
    }
    return m;
}

ModuleInst makeRack (Project& p, const juce::StringArray& types, const String& name)
{
    ModuleInst r;
    r.id = p.nextId++;
    r.type = "rack";
    r.name = name;
    for (auto& t : types)
        r.kids.push_back (makeInst (p, t));
    // les 8 commandes : a tour de role dans chaque brique
    std::vector<std::vector<int>> faces;
    for (auto& k : r.kids)
        if (const auto* i = findInfo (k.type))
            faces.push_back (firstEight (i->params));
        else
            faces.emplace_back();
    for (size_t round = 0; round < 8 && r.face.size() < 8; ++round)
        for (size_t k = 0; k < faces.size() && r.face.size() < 8; ++k)
            if (round < faces[k].size())
                r.face.emplace_back ((int) k, faces[k][round]);
    std::stable_sort (r.face.begin(), r.face.end());
    return r;
}

} // namespace proteon
