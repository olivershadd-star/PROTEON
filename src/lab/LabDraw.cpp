// PROTEON - ANKS Labs
// La recherche : tirer un morceau, une piste, une structure.
#include "Lab.h"

namespace proteon
{
void Lab::replaced ()
{
    latched = false;
    core.recording = false;
    stopLive();
    requested.fill (0);
    if (busy)
        cancel = true;
    if (! project.tracks[(size_t) selected].c)
        for (int t = 0; t < kTracks; ++t)
            if (project.tracks[(size_t) t].c)
            {
                selected = t;
                break;
            }
    syncMix();
    publishBuses();
    publishPlan();
    sendChangeMessage();
}

void Lab::random ()
{
    remember ("tirage");
    draw.seed = (juce::uint32) juce::Random::getSystemRandom().nextInt (0x7ffffffe) + 1;
    drawSong (project, draw);
    for (int t = 0; t < kTracks; ++t)
    {
        if (project.tracks[(size_t) t].locked)
            continue;
        hybridize (project, t, hybrid, draw.seed);
        if (auto& c = project.tracks[(size_t) t].c)
            linkMacros (*c);
        core.wanted[(size_t) t] = project.tracks[(size_t) t].c ? 0 : -1;
    }
    core.bpm = project.bpm;
    replaced();
    if (! core.playing)
        play (true); // chaque son entre des qu'il est pret
}

void Lab::redrawSelected ()
{
    if (! track().c)
        return;
    remember ("piste");
    auto o = draw;
    o.styleId = project.styleId;
    o.seed = (juce::uint32) juce::Random::getSystemRandom().nextInt (0x7ffffffe) + 1;
    if (! redrawTrack (project, selected, o))
    {
        say (U8 ("Cette piste a été construite à la main : pas de recette à retirer."));
        return;
    }
    hybridize (project, selected, hybrid, o.seed);
    linkMacros (*track().c);
    if (core.wanted[(size_t) selected] < 0)
        core.wanted[(size_t) selected] = variant();
    replaced();
}

void Lab::addTrack (const String& role)
{
    remember ("ajout");
    auto o = draw;
    if (project.song)
        o.styleId = project.styleId;
    else
        project.styleId = o.styleId;
    o.seed = (juce::uint32) juce::Random::getSystemRandom().nextInt (0x7ffffffe) + 1;
    const int t = addRole (project, role, o);
    if (t < 0)
    {
        say (U8 ("Les 16 pistes sont prises."));
        return;
    }
    hybridize (project, t, hybrid, o.seed);
    linkMacros (*project.tracks[(size_t) t].c);
    selected = t;
    core.wanted[(size_t) t] = 0;
    core.bpm = project.bpm;
    replaced();
}

void Lab::addManual ()
{
    int t = 0;
    while (t < kTracks && project.tracks[(size_t) t].c)
        ++t;
    if (t >= kTracks)
    {
        say (U8 ("Les 16 pistes sont prises."));
        return;
    }
    remember ("ajout");
    Track n;
    n.c = std::make_unique<Construction>();
    auto& c = *n.c;
    c.role = "LEAD";
    n.name = "MANUEL";
    initSource (c, SourceKind::Oscillators);
    for (auto& p : c.patterns)
        for (int i : { 0, 3, 6, 10 })
        {
            p.steps[(size_t) i].on = true;
            p.steps[(size_t) i].note = 36 + project.root + (i == 6 ? 7 : 0);
        }
    static const char* const names[4] = { "MACRO 1", "MACRO 2", "MACRO 3", "MACRO 4" };
    for (size_t i = 0; i < 4; ++i)
        c.macros[i].name = names[i];
    project.tracks[(size_t) t] = std::move (n);
    selected = t;
    core.wanted[(size_t) t] = 0;
    replaced();
}

void Lab::removeTrack (int t)
{
    if (! project.tracks[(size_t) t].c)
        return;
    remember ("retrait");
    project.tracks[(size_t) t] = Track();
    core.wanted[(size_t) t] = -1;
    replaced();
}

void Lab::badDraw ()
{
    if (! project.song)
    {
        say (U8 ("Rien à signaler : fais d'abord un tirage."));
        return;
    }
    reportBadDraw (project);
    say (U8 ("Noté : ce mélange sortira moins souvent."));
}

void Lab::structure ()
{
    remember ("structure");
    structureAuto (project, (juce::uint32) juce::Random::getSystemRandom().nextInt (0x7ffffffe) + 1);
    publishPlan();
    sendChangeMessage();
}
} // namespace proteon
