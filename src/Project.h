// PROTEON - ANKS Labs
// Les donnees du projet : fiches, constructions, sequences, arrangement. Rien ici ne calcule de son.
#pragma once

#include "Catalog.h"
#include <array>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_graphics/juce_graphics.h>

namespace proteon
{
// ------------------------------------------------------------------ sequence (regles de KINETAKT 0.10.0)
struct Target { int block = -1, param = -1; bool operator== (const Target&) const = default; };

constexpr int kMaxLocks = 8;      // par pas, comme KINETAKT
constexpr int kNoChord = 99;      // note d'accord absente
struct Lock { Lock() {} Lock (Target x, float y) : t (x), v (y) {} Target t; float v = 0; bool operator== (const Lock&) const = default; };   // v : 0..1 sur toute la course du reglage

struct Step
{
    Step() {}                 // ecrit a dessein : sans lui, GCC 13 laisse a zero une partie des pas d'un motif neuf
    bool on = false, slide = false;
    int note = 48, vel = 100, len = 1, gate = 100, prob = 100, cond = 0, micro = 0, retrig = 1;
    int locks = 0;
    std::array<Lock, kMaxLocks> lock;
    int findLock (Target t) const { for (int i = 0; i < locks; ++i) if (lock[(size_t) i].t == t) return i; return -1; }
    bool setLock (Target t, float v);        // faux si les 8 places sont prises
    void removeLock (Target t);
    void clearLocks() { lock = {}; locks = 0; }
    bool fires() const { return on || locks > 0; }
    bool operator== (const Step&) const = default;
};

struct Lfo                                    // un par motif ; duree du cycle en pas de la piste
{
    int wave = 0, cycle = 5, mode = 0, depth = 0;   // depth : -100 a 100 % de la course
    Target dest;
    bool active() const { return dest.block >= 0 && depth != 0; }
    bool operator== (const Lfo&) const = default;
};
struct Arp                                    // joue l'accord note par note : une seule voix
{
    int mode = 0, speed = 1, octaves = 1, gate = 50;
    bool hold = true;                         // jusqu'a la note suivante, sinon pendant la duree du pas
    std::array<int, 3> notes { kNoChord, kNoChord, kNoChord };
    bool operator== (const Arp&) const = default;
};

struct Pattern
{
    int length = 16;      // 1 a 64 pas
    int speed = 1;        // 2x, 1x, 1/2, 1/4, 1/8
    int swing = 50;       // 50 a 80
    int gate = 100;       // % applique a toutes les notes
    int prob = 100;       // % applique a toutes les notes
    int seed = 1;         // le hasard du motif : le meme nombre redonne les memes coups de chance
    Lfo lfo;
    Arp arp;
    std::array<Step, kMaxSteps> steps;
    double lengthIn16() const;
    bool hasChance() const;                   // au moins un pas dont le jeu depend du hasard
    bool uses (int condA, int condB) const;   // au moins un pas avec l'une de ces conditions
    bool operator== (const Pattern&) const = default;
};
enum Condition { condNone, condFill, condNotFill, condPre, condNotPre, condNei, condNotNei, condFirst, condNotFirst, condCycles };
juce::StringArray conditionNames();
juce::StringArray conditionHelp();
bool conditionCycle (int code, int& a, int& b);
double speedFactor (int speed);
double arpSteps (int speed);
double lfoSteps (int cycle);
juce::StringArray arpModes(), arpSpeeds(), lfoWaves(), lfoCycles(), lfoModes(), speedNames();
// Duree d'une boucle calculee : assez de tours pour entendre les conditions, le hasard, le LFO et la piste voisine
double clipLength (const Pattern&, double base, const std::vector<Pattern>* above);

// ------------------------------------------------------------------ construction
struct ModuleInst
{
    int id = 0;                       // identifiant stable : reordonner ne deplace pas les cibles des macros
    String type;                      // "modular.x", "rx.X" ou "rack" (sous-rack ouvrable)
    String name;
    std::vector<float> p;
    bool on = true;
    std::vector<ModuleInst> kids;     // contenu du sous-rack
    std::vector<std::pair<int, int>> face; // sous-rack : 8 commandes (brique, reglage)
};

struct RxPatch;                       // construction RANDOMIZER X resolue (voir RxBridge.h)
struct RxPatchPtr                     // copie profonde
{
    std::shared_ptr<RxPatch> p;
    RxPatchPtr() = default;
    RxPatchPtr (const RxPatchPtr&);
    RxPatchPtr& operator= (const RxPatchPtr&);
    RxPatchPtr (RxPatchPtr&&) = default;
    RxPatchPtr& operator= (RxPatchPtr&&) = default;
    explicit operator bool() const { return p != nullptr; }
};

enum class SourceKind { Rx, Oscillators, Zcr, Wave };
constexpr int kOscBlock = 900, kZcrBlock = 901, kWaveBlock = 902, kOutBlock = 903, kMacroBlock = 904, kRxBlock = 1000, kFirstInst = 2000;

struct Lane                           // automation dessinee sur la duree de la boucle, 0..1 = toute la plage du reglage
{
    Target target;
    std::vector<juce::Point<float>> points;
    float at (float x) const;
};

struct MacroTarget { Target t; float lo = 0, hi = 1; };
struct Macro { String name; float value = 0; std::vector<MacroTarget> targets; };

struct Sheet                          // la fiche de recherche : d'ou vient ce son
{
    String style, styleName, variante, surprise, description;
    float ouverture = 0;
    juce::uint32 seed = 0, trackSeed = 0;
    juce::StringArray notes;          // adaptations signalees, jamais silencieuses
};

struct AudioAsset
{
    juce::AudioBuffer<float> audio;
    double rate = 48000, bpm = 120, len16 = 16;
    float rmsDb = -120, peakDb = -120;
    double renderSeconds = 0;
    juce::uint64 key = 0;
};
using AssetPtr = std::shared_ptr<const AudioAsset>;

struct Construction
{
    String role = "PERC";
    Sheet sheet;
    SourceKind source = SourceKind::Oscillators;
    RxPatchPtr rx;
    std::vector<float> osc, zcr, wave;
    String waveFile;
    std::shared_ptr<juce::AudioBuffer<float>> waveAudio;
    double waveRate = 48000;
    std::vector<ModuleInst> chain;
    std::array<Pattern, kVariants> patterns;
    std::array<Macro, 4> macros;
    std::vector<Lane> lanes;
    float trimDb = 0;
    std::vector<int> transpose;       // progression harmonique : demi-tons par mesure (vide = aucune)
    int harmonyBars = 0;              // duree de la progression suivie par le son
    bool driven = true;               // le sequenceur commun joue les notes (sinon : son tenu par le module d'origine)

