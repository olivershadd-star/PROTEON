// PROTEON - ANKS Labs
// Le motif et ses pas, selon les regles de KINETAKT 0.10.0 : notes, conditions, locks, LFO, arpege.
#pragma once
#include "Catalog.h"
#include <array>
#include <vector>

namespace proteon
{
struct Target
{
    int block = -1, param = -1;
    bool operator== (const Target&) const = default;
};

constexpr int kMaxLocks = 8; // par pas, comme KINETAKT
constexpr int kNoChord = 99; // note d'accord absente

// v : 0..1 sur toute la course du reglage
struct Lock
{
    Lock() {}

    Lock (Target x, float y) : t (x), v (y) {}

    Target t;
    float v = 0;
    bool operator== (const Lock&) const = default;
};

struct Step
{
    Step() {} // ecrit a dessein : sans lui, GCC 13 laisse a zero une partie des pas d'un motif neuf

    bool on = false, slide = false;
    int note = 48, vel = 100, len = 1, gate = 100, prob = 100, cond = 0, micro = 0, retrig = 1;
    int locks = 0;
    std::array<Lock, kMaxLocks> lock;

    int findLock (Target t) const
    {
        for (int i = 0; i < locks; ++i)
            if (lock[(size_t) i].t == t)
                return i;
        return -1;
    }

    bool setLock (Target t, float v); // faux si les 8 places sont prises
    void removeLock (Target t);

    void clearLocks()
    {
        lock = {};
        locks = 0;
    }

    bool fires() const { return on || locks > 0; }

    bool operator== (const Step&) const = default;
};

struct Lfo // un par motif ; duree du cycle en pas de la piste
{
    int wave = 0, cycle = 5, mode = 0, depth = 0; // depth : -100 a 100 % de la course
    Target dest;

    bool active() const { return dest.block >= 0 && depth != 0; }

    bool operator== (const Lfo&) const = default;
};

struct Arp // joue l'accord note par note : une seule voix
{
    int mode = 0, speed = 1, octaves = 1, gate = 50;
    bool hold = true; // jusqu'a la note suivante, sinon pendant la duree du pas
    std::array<int, 3> notes { kNoChord, kNoChord, kNoChord };
    bool operator== (const Arp&) const = default;
};

struct Pattern
{
    int length = 16; // 1 a 64 pas
    int speed = 1;   // 2x, 1x, 1/2, 1/4, 1/8
    int swing = 50;  // 50 a 80
    int gate = 100;  // % applique a toutes les notes
    int prob = 100;  // % applique a toutes les notes
    int seed = 1;    // le hasard du motif : le meme nombre redonne les memes coups de chance
    Lfo lfo;
    Arp arp;
    std::array<Step, kMaxSteps> steps;
    double lengthIn16() const;
    double baseLen16() const;               // le motif repete jusqu'a 4 mesures au moins
    bool hasChance() const;                 // au moins un pas dont le jeu depend du hasard
    bool uses (int condA, int condB) const; // au moins un pas avec l'une de ces conditions
    bool operator== (const Pattern&) const = default;
};

enum Condition
{
    condNone,
    condFill,
    condNotFill,
    condPre,
    condNotPre,
    condNei,
    condNotNei,
    condFirst,
    condNotFirst,
    condCycles
};

juce::StringArray conditionNames();
juce::StringArray conditionHelp();
bool conditionCycle (int code, int& a, int& b);
double speedFactor (int speed);
double arpSteps (int speed);
double lfoSteps (int cycle);
juce::StringArray arpModes(), arpSpeeds(), lfoWaves(), lfoCycles(), lfoModes(), speedNames();

// Une piste voisine, telle que la condition NEI l'entend : son motif et la duree exacte de sa boucle calculee
struct Neighbour
{
    Pattern pattern;
    double clip16 = 64;
};

using Neighbours = std::vector<Neighbour>;

// LE calcul de la duree d'une boucle, le seul du programme : assez de tours pour entendre les conditions,
// le hasard, le LFO et la piste voisine. base : duree du motif et de son harmonie.
double clipLength (const Pattern&, double base, const Neighbours* above = nullptr);
} // namespace proteon
