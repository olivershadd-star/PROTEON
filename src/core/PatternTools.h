// PROTEON - ANKS Labs
// Les gestes de base sur un motif, partages par VARIER et GENERER.
#pragma once
#include "Variation.h"

namespace proteon::tools
{
int pick (juce::Random&, int from, int to);        // nombre au hasard, bornes comprises
std::vector<int> trigs (const Pattern&);           // les pas qui jouent
std::vector<int> gaps (const Pattern&);            // les pas vides
int anchorOf (const Pattern&);                     // le premier pas qui joue
Step nearby (const Pattern&, int step);            // une note neuve, copiee sur celle d'avant
void put (Pattern&, int step, Step);               // pose une note en gardant les locks deja la
void drop (Pattern&, int step);                    // vide un pas
void breathe (Pattern&, int range, juce::Random&); // frappe plus vivante

// Seme des locks. density : part des pas touches ; reach : ampleur ; lonely : seulement sur des pas sans note ;
// glide : les locks sans note glissent de l'un a l'autre.
void sprinkle (Pattern&, const std::vector<LockChoice>&, int params, float density, float reach, bool lonely,
    bool glide, juce::Random&);

template <class T>
void shuffle (std::vector<T>& v, juce::Random& r)
{
    for (int i = (int) v.size() - 1; i > 0; --i)
        std::swap (v[(size_t) i], v[(size_t) r.nextInt (i + 1)]);
}
} // namespace proteon::tools
