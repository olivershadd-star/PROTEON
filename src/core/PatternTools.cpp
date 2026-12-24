#include "PatternTools.h"

namespace proteon::tools
{
int pick (juce::Random& r, int a, int b)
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
}

void drop (Pattern& p, int i)
{
    p.steps[(size_t) i] = Step();
}

void breathe (Pattern& p, int range, juce::Random& r)
{
    for (int i : trigs (p))
    {
        auto& s = p.steps[(size_t) i];
        s.vel = juce::jlimit (20, 127, s.vel + pick (r, -range, range * 2 / 3));
    }
}

void sprinkle (Pattern& p, const std::vector<LockChoice>& choices, int params, float density, float reach, bool lonely,
    bool glide, juce::Random& r)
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
} // namespace proteon::tools
