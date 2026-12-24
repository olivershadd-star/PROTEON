// PROTEON - ANKS Labs
#pragma once
#include "../core/Pattern.h"

namespace proteon
{
// Pour les tests : les departs de notes joues par le lecteur KINETAKT d'origine (120 BPM)
std::vector<std::pair<double, int>> kinetaktReference (const Pattern&, double len16);
} // namespace proteon
