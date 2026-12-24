// PROTEON - ANKS Labs
// GENERER : le menu de KINETAKT, une petite fonction par ligne.
#include "PatternTools.h"

namespace proteon
{
using namespace tools;

namespace
{
using Random = juce::Random;

// une note ajoutee par GENERER : comme sa voisine, frappee normalement
Step fresh (const Pattern& old, int i)
{
    auto s = nearby (old, i);
    s.vel = 100;
    return s;
}

String euclid (Pattern& p, int hits)
{
    const auto old = p;
    const int k = std::min (hits, p.length);
    for (int i = 0; i < p.length; ++i)
    {
        const bool on = p.steps[(size_t) i].on;
        const bool wanted = (i * k) % p.length < k;
        if (wanted && ! on)
            put (p, i, fresh (old, i));
        else if (! wanted && on)
            drop (p, i);
    }
    return "Euclidien " + String (k) + " sur " + String (p.length) + " pas.";
}

String scatter (Pattern& p, float density, Random& r)
{
    const auto old = p;
    for (int i = 0; i < p.length; ++i)
    {
        const bool wanted = r.nextFloat() < density;
        if (wanted && ! p.steps[(size_t) i].on)
            put (p, i, fresh (old, i));
        else if (! wanted && p.steps[(size_t) i].on)
            drop (p, i);
    }
    return U8 ("Pas tirés au hasard. Garde, ou flèche retour.");
}

String mutate (Pattern& p, Random& r)
{
    const auto old = p;
    const int n = std::max (1, p.length / 5);
    for (int k = 0; k < n; ++k)
    {
        const int i = r.nextInt (p.length);
        if (p.steps[(size_t) i].on)
            drop (p, i);
        else
            put (p, i, fresh (old, i));
    }
    return "Mutation : " + String (n) + U8 (" pas changés.");
}

String humanize (Pattern& p, Random& r)
{
    for (int i : trigs (p))
    {
        auto& s = p.steps[(size_t) i];
        s.vel = juce::jlimit (20, 127, s.vel + pick (r, -30, 20));
    }
    return U8 ("Vélocités humanisées.");
}

String accidents (Pattern& p, Random& r)
{
    static const juce::StringArray cycles { "1:2", "2:2", "1:3", "1:4", "3:4", "4:4" };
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

String randomLocks (Pattern& p, const LockChoice* lock, Random& r)
{
    if (! lock)
        return U8 ("Touche d'abord un potard de cette piste : c'est lui qui bougera pas par pas.");
    auto where = trigs (p);
    if (where.empty())
        for (int i = 0; i < p.length; i += 2)
            where.push_back (i);
    int n = 0;
    for (int i : where)
    {
        if (r.nextFloat() >= 0.6f)
            continue;
        const float v = lock->norm + (r.nextFloat() - 0.5f) * 0.8f;
        n += p.steps[(size_t) i].setLock (lock->t, juce::jlimit (0.0f, 1.0f, v));
    }
    return String (n) + U8 (" locks tirés autour de la valeur actuelle.");
}

String pitches (Pattern& p, Random& r)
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

String addFill (Pattern& p)
{
    const auto old = p;
    const int n = std::min (4, p.length);
    for (int k = 0; k < n; ++k)
    {
        const int i = p.length - n + k;
        if (p.steps[(size_t) i].on)
            continue;
        auto s = fresh (old, i);
        s.cond = condFill;
        s.vel = 70 + k * 18;
        s.retrig = k == n - 1 ? 4 : (k == 1 ? 2 : 1);
        put (p, i, s);
    }
    if (p == old)
    {
        // plus de place : le dernier pas devient le fill
        auto& s = p.steps[(size_t) p.length - 1];
        s.retrig = 4;
        s.cond = condFill;
    }
    return U8 ("Fill posé : il joue seulement quand FILL est enfoncé.");
}

String rotate (Pattern& p, int by)
{
    const auto old = p;
    for (int i = 0; i < p.length; ++i)
        p.steps[(size_t) ((i + by + p.length) % p.length)] = old.steps[(size_t) i];
    return U8 ("Motif décalé.");
}

String reverse (Pattern& p)
{
    std::reverse (p.steps.begin(), p.steps.begin() + p.length);
    return U8 ("Pas inversés.");
}

String newLuck (Pattern& p, Random& r)
{
    p.seed = pick (r, 1, 999999);
    return U8 ("Dés relancés : les probabilités tombent autrement.");
}

String removeLocks (Pattern& p)
{
    for (auto& s : p.steps)
        s.clearLocks();
    return U8 ("Locks enlevés.");
}

String removeConditions (Pattern& p)
{
    for (auto& s : p.steps)
    {
        s.prob = 100;
        s.cond = 0;
    }
    p.prob = 100;
    return U8 ("Conditions et probabilités enlevées.");
}
} // namespace

const std::vector<GenItem>& generators()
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

String generate (Pattern& p, int id, const LockChoice* lock, Random& r)
{
    static const int hits[] = { 3, 4, 5, 7, 9, 11 };
    if (id >= 1 && id <= 6)
        return euclid (p, hits[id - 1]);
    if (id >= 7 && id <= 9)
        return scatter (p, 0.25f * (float) (id - 6), r);
    switch (id)
    {
        case 10: return mutate (p, r);
        case 11: return humanize (p, r);
        case 12: return accidents (p, r);
        case genLocks: return randomLocks (p, lock, r);
        case 14: return pitches (p, r);
        case 15: return addFill (p);
        case 16: return rotate (p, 1);
        case 17: return rotate (p, -1);
        case 18: return reverse (p);
        case genLuck: return newLuck (p, r);
        case genClearLocks: return removeLocks (p);
        case 21: return removeConditions (p);
        default: return {};
    }
}
} // namespace proteon