    ModuleInst* find (int id);
    const ModuleInst* find (int id) const;
    double loopLen16 (int variant) const;   // duree du motif et de son harmonie, en doubles-croches (base des automations)
    double clipLen16 (int variant, const std::vector<Pattern>* above = nullptr) const { return clipLength (patterns[(size_t) variant], loopLen16 (variant), above); }
};

juce::uint64 nextRevision();       // toujours croissant, jamais reutilise (meme apres une annulation)

struct Block { int from = 0, len = 4, slot = 0; bool transition = false; };

struct Track
{
    std::unique_ptr<Construction> c;
    String name;
    float gainDb = 0, pan = 0, sendA = 0, sendB = 0;
    bool mute = false, solo = false, locked = false;
    std::vector<Block> blocks;
    std::array<AssetPtr, kVariants> assets, fills;                // fills : la meme boucle avec FILL enfonce
    std::vector<std::pair<juce::uint32, AssetPtr>> transitions;   // cle = de | vers << 4 | longueur << 8
    juce::uint64 revision = nextRevision();                      // change a chaque edition : les rendus deviennent perimes
    std::array<juce::uint64, kVariants> patternRevision = [] { std::array<juce::uint64, kVariants> a; for (auto& x : a) x = nextRevision(); return a; }();
    bool autoTrim = true;                                        // mise a niveau visible au premier rendu
    int variant = 0;
    int kept = 0;                                                // variantes verrouillees (un bit chacune) : VARIER n'y touche pas
    int part = -1;                                               // partie correspondante dans le morceau RX

    Track() = default;
    Track (const Track&);
    Track& operator= (const Track&);
    Track (Track&&) = default;
    Track& operator= (Track&&) = default;
};

struct Section { int from = 0, len = 8; String name; };
struct BusState { String type; std::vector<float> p; float db = -3; };
struct RxSong;                        // morceau RANDOMIZER X complet, garde pour refaire ou ajouter une piste
struct RackLink { int from = 0, to = 0, kind = 0; float amount = 0.6f; };

struct Project
{
    String name { "Sans titre" }, styleId { "TECHNO_CARREE" };
    double bpm = 128;
    int root = 0, scale = 0;
    int length = 64;                                  // en mesures
    std::vector<Section> sections;
    std::vector<std::pair<float, float>> movement;    // (mesure, valeur 0..2)
    std::array<Track, kTracks> tracks;
    std::array<BusState, 2> buses;
    std::vector<RackLink> links;
    float masterDb = -4;                              // reserve avant le limiteur
    bool limiter = true;
    int nextId = kFirstInst;
    std::shared_ptr<const RxSong> song;

    juce::uint64 assetKey (int track, int variant, double sampleRate, bool fill = false) const;
    std::vector<Pattern> above (int track, int variant) const;     // pistes voisines ecoutees par NEI, de proche en proche
    std::vector<int> aboveTracks (int track, int variant) const;
    bool usesFill (int track, int variant) const;
    void touch (int track) { tracks[(size_t) track].revision = nextRevision(); }
    void touchPattern (int track, int variant) { tracks[(size_t) track].patternRevision[(size_t) variant] = nextRevision(); }
    bool transitionAt (int track, int blockIndex, int& fromVariant) const;
    int blockAt (int track, int bar) const;

    juce::var toVar() const;
    bool fromVar (const juce::var&, String& error);
};

inline const char* const kVariantNames = "ABCDEFGH";
String roleName (const String& role);
} // namespace proteon
