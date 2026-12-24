// Ce que tous les tests partagent.
#include "Outils.h"

RenderRequest request (const Project& p, int t, int v)
{
    RenderRequest q;
    q.c = std::make_unique<Construction> (*p.tracks[(size_t) t].c);
    q.context = contextOf (p, t);
    q.track = t;
    q.variant = v;
    q.bpm = p.bpm;
    return q;
}

float listen (Lab& lab, double seconds, std::vector<float>* keep, bool realtime)
{
    float l[256], r[256];
    double sum = 0;
    int n = 0;
    for (int k = 0; k < seconds * 48000 / 256; ++k)
    {
        lab.core.process (l, r, 256);
        for (int i = 0; i < 256; ++i)
        {
            sum += l[i] * l[i];
            ++n;
            if (keep)
                keep->push_back (l[i]);
            if (! std::isfinite (l[i]))
            {
                ++failures;
                return -999;
            }
        }
        if (k % 6 == 0)
        {
            lab.forceTick();
            if (realtime)
                juce::Thread::sleep (2);
        }
    }
    return (float) (10 * std::log10 (sum / n + 1e-12));
}

bool settle (Lab& lab, int ms)
{
    const auto t0 = juce::Time::getMillisecondCounter();
    float l[256], r[256];
    while (juce::Time::getMillisecondCounter() - t0 < (juce::uint32) ms)
    {
        lab.forceTick();
        lab.core.process (l, r, 256);
        if (lab.allReady())
            return true;
        juce::Thread::sleep (2);
    }
    return false;
}
