// Ce que tous les tests partagent.
#pragma once
#include "../src/ui/Editor.h"
#include <iostream>
#include <set>
#include <thread>
using namespace proteon;

extern int failures;
#define CHECK(x, msg)                                                                                                  \
    do                                                                                                                 \
    {                                                                                                                  \
        if (! (x))                                                                                                     \
        {                                                                                                              \
            ++failures;                                                                                                \
            std::cout << "ECHEC : " << msg << std::endl;                                                               \
        }                                                                                                              \
    } while (0)

RenderRequest request (const Project&, int track, int variant);
float listen (Lab&, double seconds, std::vector<float>* keep = nullptr,
    bool realtime = false);          // fait tourner la lecture, renvoie le niveau
bool settle (Lab&, int ms = 120000); // attend que tout soit calcule
void fingerprint (const juce::File& folder);

// un fichier par sujet
void testCatalog();
void testSequence();
void testKinetakt();
void testNeighbour();
void testLocks();
void testSave();
void testDirt();
void testVary (int seeds);
void testDraws (int seeds);
void testLab();
void testMouse();
void testModuleMenu();
void testConsole();
void testMotion();
void fuzz (int steps);
void screenshots (const juce::File& folder);
