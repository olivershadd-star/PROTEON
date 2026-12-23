// PROTEON - ANKS Labs
// Les donnees du projet : fiches, constructions, sequences, arrangement. Rien ici ne calcule de son.
#pragma once

#include "Catalog.h"
#include <array>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_graphics/juce_graphics.h>

namespace proteon
{
// ------------------------------------------------------------------ sequence (lue par le sequenceur Kinetakt de MODULAR)
struct Step
{
    bool on = false, slide = false;
    int note = 48, vel = 100, len = 1, gate = 100, prob = 100, cond = 0, micro = 0, retrig = 1;
    bool operator== (const Step&) const = default;
};

struct Pattern
{
    int length = 16;      // 1 a 64 pas
    int speed = 1;        // 2x, 1x, 1/2, 1/4, 1/8
    int swing = 50;       // 50 a 80
    int gate = 100;       // % applique a toutes les notes
    int prob = 100;       // % applique a toutes les notes
    std::array<Step, kMaxSteps> steps {};
    double lengthIn16() const;
};
juce::StringArray conditionNames();
double speedFactor (int speed);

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

struct Target { int block = -1, param = -1; bool operator== (const Target&) const = default; };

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
    double loopLen16 (int variant) const;   // duree du rendu, en doubles-croches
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
    std::array<AssetPtr, kVariants> assets;
    std::vector<std::pair<juce::uint32, AssetPtr>> transitions;   // cle = de | vers << 4 | longueur << 8
    juce::uint64 revision = nextRevision();                      // change a chaque edition : les rendus deviennent perimes
    std::array<juce::uint64, kVariants> patternRevision {};
    bool autoTrim = true;                                        // mise a niveau visible au premier rendu
    int variant = 0;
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

    juce::uint64 assetKey (int track, int variant, double sampleRate) const;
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
