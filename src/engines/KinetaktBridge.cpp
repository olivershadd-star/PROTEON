// PROTEON - ANKS Labs
// Le seul fichier qui lit KINETAKT (la copie de MODULAR) : noms et valeurs du sequenceur, lecteur de reference.
#include <juce_audio_basics/juce_audio_basics.h>
#include "KinetaktBridge.h"

#include "KinetaktSequence.h" // MODULAR

namespace proteon
{
double speedFactor (int speed)
{
    return lab::trigSpeedFactor (speed);
}

double arpSteps (int speed)
{
    return lab::arpSpeedSteps (speed);
}

double lfoSteps (int cycle)
{
    return lab::trigLfoCycleSteps (cycle);
}

bool conditionCycle (int code, int& a, int& b)
{
    return lab::trigConditionCycle (code, a, b);
}

static_assert ((int) condCycles == (int) lab::TrigCondCycleFirst && (int) condNotNei == (int) lab::TrigCondNotNei
               && kMaxLocks == lab::TrigLocksPerStep);

template <class F>
static juce::StringArray namesOf (int n, F f)
{
    juce::StringArray a;
    for (int i = 0; i < n; ++i)
        a.add (U8 (std::string (f (i)).c_str()));
    return a;
}

juce::StringArray conditionNames()
{
    return namesOf (lab::trigConditionCount(), lab::trigConditionName);
}

juce::StringArray conditionHelp()
{
    return { U8 ("joue toujours"), U8 ("seulement quand FILL est enfoncé"), U8 ("sauf quand FILL est enfoncé"),
        U8 ("si le dernier pas à condition a joué"), U8 ("si le dernier pas à condition n'a pas joué"),
        U8 ("si le dernier pas à condition de la piste voisine a joué"),
        U8 ("si celui de la piste voisine n'a pas joué"), U8 ("au premier tour de la boucle"),
        U8 ("à tous les tours sauf le premier"), U8 ("2:4 = au 2e tour sur 4") };
}

juce::StringArray arpModes()
{
    return namesOf (lab::ArpModes, lab::arpModeName);
}

juce::StringArray arpSpeeds()
{
    return namesOf (lab::ArpSpeeds, lab::arpSpeedName);
}

juce::StringArray lfoWaves()
{
    return namesOf (lab::LfoWaves, lab::trigLfoWaveName);
}

juce::StringArray lfoCycles()
{
    return namesOf (lab::TrigLfoSpeeds, lab::trigLfoSpeedName);
}

juce::StringArray lfoModes()
{
    return namesOf (lab::LfoModes, lab::trigLfoModeName);
}

juce::StringArray speedNames()
{
    return namesOf (lab::TrigSpeeds, lab::trigSpeedName);
}

std::vector<std::pair<double, int>> kinetaktReference (const Pattern& p, double len16)
{
    constexpr int T = anks::kinetakt::synthTrack;
    auto project = std::make_unique<anks::kinetakt::Project>();
    auto player = std::make_unique<anks::kinetakt::Player>();
    project->enabled = true;
    auto& pat = project->patterns[0];
    pat.swing = p.swing;
    auto& tr = pat.tracks[(size_t) T];
    tr.length = (uint8_t) p.length;
    tr.speed = (uint8_t) p.speed;
    tr.arpMode = (uint8_t) p.arp.mode;
    tr.arpSpeed = (uint8_t) p.arp.speed;
    tr.arpOctaves = (uint8_t) p.arp.octaves;
    tr.arpGate = (uint8_t) p.arp.gate;
    for (size_t k = 0; k < 3; ++k)
        if (p.arp.notes[k] != kNoChord)
            tr.extra[(size_t) (lab::TrigNote2 + (int) k - lab::TrigExtraFirst)] =
                (int16_t) std::lround ((p.arp.notes[k] + 25) / 49.0 * 1000);
    for (size_t i = 0; i < p.steps.size(); ++i)
    {
        const auto& a = p.steps[i];
        auto& b = tr.steps[i];
        b.trig = a.on;
        b.note = (int8_t) a.note;
        b.velocity = (uint8_t) a.vel;
        b.length = (uint8_t) a.len;
        b.condition = (uint8_t) a.cond;
        b.micro = (int8_t) a.micro;
        b.retrig = (uint8_t) a.retrig;
    }
    std::vector<std::pair<double, int>> out;
    const double per = 120 / (15.0 * 48000);
    for (juce::int64 at = 0; at * per < len16; at += 256)
        player->process (*project, 256, 48000, 120, true, 48,
            [&] (const anks::kinetakt::Event& e)
            {
                if (e.kind == anks::kinetakt::Kind::On && e.track == T)
                    out.emplace_back ((double) (at + e.offset) * per, e.note);
            });
    return out;
}
} // namespace proteon
