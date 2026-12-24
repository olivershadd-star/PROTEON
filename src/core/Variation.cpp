// PROTEON - ANKS Labs
// VARIER : sept recettes, de B (presque pareil) a H (le break), une fonction chacune.
#include "PatternTools.h"
#include "Blocks.h"
#include "../engines/RxBridge.h"
#include <set>

namespace proteon
{
using namespace tools;

bool isFoundation (const Project& p, const Construction& c)
{
    const auto style = c.sheet.style.isNotEmpty() ? c.sheet.style : p.styleId;
    String family;
    for (auto& s : styles())
        if (s.id == style)
            family = s.family;
    return c.role == "KICK" && (family == "TECHNO" || style == "INDUS_TECHNO");
}

std::vector<LockChoice> lockChoices (const Construction& c, int variant)
{
    static const juce::StringArray never { "gain", "niveau", "sortie", "volume", "pano", "pan", "pompe", "level",
        "note", "accord", "octave", "demi", "tune", "hauteur", "vie", "coupe-bas", "graves" };
    std::vector<LockChoice> v;
    for (auto& b : blocksOf (c, false))
    {
        if (b.id == kOutBlock || ! b.on)
            continue;
        for (int k : b.face)
        {
            const auto& p = b.params[(size_t) k];
            const Target t { b.id, k };
            if (! lockable (p, t) || ! p.choices.isEmpty() || p.hidden)
                continue;
            const auto n = p.name.toLowerCase();
            bool skip = false;
            for (auto& w : never)
                skip |= n.contains (w);
            if (! skip)
                v.push_back ({ t, p.toNorm (getParam (c, t, variant)) });
        }
    }
    return v;
}

namespace
{
// Tout ce qu'une recette a sous la main
struct Cook
{
    Pattern& p;                // le motif en cours de fabrication
    const std::vector<int> on; // les pas qui jouent dans le motif de depart
    const std::vector<LockChoice>& locks;
    const float a;     // de 0 (leger) a 1 (mechant)
    const float reach; // ampleur des locks
    juce::Random& r;

    int bars() const { return std::max (1, p.length / 16); }

    int first() const { return on.empty() ? 0 : on.front(); }

