// PROTEON - ANKS Labs
// Les blocs reglables d'une construction, vus de la meme facon quelle que soit leur origine.
#pragma once
#include "Project.h"

namespace proteon
{
// Tous les blocs reglables d'une construction, dans l'ordre du signal
struct BlockView
{
    int id = 0;
    String title, type;
    Origin origin = Origin::Proteon;
    std::vector<ParamInfo> params;
    std::vector<int> face; // les 8 commandes principales
    bool isSource = false, on = true, isRack = false;
    int parent = 0; // sous-rack contenant ce bloc
};

std::vector<BlockView> blocksOf (const Construction&, bool openRacks = true);
float getParam (const Construction&, Target, int variant);
void setParam (Construction&, Target, float value, int variant);
const ParamInfo* paramInfo (const std::vector<BlockView>&, Target);
bool lockable (const ParamInfo&, Target); // ce reglage peut changer pas par pas

ModuleInst makeInst (Project&, const String& type);
ModuleInst makeRack (Project&, const juce::StringArray& types, const String& name);

} // namespace proteon
