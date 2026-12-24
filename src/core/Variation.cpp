#include "Variation.h"
#include "../audio/Voice.h"

namespace proteon
{
namespace
{
using R = juce::Random;

int pick (R& r, int a, int b)
{
    return a + r.nextInt (b - a + 1);
}

std::vector<int> trigs (const Pattern& p)
{
    std::vector<int> v;
    for (int i = 0; i < p.length; ++i)
        if (p.steps[(size_t) i].on)
            v.push_back (i);
    return v;
}

std::vector<int> gaps (const Pattern& p)
{
    std::vector<int> v;
    for (int i = 0; i < p.length; ++i)
        if (! p.steps[(size_t) i].on)
            v.push_back (i);
    return v;
}

template <class T>
void shuffle (std::vector<T>& v, R& r)
{
    for (int i = (int) v.size() - 1; i > 0; --i)
        std::swap (v[(size_t) i], v[(size_t) r.nextInt (i + 1)]);
}

// une note neuve reprend le son de celle d'avant : meme hauteur, meme duree courte
Step nearby (const Pattern& p, int i)
{
    Step s;
    for (int b = 1; b <= p.length; ++b)
        if (const auto& o = p.steps[(size_t) ((i - b + p.length) % p.length)]; o.on)
        {
            s = o;
            s.clearLocks();
            s.cond = 0;
            s.prob = 100;
            s.micro = 0;
            s.retrig = 1;
            s.slide = false;
            s.len = 1;
            s.gate = std::min (s.gate, 90);
            break;
        }
    s.on = true;
    return s;
}

void put (Pattern& p, int i, Step s)
{
    const auto old = p.steps[(size_t) i];
    s.locks = old.locks;
    s.lock = old.lock;
    p.steps[(size_t) i] = s;
} // garde les locks deja poses

void drop (Pattern& p, int i)
{
    p.steps[(size_t) i] = Step();
}

void breathe (Pattern& p, int range, R& r)
{
    for (int i : trigs (p))
    {
        auto& s = p.steps[(size_t) i];
        s.vel = juce::jlimit (20, 127, s.vel + pick (r, -range, range * 2 / 3));
    }
}

void sprinkle (Pattern& p, const std::vector<LockChoice>& choices, int params, float density, float reach, bool lonely,
    bool glide, R& r)
{
    if (choices.empty())
        return;
    auto pool = choices;
    shuffle (pool, r);
    for (int k = 0; k < params && k < (int) pool.size(); ++k)
    {
        const auto& c = pool[(size_t) k];
        std::vector<int> where = lonely ? std::vector<int>() : trigs (p);
        if (where.size() < 3)
            for (int i = 0; i < p.length; i += 4)
                if (! p.steps[(size_t) i].on)
                    where.push_back (i); // son tenu : des locks sans note
        bool any = false;
        for (int i : where)
        {
            if (r.nextFloat() > density && (any || i != where.back()))
                continue;
            auto& s = p.steps[(size_t) i];
            float d = (0.35f + 0.65f * r.nextFloat()) * reach * (r.nextBool() ? 1.0f : -1.0f);
            if (c.norm + d > 1 || c.norm + d < 0)
                d = -d; // rebondit plutot que de coller au bord
            if (s.setLock (c.t, c.norm + d))
            {
                any = true;
                if (glide)
                    s.slide = s.slide || ! s.on;
            }
        }
    }
}

int anchorOf (const Pattern& p)
{
    const auto t = trigs (p);
    return t.empty() ? 0 : t.front();
}
} // namespace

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

const char* recipeName (int i)
{
    static const char* n[] = { "ton motif", "frappe et timbre", "des notes bougent", "relance de fin", "allégé",
        "plus dense", "déplacé", "break" };
    return n[juce::jlimit (0, 7, i)];
}

Pattern vary (const Pattern& src, int recipe, float a, const std::vector<LockChoice>& locks, bool held, R& r)
{
    Pattern p = src;
    p.seed = pick (r, 1, 999999);
    a = juce::jlimit (0.0f, 1.0f, a);
    const auto on = trigs (src);
    double total = 0;
    for (int i : on)
        total += src.steps[(size_t) i].len;
    const bool sustained = held || on.size() <= 2 || total / (double) on.size() >= 6;
    const float reach = 0.10f + 0.40f * a;
    if (sustained)
    {
        // nappe, drone, note longue : la matiere bouge, les notes presque pas
        sprinkle (p, locks, 1 + recipe % 3 + (a > 0.6f), 0.45f + 0.4f * a, reach * (recipe == 7 ? 1.3f : 1.0f), true,
            recipe != 3, r);
        if (! held && ! on.empty())
        {
            const int i = on[(size_t) r.nextInt ((int) on.size())];
            auto& s = p.steps[(size_t) i];
            static const int jump[] = { 12, -12, 7, 3, -5 };
            if (a > 0.45f && (recipe == 2 || recipe == 6))
                s.note = juce::jlimit (12, 108, s.note + jump[r.nextInt (a > 0.75f ? 5 : 2)]);
            if (recipe == 7 && s.len >= 8)
                s.len = std::max (2, s.len / 2);
            if (recipe == 3 && p.length >= 16)
            {
                auto x = nearby (p, p.length - 2);
                x.len = 2;
                x.vel = std::max (40, x.vel - 20);
                if (! p.steps[(size_t) p.length - 2].on && s.len < p.length)
                    put (p, p.length - 2, x);
            }
        }
        if (locks.empty())
            breathe (p, 12, r);
        return p;
    }
    const int bars = std::max (1, p.length / 16), first = anchorOf (src);
    switch (recipe)
    {
        case 1:
            breathe (p, 8 + (int) (26 * a), r);
            sprinkle (p, locks, 1 + (a > 0.5f), 0.35f + 0.4f * a, reach, false, false, r);
            break;
        case 2:
        {
            auto move = on;
            shuffle (move, r);
            int left = bars * (1 + (int) std::lround (a * 3));
            for (int i : move)
            {
                if (left <= 0)
                    break;
                if (i == first)
                    continue;
                const int to = (i + (r.nextBool() ? 1 : -1) * pick (r, 1, a > 0.6f ? 3 : 2) + p.length) % p.length;
                if (p.steps[(size_t) to].on)
                    continue;
                auto s = p.steps[(size_t) i];
                s.micro = 0;
                p.steps[(size_t) to] = s;
                drop (p, i);
                --left;
            }
            breathe (p, 8, r);
            if (a > 0.4f)
                sprinkle (p, locks, 1, 0.3f, reach, false, false, r);
            break;
        }
        case 3:
        {
            // la fin du motif se remplit et monte ; une fois sur deux, seulement un tour sur deux
            const int n = std::min (p.length / 2, 2 + (int) std::lround (a * 4));
            const int every = r.nextFloat() < 0.5f && p.length <= 32 ? 1 : 0;
            for (int k = 0; k < n; ++k)
            {
                const int i = p.length - n + k;
                if (! p.steps[(size_t) i].on && r.nextFloat() > 0.55f + 0.4f * a && k + 1 < n)
                    continue;
                auto s = p.steps[(size_t) i].on ? p.steps[(size_t) i] : nearby (p, i);
                const bool fresh = ! p.steps[(size_t) i].on;
                s.vel = juce::jlimit (30, 127, 55 + k * 65 / std::max (1, n - 1));
                if (k + 1 == n || r.nextFloat() < a * 0.5f)
                    s.retrig = pick (r, 2, a > 0.6f ? 4 : 3);
                if (fresh && every)
                    for (int c = condCycles; c < conditionNames().size(); ++c)
                    {
                        int x = 0, y = 0;
                        if (conditionCycle (c, x, y) && x == 2 && y == 2)
                            s.cond = c;
                    }
                put (p, i, s);
            }
            sprinkle (p, locks, 1, 0.25f, reach, false, false, r);
            break;
        }
        case 4:
        {
            auto out = on;
            shuffle (out, r);
            int left = (int) std::lround ((double) on.size() * (0.3 + 0.35 * a));
            for (int i : out)
            {
                if (left <= 0)
                    break;
                if (i == first || (i % 16 == 0 && a < 0.7f))
                    continue;
                drop (p, i);
                --left;
            }
            break;
        }
        case 5:
        {
            auto free = gaps (p);
            shuffle (free, r);
            int left = std::max (1, (int) std::lround ((double) free.size() * (0.15 + 0.35 * a)));
            for (int i : free)
            {
                if (left-- <= 0)
                    break;
                auto s = nearby (p, i);
                s.vel = juce::jlimit (25, 110, s.vel * pick (r, 45, 75) / 100); // notes fantomes
                if (r.nextFloat() < 0.25f + 0.35f * a)
                    s.prob = pick (r, 45, 85);
                if (r.nextFloat() < 0.2f * a)
                    s.retrig = 2;
                put (p, i, s);
            }
            break;
        }
        case 6:
        {
            const int by = a < 0.4f ? 1 : pick (r, 1, 3), dir = r.nextBool() ? by : -by;
            Pattern q = p;
            for (int i = 0; i < p.length; ++i)
                q.steps[(size_t) i] = Step();
            q.steps[(size_t) first] = p.steps[(size_t) first];
            for (int i : on)
            {
                if (i == first)
                    continue;
                const bool stay = r.nextFloat() > 0.45f + 0.5f * a;
                const int to = stay ? i : (i + dir + p.length) % p.length;
                if (! q.steps[(size_t) to].on)
                    q.steps[(size_t) to] = p.steps[(size_t) i];
                else if (! q.steps[(size_t) i].on)
                    q.steps[(size_t) i] = p.steps[(size_t) i];
            }
            p = q;
            for (int i : trigs (p))
                if (i != first && r.nextFloat() < 0.3f * a)
                    p.steps[(size_t) i].micro = pick (r, 2, 8);
            break;
        }
        default:
        {
            // break : le strict minimum, qui ouvre le son
            std::vector<int> keep { first };
            for (int b = 0; b < bars; ++b)
                if (r.nextFloat() < 0.75f - 0.4f * a)
                {
                    std::vector<int> c;
                    for (int i : on)
                        if (i / 16 == b && i != first)
                            c.push_back (i);
                    if (! c.empty())
                        keep.push_back (c[(size_t) r.nextInt ((int) c.size())]);
                }
            for (int i : on)
                if (std::find (keep.begin(), keep.end(), i) == keep.end())
                    drop (p, i);
            sprinkle (p, locks, 2, 0.9f, reach * 1.3f, false, false, r);
            break;
        }
    }
    auto same = p;
    same.seed = src.seed;
    if (same == src)
    {
        breathe (p, 14 + (int) (20 * a), r);
        sprinkle (p, locks, 1, 0.5f, reach, false, false, r);
    }
    return p;
}

// ====================================================================== GENERER
const std::vector<GenItem>& generators ()
{
    static const std::vector<GenItem> g { { 1, "Euclidien : 3 coups" }, { 2, "Euclidien : 4 coups" },
        { 3, "Euclidien : 5 coups" }, { 4, "Euclidien : 7 coups" }, { 5, "Euclidien : 9 coups" },
        { 6, "Euclidien : 11 coups" }, {}, { 7, "Au hasard, léger (25 %)" }, { 8, "Au hasard, moyen (50 %)" },
        { 9, "Au hasard, dense (75 %)" }, {}, { 10, "Muter : changer 20 % des pas" }, { 11, "Vélocités humaines" },
        { 12, "Accidents : probabilités, conditions, roulements" }, { 13, "Locks au hasard" },
        { 14, "Hauteurs au hasard (gamme mineure)" }, { 15, "Ajouter un FILL en fin de motif" }, {},
        { 16, "Décaler d'un pas vers la droite" }, { 17, "Décaler d'un pas vers la gauche" },
        { 18, "Inverser l'ordre des pas" }, {}, { 19, "Relancer les dés des probabilités" },
        { 20, "Enlever tous les locks" }, { 21, "Enlever conditions et probabilités" } };
    return g;
}

String generate (Pattern& p, int id, const LockChoice* lock, R& r)
{
    static const int hits[] = { 3, 4, 5, 7, 9, 11 };
    const Pattern old = p;
    auto fresh = [&] (int i)
    {
        auto s = nearby (old, i);
        s.vel = 100;
        return s;
    };
    if (id >= 1 && id <= 6)
    {
        const int k = std::min (hits[id - 1], p.length);
        for (int i = 0; i < p.length; ++i)
        {
            auto& s = p.steps[(size_t) i];
            if ((i * k) % p.length < k)
            {
                if (! s.on)
                    put (p, i, fresh (i));
            }
            else if (s.on)
                drop (p, i);
        }
        return "Euclidien " + String (k) + " sur " + String (p.length) + " pas.";
    }
    if (id >= 7 && id <= 9)
    {
        const float density = 0.25f * (float) (id - 6);
        for (int i = 0; i < p.length; ++i)
        {
            const bool on = r.nextFloat() < density;
            if (on && ! p.steps[(size_t) i].on)
                put (p, i, fresh (i));
            else if (! on && p.steps[(size_t) i].on)
                drop (p, i);
        }
        return U8 ("Pas tirés au hasard. Garde, ou flèche retour.");
    }
    switch (id)
    {
        case 10:
        {
            const int n = std::max (1, p.length / 5);
            for (int k = 0; k < n; ++k)
            {
                const int i = r.nextInt (p.length);
                if (p.steps[(size_t) i].on)
                    drop (p, i);
                else
                    put (p, i, fresh (i));
            }
            return "Mutation : " + String (n) + U8 (" pas changés.");
        }
        case 11:
            for (int i : trigs (p))
            {
                auto& s = p.steps[(size_t) i];
                s.vel = juce::jlimit (20, 127, s.vel + pick (r, -30, 20));
            }
            return U8 ("Vélocités humanisées.");
        case 12:
        {
            juce::StringArray cycles { "1:2", "2:2", "1:3", "1:4", "3:4", "4:4" };
            const auto names = conditionNames();
            for (int i : trigs (p))
            {
                auto& s = p.steps[(size_t) i];
                const float x = r.nextFloat();
                if (x < 0.25f)
                    s.prob = pick (r, 40, 90);
                else if (x < 0.40f)
                    s.cond = std::max (0, names.indexOf (cycles[r.nextInt (6)]));
                else if (x < 0.48f)
                    s.retrig = pick (r, 2, 4);
                else if (x < 0.55f)
                    s.micro = pick (r, -8, 8);
            }
            return U8 ("Accidents semés : probabilités, tours, roulements, décalages.");
        }
        case 13:
        {
            if (! lock)
                return U8 ("Touche d'abord un potard de cette piste : c'est lui qui bougera pas par pas.");
            auto where = trigs (p);
            if (where.empty())
                for (int i = 0; i < p.length; i += 2)
                    where.push_back (i);
            int n = 0;
            for (int i : where)
                if (r.nextFloat() < 0.6f)
                    n += p.steps[(size_t) i].setLock (
                        lock->t, juce::jlimit (0.0f, 1.0f, lock->norm + (r.nextFloat() - 0.5f) * 0.8f));
            return String (n) + U8 (" locks tirés autour de la valeur actuelle.");
        }
        case 14:
        {
            static const int minor[] = { 0, 3, 5, 7, 10, 12 };
            int low = 127;
            for (int i : trigs (p))
                low = std::min (low, p.steps[(size_t) i].note);
            for (int i : trigs (p))
                if (r.nextFloat() < 0.7f)
                    p.steps[(size_t) i].note = std::min (127, low + minor[r.nextInt (6)]);
            return U8 ("Hauteurs tirées dans la gamme mineure.");
        }
        case 15:
        {
            const int n = std::min (4, p.length);
            for (int k = 0; k < n; ++k)
            {
                const int i = p.length - n + k;
                if (p.steps[(size_t) i].on)
                    continue;
                auto s = fresh (i);
                s.cond = condFill;
                s.vel = 70 + k * 18;
                s.retrig = k == n - 1 ? 4 : (k == 1 ? 2 : 1);
                put (p, i, s);
            }
            if (p == old)
            {
                auto& s = p.steps[(size_t) p.length - 1];
                s.retrig = 4;
                s.cond = condFill;
            }
            return U8 ("Fill posé : il joue seulement quand FILL est enfoncé.");
        }
        case 16:
        case 17:
            for (int i = 0; i < p.length; ++i)
                p.steps[(size_t) ((i + (id == 16 ? 1 : p.length - 1)) % p.length)] = old.steps[(size_t) i];
            return U8 ("Motif décalé.");
        case 18: std::reverse (p.steps.begin(), p.steps.begin() + p.length); return U8 ("Pas inversés.");
        case 19: p.seed = pick (r, 1, 999999); return U8 ("Dés relancés : les probabilités tombent autrement.");
        case 20:
            for (auto& s : p.steps)
                s.clearLocks();
            return U8 ("Locks enlevés.");
        case 21:
            for (auto& s : p.steps)
            {
                s.prob = 100;
                s.cond = 0;
            }
            p.prob = 100;
            return U8 ("Conditions et probabilités enlevées.");
        default: return {};
    }
}
} // namespace proteon
