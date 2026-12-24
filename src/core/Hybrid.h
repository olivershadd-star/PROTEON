// PROTEON - ANKS Labs
// L'hybridation d'un tirage RANDOMIZER X avec les outils de MODULAR et des petits sous-racks RX.
// Tout est tire au sort dans des plages larges, note dans la fiche, et modifiable ensuite. Rien n'est juge.
#pragma once
#include "Project.h"

namespace proteon
{
struct HybridOptions
{
    float modules = 0.5f, racks = 0.25f, sources = 0.25f;
};

void hybridize (Project&, int track, const HybridOptions&, juce::uint32 seed);
void linkMacros (Construction&); // relie les 4 macros a des reglages presents ; a zero, elles ne changent rien
juce::StringArray rackNames ();
ModuleInst makeNamedRack (Project&, int index);
void initSource (Construction&, SourceKind); // charge des reglages de depart si la source n'a jamais servi
} // namespace proteon
