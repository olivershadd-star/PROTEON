// La table de mixage : filtres, limiteur, niveau de depart.
#include "Outils.h"

namespace
{
constexpr double kRate = 48000;
using Sound = std::vector<float>;

Sound sine (double hz, int n, float level)
{
    Sound x ((size_t) n);
    for (int i = 0; i < n; ++i)
        x[(size_t) i] = level * (float) std::sin (i * hz * juce::MathConstants<double>::twoPi / kRate);
    return x;
}

// niveau de la deuxieme moitie, en dB
double level (const Sound& x)
{
    double sum = 0;
    for (size_t i = x.size() / 2; i < x.size(); ++i)
        sum += x[i] * x[i];
    return 10 * std::log10 (sum / (double) (x.size() / 2) + 1e-20);
}

float steepest (const Sound& x, size_t from)
{
    float m = 0;
    for (size_t i = std::max<size_t> (from, 2); i < x.size(); ++i)
        m = std::max (m, std::abs (x[i] - 2 * x[i - 1] + x[i - 2]));
    return m;
}

void testTone()
{
    auto gainAt = [] (double hz, const Tone& t)
    {
        ToneFilter f;
        f.prepare (kRate);
        auto l = sine (hz, 48000, 0.25f), r = l;
        const double before = level (l);
        for (int i = 0; i < 48000; i += 128)
            f.process (&l[(size_t) i], &r[(size_t) i], std::min (128, 48000 - i), t);
        CHECK (l == r, "les deux cotes different");
        return level (l) - before;
    };
    auto near = [&] (double hz, const Tone& t, double want, double slack, const char* what)
    {
        const double got = gainAt (hz, t);
        CHECK (std::abs (got - want) < slack, what << " a " << hz << " Hz : " << got << " dB au lieu de " << want);
    };
    Tone t;
    t.lowCut = 200;
    near (100, t, -24, 1.5, "coupe-bas");
    near (200, t, -3, 0.5, "coupe-bas");
    near (2000, t, 0, 0.1, "coupe-bas");
    t = {};
    t.highCut = 2000;
    near (4000, t, -24, 2, "coupe-haut");
    near (200, t, 0, 0.1, "coupe-haut");
    t = {};
    t.low = -12;
    t.high = 6;
    near (30, t, -12, 1, "graves");
    near (16000, t, 6, 1, "aigus");
    t = {};
    t.mid = 9;
    near (1100, t, 9, 0.3, "medium");
    near (40, t, 0, 0.3, "medium");

    // a plat : le son n'est pas touche du tout
    ToneFilter f;
    f.prepare (kRate);
    const auto x = sine (90, 4800, 0.7f);
    auto l = x, r = x;
    f.process (l.data(), r.data(), 4800, {});
    CHECK (l == x && r == x, "a plat, la tranche change le son");

    // tourner les potards a fond pendant une note grave : pas de clic
    auto y = sine (60, 96000, 0.5f), z = y;
    const float calm = steepest (y, 0);
    f.prepare (kRate);
    for (int i = 0; i < 96000; i += 128)
    {
        Tone moving;
        const int part = i / 12000;
        if (part % 2 == 1)
            moving = { 400, 3000, 12, -12, 12 };
        f.process (&y[(size_t) i], &z[(size_t) i], std::min (128, 96000 - i), moving);
    }
    CHECK (steepest (y, 0) < 0.004f, "clic dans les filtres " << steepest (y, 0) << " " << calm);
}

void testLimiter()
{
    juce::Random r (3);
    for (bool loud : { false, true })
        for (float ceiling : { -1.0f, -6.0f })
        {
            // coups secs, notes trop fortes et silences
            Sound l (96000), q (96000);
            for (size_t i = 0; i < l.size(); ++i)
            {
                const float hit = i % 7000 < 90 ? 6.0f : (i % 24000 < 9000 ? 1.6f : 0.1f);
                l[i] = hit * (float) std::sin ((double) i * 0.05) + 0.05f * (r.nextFloat() - 0.5f);
                q[i] = hit * (r.nextFloat() - 0.5f);
            }
            Limiter lim;
            lim.prepare (kRate);
            lim.process (l.data(), q.data(), 9600, { true, loud, ceiling, 0 }); // le plafond est en place
            float top = 0;
            for (size_t i = 9600; i < l.size(); i += 128)
            {
                const int n = (int) std::min<size_t> (128, l.size() - i);
                lim.process (&l[i], &q[i], n, { true, loud, ceiling, 6 });
                for (size_t k = i; k < i + (size_t) n; ++k)
                    top = std::max ({ top, std::abs (l[k]), std::abs (q[k]) });
            }
            const float limit = juce::Decibels::decibelsToGain (ceiling);
            CHECK (top <= limit * 1.0002f, "le limiteur depasse " << top << " / " << limit);
            CHECK (top > limit * 0.9f, "le limiteur ecrase trop " << top << " / " << limit);
            CHECK (lim.reductionDb() > 0, "la reduction n'est pas montree");
        }
    // sous le plafond, le son ressort identique, juste retarde
    Limiter lim;
    lim.prepare (kRate);
    const auto x = sine (110, 24000, 0.8f);
    auto l = x, q = x;
    lim.process (l.data(), q.data(), 24000, {});
    bool same = true;
    for (size_t i = (size_t) lim.latency(); i < l.size(); ++i)
        same &= std::abs (l[i] - x[i - (size_t) lim.latency()]) < 1e-6f;
    CHECK (same, "le limiteur touche un son qui passe");
}

void testAutoLevel()
{
    CHECK (std::abs (autoLevel ("PERC", -40, -3) + 9) < 0.01, "un son court est remonte malgre ses coups");
    CHECK (std::abs (autoLevel ("DRONE", -13, -8) + 10) < 0.01, "un son tenu suit son volume moyen");
}
} // namespace

void testConsole()
{
    testTone();
    testLimiter();
    testAutoLevel();
    std::cout << "Table de mixage : filtres, limiteur et niveaux verifies" << std::endl;
}
