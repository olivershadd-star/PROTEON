// PROTEON - ANKS Labs
// VARIER fabrique B a H depuis un motif aime ; GENERER reprend le menu de KINETAKT. Rien ici ne calcule de son.
#pragma once
#include "Project.h"
namespace proteon
{
struct LockChoice { Target t; float norm = 0.5f; };                 // reglage verrouillable et sa valeur de fond
std::vector<LockChoice> lockChoices (const Construction&, int variant);   // reglages de timbre a faire bouger, jamais les volumes

// numero de recette 1 a 7 (B a H) ; amount de 0 (leger) a 1 (mechant)
Pattern vary (const Pattern& source, int recipe, float amount, const std::vector<LockChoice>&, bool held, juce::Random&);
const char* recipeName (int recipe);
bool isFoundation (const Project&, const Construction&);            // kick techno : le socle, jamais touche

struct GenItem { int id = 0; const char* name = ""; };              // id 0 = separateur
const std::vector<GenItem>& generators();
String generate (Pattern&, int id, const LockChoice* lock, juce::Random&);   // renvoie le message a montrer
} // namespace proteon