    void season (int params, float density, float by) { sprinkle (p, locks, params, density, by, false, false, r); }
};

// B : la frappe et le timbre
void strike (Cook& k)
{
    breathe (k.p, 8 + (int) (26 * k.a), k.r);
    k.season (1 + (k.a > 0.5f), 0.35f + 0.4f * k.a, k.reach);
}

// C : des notes changent de place
void moveNotes (Cook& k)
{
    auto& p = k.p;
    auto list = k.on;
    shuffle (list, k.r);
    int left = k.bars() * (1 + (int) std::lround (k.a * 3));
    for (int i : list)
    {
        if (left <= 0)
            break;
        if (i == k.first())
            continue;
        const int way = k.r.nextBool() ? 1 : -1;
        const int to = (i + way * pick (k.r, 1, k.a > 0.6f ? 3 : 2) + p.length) % p.length;
        if (p.steps[(size_t) to].on)
            continue;
        auto s = p.steps[(size_t) i];
        s.micro = 0;
        p.steps[(size_t) to] = s;
        drop (p, i);
        --left;
    }
    breathe (p, 8, k.r);
    if (k.a > 0.4f)
        k.season (1, 0.3f, k.reach);
}

// La condition "au 2e tour sur 2"
int everySecondTurn()
{
    for (int c = condCycles; c < conditionNames().size(); ++c)
    {
        int x = 0, y = 0;
        if (conditionCycle (c, x, y) && x == 2 && y == 2)
            return c;
    }
    return condNone;
}

// D : la fin du motif se remplit et monte ; une fois sur deux, seulement un tour sur deux
void relaunch (Cook& k)
{
    auto& p = k.p;
    const int n = std::min (p.length / 2, 2 + (int) std::lround (k.a * 4));
    const bool alternate = k.r.nextFloat() < 0.5f && p.length <= 32;
    for (int j = 0; j < n; ++j)
    {
        const int i = p.length - n + j;
        const bool empty = ! p.steps[(size_t) i].on, last = j + 1 == n;
        if (empty && k.r.nextFloat() > 0.55f + 0.4f * k.a && ! last)
            continue;
        auto s = empty ? nearby (p, i) : p.steps[(size_t) i];
        s.vel = juce::jlimit (30, 127, 55 + j * 65 / std::max (1, n - 1));
        if (last || k.r.nextFloat() < k.a * 0.5f)
            s.retrig = pick (k.r, 2, k.a > 0.6f ? 4 : 3);
        if (empty && alternate)
            s.cond = everySecondTurn();
        put (p, i, s);
    }
    k.season (1, 0.25f, k.reach);
}

// E : des notes s'en vont, l'appui reste
void thin (Cook& k)
{
    auto list = k.on;
    shuffle (list, k.r);
    int left = (int) std::lround ((double) k.on.size() * (0.3 + 0.35 * k.a));
    for (int i : list)
    {
        if (left <= 0)
            break;
        const bool anchor = i == k.first() || (i % 16 == 0 && k.a < 0.7f);
        if (anchor)
            continue;
        drop (k.p, i);
        --left;
    }
}

// F : des notes fantomes entre les autres
void densify (Cook& k)
{
    auto free = gaps (k.p);
    shuffle (free, k.r);
    int left = std::max (1, (int) std::lround ((double) free.size() * (0.15 + 0.35 * k.a)));
    for (int i : free)
    {
        if (left-- <= 0)
            break;
        auto s = nearby (k.p, i);
        s.vel = juce::jlimit (25, 110, s.vel * pick (k.r, 45, 75) / 100);
        if (k.r.nextFloat() < 0.25f + 0.35f * k.a)
            s.prob = pick (k.r, 45, 85);
        if (k.r.nextFloat() < 0.2f * k.a)
            s.retrig = 2;
        put (k.p, i, s);
    }
}

// G : le motif glisse autour de son premier pas
void displace (Cook& k)
{
    auto& p = k.p;
    const int by = k.a < 0.4f ? 1 : pick (k.r, 1, 3), way = k.r.nextBool() ? by : -by;
    Pattern q = p;
    for (int i = 0; i < p.length; ++i)
        q.steps[(size_t) i] = Step();
    q.steps[(size_t) k.first()] = p.steps[(size_t) k.first()];
    for (int i : k.on)
    {
        if (i == k.first())
            continue;
        const bool stay = k.r.nextFloat() > 0.45f + 0.5f * k.a;
        const int to = stay ? i : (i + way + p.length) % p.length;
        if (! q.steps[(size_t) to].on)
            q.steps[(size_t) to] = p.steps[(size_t) i];
        else if (! q.steps[(size_t) i].on)
            q.steps[(size_t) i] = p.steps[(size_t) i];
    }
    p = q;
    for (int i : trigs (p))
        if (i != k.first() && k.r.nextFloat() < 0.3f * k.a)
            p.steps[(size_t) i].micro = pick (k.r, 2, 8);
}

// H : le strict minimum, qui ouvre le son
void breakdown (Cook& k)
{
    std::set<int> keep { k.first() };
    for (int bar = 0; bar < k.bars(); ++bar)
    {
        if (k.r.nextFloat() >= 0.75f - 0.4f * k.a)
            continue;
        std::vector<int> here;
        for (int i : k.on)
            if (i / 16 == bar && i != k.first())
                here.push_back (i);
        if (! here.empty())
            keep.insert (here[(size_t) k.r.nextInt ((int) here.size())]);
    }
    for (int i : k.on)
        if (! keep.count (i))
            drop (k.p, i);
    k.season (2, 0.9f, k.reach * 1.3f);
}

// Nappe, drone, note longue : la matiere bouge, les notes presque pas. held : son sans notes, tenu par son module.
void sustain (Cook& k, int recipe, bool held)
{
    auto& p = k.p;
    const float reach = k.reach * (recipe == 7 ? 1.3f : 1.0f);
    sprinkle (p, k.locks, 1 + recipe % 3 + (k.a > 0.6f), 0.45f + 0.4f * k.a, reach, true, recipe != 3, k.r);
    if (! held && ! k.on.empty())
    {
        static const int jump[] = { 12, -12, 7, 3, -5 };
        auto& s = p.steps[(size_t) k.on[(size_t) k.r.nextInt ((int) k.on.size())]];
        if (k.a > 0.45f && (recipe == 2 || recipe == 6))
            s.note = juce::jlimit (12, 108, s.note + jump[k.r.nextInt (k.a > 0.75f ? 5 : 2)]);
        if (recipe == 7 && s.len >= 8)
            s.len = std::max (2, s.len / 2);
        const int end = p.length - 2;
        if (recipe == 3 && p.length >= 16 && ! p.steps[(size_t) end].on && s.len < p.length)
        {
            auto x = nearby (p, end);
            x.len = 2;
            x.vel = std::max (40, x.vel - 20);
            put (p, end, x);
        }
    }
    if (k.locks.empty())
        breathe (p, 12, k.r);
}

bool isSustained (const Pattern& p, const std::vector<int>& on)
{
    double total = 0;
    for (int i : on)
        total += p.steps[(size_t) i].len;
    return on.size() <= 2 || total / (double) on.size() >= 6;
}
} // namespace

Pattern vary (
    const Pattern& src, int recipe, float amount, const std::vector<LockChoice>& locks, bool held, juce::Random& r)
{
    Pattern p = src;
    p.seed = pick (r, 1, 999999);
    const float a = juce::jlimit (0.0f, 1.0f, amount);
    Cook k { p, trigs (src), locks, a, 0.10f + 0.40f * a, r };
    if (held || isSustained (src, k.on))
    {
        sustain (k, recipe, held);
        return p;
    }
    switch (recipe)
    {
        case 1: strike (k); break;
        case 2: moveNotes (k); break;
        case 3: relaunch (k); break;
        case 4: thin (k); break;
        case 5: densify (k); break;
        case 6: displace (k); break;
        default: breakdown (k); break;
    }
    // jamais une copie conforme
    auto same = p;
    same.seed = src.seed;
    if (same == src)
    {
        breathe (p, 14 + (int) (20 * a), r);
        k.season (1, 0.5f, k.reach);
    }
    return p;
}
} // namespace proteon
