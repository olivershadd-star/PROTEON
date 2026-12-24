#include "Sequence.h"

namespace proteon
{
static double unitHash (juce::uint32 seed, juce::int64 k)
{
    juce::uint64 h = (juce::uint64) seed * 0x9E3779B97F4A7C15ull ^ ((juce::uint64) k + 1) * 0xC2B2AE3D27D4EB4Full;
    h ^= h >> 31;
    h *= 0xBF58476D1CE4E5B9ull;
    h ^= h >> 29;
    h *= 0x94D049BB133111EBull;
    h ^= h >> 32;
    return (double) (h >> 11) / 9007199254740992.0;
}

void SequencePlayer::setPattern (const Pattern& p, double clip16, const std::vector<Pattern>* neighbours)
{
    pat = p;
    pat.length = juce::jlimit (1, kMaxSteps, p.length);
    above = neighbours;
    wrap[0] = std::max<juce::int64> (1, std::llround (clip16 * speedFactor (pat.speed)));
    for (int d = 1; d <= depth(); ++d)
    {
        const auto& q = at (d);
        const double one = q.lengthIn16();
        // meme duree que la boucle calculee de la voisine (sans son harmonie), sans allocation
        juce::int64 turns = 1;
        for (int i = 0; i < q.length; ++i)
        {
            int a = 0, b = 0;
            if (const auto& s = q.steps[(size_t) i]; s.on && conditionCycle (s.cond, a, b))
            {
                juce::int64 x = turns, y = b;
                while (y)
                {
                    const auto r = x % y;
                    x = y;
                    y = r;
                }
                turns = turns / x * b;
            }
        }
        const double base = one * std::max (1.0, std::ceil (64.0 / one - 1e-9)), least = q.hasChance() ? 128 : 0;
        double len = base;
        while (len + base <= 256.0 + 1e-6 && ! (len >= least - 1e-6 && std::llround (len / one) % turns == 0))
            len += base;
        wrap[(size_t) d] = std::max<juce::int64> (1, std::llround (std::min (256.0, len) * speedFactor (q.speed)));
    }
}

void SequencePlayer::reset ()
{
    cursor = -1;
    held = -1;
    offAt = 1e18;
    slideHold = false;
    run.on = false;
}

double SequencePlayer::timeOf (int d, juce::int64 k) const
{
    const auto& p = at (d);
    const auto& s = step (d, k);
    const double swing = inClip (d, k) % 2 ? (juce::jlimit (50, 80, p.swing) - 50) / 50.0 : 0.0;
    return ((double) k + juce::jlimit (-23, 23, s.micro) / 24.0 + swing) / speedFactor (p.speed);
}

bool SequencePlayer::lucky (int d, juce::int64 k) const
{
    const int c = chanceOf (d, step (d, k));
    return c >= 100 || (c > 0 && unitHash ((juce::uint32) at (d).seed, inClip (d, k)) * 100 < c);
}

bool SequencePlayer::neighbour (int d, juce::int64 k, int budget) const
{
    if (d >= depth() || budget <= 0)
        return false;
    const double t = timeOf (d, k) + 1e-6;
    auto j = (juce::int64) std::floor (t * speedFactor (at (d + 1).speed)) + 1;
    for (int guard = 0; guard < 4 && timeOf (d + 1, j) > t; ++guard)
        --j;
    return last (d + 1, j, budget - 1);
}

bool SequencePlayer::last (int d, juce::int64 k, int budget) const
{
    if (budget <= 0)
        return false;
    const auto turns = std::min<juce::int64> (wrap[(size_t) d], 4 * kMaxSteps);
    for (juce::int64 i = 0; i < turns; ++i)
    {
        const auto& s = step (d, k - i);
        const bool chance = chanceOf (d, s) < 100;
        if (! s.on || (s.cond == condNone && ! chance))
            continue;
        if (s.cond == condPre || s.cond == condNotPre)
        {
            if (! chance)
                continue; // PRE lit le resultat, il ne le change pas
            const bool before = last (d, k - i - 1, budget - 1);
            return before == (s.cond == condPre) ? lucky (d, k - i) : before;
        }
        return pass (d, k - i, budget - 1);
    }
    return false;
}

bool SequencePlayer::pass (int d, juce::int64 k, int budget) const
{
    const auto& s = step (d, k);
    if (! s.on)
        return false;
    const auto loop = inClip (d, k) / at (d).length;
    bool ok = true;
    switch (s.cond)
    {
        case condNone: break;
        case condFill: ok = fill; break;
        case condNotFill: ok = ! fill; break;
        case condPre: ok = last (d, k - 1, budget - 1); break;
        case condNotPre: ok = ! last (d, k - 1, budget - 1); break;
        case condNei: ok = neighbour (d, k, budget); break;
        case condNotNei: ok = ! neighbour (d, k, budget); break;
        case condFirst: ok = loop == 0; break;
        case condNotFirst: ok = loop != 0; break;
        default:
        {
            int a = 1, b = 1;
            if (conditionCycle (s.cond, a, b))
                ok = loop % b == a - 1;
        }
    }
    return ok && lucky (d, k);
}

bool SequencePlayer::passes (juce::int64 k)
{
    return pass (0, k, 64);
}

void SequencePlayer::begin (const Step& s, double t, juce::int64 k)
{
    const double unit = 1.0 / speedFactor (pat.speed);
    const int hits = juce::jlimit (1, 8, s.retrig);
    run = {};
    run.on = true;
    run.next = t;
    run.k = k;
    run.vel = juce::jlimit (1, 127, s.vel);
    run.notes[0] = juce::jlimit (0, 127, s.note);
    const double gate = juce::jlimit (0.02, 1.0, s.gate * pat.gate / 10000.0);
    if (pat.arp.mode > 0)
    {
        int n = 1;
        for (int c : pat.arp.notes)
            if (c != kNoChord)
            {
                const int x = juce::jlimit (0, 127, s.note + c);
                bool twice = false;
                for (int i = 0; i < n; ++i)
                    twice |= run.notes[(size_t) i] == x;
                if (! twice)
                    run.notes[(size_t) n++] = x;
            }
        const int base = n;
        for (int o = 1; o < juce::jlimit (1, 4, pat.arp.octaves); ++o)
            for (int i = 0; i < base; ++i)
                run.notes[(size_t) n++] = juce::jlimit (0, 127, run.notes[(size_t) i] + 12 * o);
        if (pat.arp.mode != 5)
            std::sort (run.notes.begin(), run.notes.begin() + n);
        run.arp = true;
        run.size = n;
        run.delta = arpSteps (pat.arp.speed) * unit;
        run.gate = juce::jlimit (5, 100, pat.arp.gate) / 100.0;
        run.end = t + (pat.arp.hold ? kMaxSteps : s.len) * unit - 1e-9;
    }
    else if (hits > 1)
    {
        run.delta = unit / hits;
        run.end = t + unit - 1e-9;
    }
    else
    {
        run.delta = 1e9;
        run.end = t + 1e-9;
        run.slide = s.slide;
        run.slideOff = s.slide ? t + (s.len + 1) * unit : t + std::max (0.03 * unit, s.len * unit * gate - 0.02 * unit);
    }
    if (s.slide && pat.arp.mode == 0)
        run.slide = true;
}

int SequencePlayer::process (double pos16, int n, double sr, double bpm, bool playing, NoteEv* out, int maxOut,
    StepEv* steps, int maxSteps, int* numSteps)
{
    int count = 0, fired = 0;
    if (numSteps)
        *numSteps = 0;
    auto emit = [&] (int offset, int note, float vel, bool on, bool legato)
    {
        if (count < maxOut)
            out[count++] = { juce::jlimit (0, n - 1, offset), note, vel, on, legato };
    };
    auto release = [&] (int offset)
    {
        if (held >= 0)
            emit (offset, held, 0, false, false);
        held = -1;
        offAt = 1e18;
        slideHold = false;
    };
    if (! playing)
    {
        if (cursor >= 0)
        {
            release (0);
            reset();
        }
        return count;
    }
    const double per = bpm / (15.0 * sr), speed = speedFactor (pat.speed), unit = 1.0 / speed;
    const bool jump = cursor < 0 || std::abs (pos16 - cursor) > 0.02;
    if (jump)
    {
        release (0);
        run.on = false;
        cursor = pos16;
    }
    const double from = cursor, to = std::max (from, pos16 + n * per), eps = jump ? 1e-6 : 1e-9;
    cursor = to;
    auto offset = [&] (double t) { return (int) std::ceil ((t - pos16) / per - 1e-6); };

    struct Hit
    {
        double t;
        juce::int64 k;
    };

    std::array<Hit, 64> hits;
    size_t num = 0;
    for (auto k = std::max<juce::int64> (0, (juce::int64) std::floor (from * speed) - 1);
        k <= (juce::int64) std::ceil (to * speed) + 1; ++k)
    {
        if (! step (0, k).fires())
            continue;
        const double t = timeOf (0, k);
        if (t < 0 || t < from - eps || t >= to - 1e-9)
            continue;
        if (num < hits.size())
        {
            size_t i = num++;
            while (i > 0 && hits[i - 1].t > t)
            {
                hits[i] = hits[i - 1];
                --i;
            }
            hits[i] = { t, k };
        }
    }

    if (jump && (num == 0 || hits[0].t > from + 1e-6))
    {
        // depart au milieu d'une note : on la reprend (nappes, drones, arpeges) avec les reglages de son pas
        for (auto k = (juce::int64) std::floor (from * speed) + 1;
            k >= std::max<juce::int64> (0, (juce::int64) std::floor (from * speed) - kMaxSteps); --k)
        {
            const auto& s = step (0, k);
            const double t = timeOf (0, k);
            if (! s.on || t < 0 || t >= from || ! pass (0, k, 64))
                continue;
            if (steps && fired < maxSteps)
                steps[fired++] = { 0, (int) (inClip (0, k) % pat.length), t };
            begin (s, t, k);
            if (run.arp)
            {
                const double done = std::ceil ((from - t) / run.delta - 1e-9);
                run.count = (int) done;
                run.next = t + done * run.delta;
            }
            else if (run.delta < 1e8)
                run.on = false;
            else if (run.slideOff > from + 0.05 * unit)
            {
                run.next = from;
                run.end = from + 1e-9;
            }
            else
                run.on = false;
            break;
        }
    }

    size_t h = 0;
    for (;;)
    {
        const double tTrig = h < num ? hits[h].t : 1e18, tRun = run.on ? run.next : 1e18;
        if (offAt <= tTrig && offAt <= tRun)
        {
            if (offAt >= to - 1e-9)
                break;
            release (offset (offAt));
            continue;
        }
        if (tTrig <= tRun)
        {
            if (tTrig >= 1e17)
                break;
            const auto [t, k] = hits[h++];
            const auto& s = step (0, k);
            if (s.on && ! pass (0, k, 64))
                continue;
            if (steps && fired < maxSteps)
                steps[fired++] = { juce::jlimit (0, n - 1, offset (t)), (int) (inClip (0, k) % pat.length), t };
            if (s.on)
                begin (s, t, k);
            continue;
        }
        if (tRun >= to - 1e-9)
            break;
        if (tRun > run.end)
        {
            run.on = false;
            continue;
        }
        int index = 0;
        if (run.arp)
        {
            const int c = run.count, m = run.size;
            index = c % m;
            if (pat.arp.mode == 2)
                index = m - 1 - index;
            if (pat.arp.mode == 3 && m > 1)
            {
                index = c % (m * 2 - 2);
                index = index < m ? index : m * 2 - 2 - index;
            }
            if (pat.arp.mode == 4)
                index =
                    std::min (m - 1, (int) (unitHash ((juce::uint32) pat.seed + 77, inClip (0, run.k) * 1024 + c) * m));
        }
        const int note = run.notes[(size_t) index], at = offset (tRun), old = held;
        const bool legato = slideHold && held >= 0 && run.count == 0;
        if (! legato)
            release (at);
        emit (at, note, (float) run.vel / 127.0f, true, legato);
        if (legato && old != note)
            emit (at, old, 0, false, false);
        held = note;
        slideHold = run.slide && run.delta > 1e8;
        offAt = run.delta > 1e8
                    ? run.slideOff
                    : tRun + run.delta * (run.gate >= 1 ? 1 : run.gate) - (run.gate >= 0.98 ? 0.02 * run.delta : 0);
        ++run.count;
        run.next = tRun + run.delta;
    }
    if (numSteps)
        *numSteps = fired;
    return count;
}
} // namespace proteon
