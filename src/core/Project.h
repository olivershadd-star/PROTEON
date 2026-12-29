// PROTEON - ANKS Labs
// Les donnees du projet : fiches, constructions, sequences, arrangement. Rien ici ne calcule de son.
#pragma once

#include "Motion.h"
#include <array>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_graphics/juce_graphics.h>

namespace proteon
{
// ------------------------------------------------------------------ construction
struct ModuleInst
{
    int id = 0;  // identifiant stable : reordonner ne deplace pas les cibles des macros
    String type; // "modular.x", "rx.X" ou "rack" (sous-rack ouvrable)
    String name;
    std::vector<float> p;
    bool on = true;
    std::vector<ModuleInst> kids;          // contenu du sous-rack
    std::vector<std::pair<int, int>> face; // sous-rack : 8 commandes (brique, reglage)
};

struct RxPatch; // construction RANDOMIZER X resolue (voir RxBridge.h)

struct RxPatchPtr // copie profonde
{
    std::shared_ptr<RxPatch> p;
    RxPatchPtr() = default;
    RxPatchPtr (const RxPatchPtr&);
    RxPatchPtr& operator= (const RxPatchPtr&);
    RxPatchPtr (RxPatchPtr&&) = default;
    RxPatchPtr& operator= (RxPatchPtr&&) = default;

    explicit operator bool() const { return p != nullptr; }
};

enum class SourceKind
{
    Rx,
    Oscillators,
    Zcr,
    Wave
};
constexpr int kOscBlock = 900, kZcrBlock = 901, kWaveBlock = 902, kOutBlock = 903, kMacroBlock = 904, kRxBlock = 1000,
              kFirstInst = 2000;

struct Lane // automation dessinee sur la duree de la boucle, 0..1 = toute la plage du reglage
{
    Target target;
    std::vector<juce::Point<float>> points;
    float at (float x) const;
};

struct Sheet // la fiche de recherche : d'ou vient ce son
{
    String style, styleName, variante, surprise, description;
    float ouverture = 0;
    juce::uint32 seed = 0, trackSeed = 0;
    juce::StringArray notes; // adaptations signalees, jamais silencieuses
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
    std::array<Macro, kMacros> macros;
    std::vector<Lane> lanes;
    float trimDb = 0;
    std::vector<int> transpose; // progression harmonique : demi-tons par mesure (vide = aucune)
    int harmonyBars = 0;        // duree de la progression suivie par le son
    bool driven = true;         // le sequenceur commun joue les notes (sinon : son tenu par le module d'origine)
    int tune = 0;               // transposition des notes jouees, en demi-tons
    Life life;

    ModuleInst* find (int id);
    const ModuleInst* find (int id) const;
    // duree du motif et de son harmonie, en doubles-croches (base des automations)
    double loopLen16 (int variant) const;

    // duree de la boucle calculee : conditions, hasard, puis mouvements des macros et Vie
    double clipLen16 (int variant, const Neighbours* above = nullptr) const;
};

juce::uint64 nextRevision(); // toujours croissant, jamais reutilise (meme apres une annulation)

struct Block
{
    int from = 0, len = 4, slot = 0;
    bool transition = false;
};

// Les filtres d'une tranche de la table de mixage
struct Tone
{
    static constexpr float kLowest = 20, kHighest = 20000; // a ces valeurs, la coupe est retiree
    float lowCut = kLowest, highCut = kHighest;            // Hz
    float low = 0, mid = 0, high = 0;                      // dB

    bool cutsLow() const { return lowCut > kLowest * 1.02f; }

    bool cutsHigh() const { return highCut < kHighest * 0.98f; }

    bool operator== (const Tone&) const = default;
};

struct Track
{
    std::unique_ptr<Construction> c;
    String name;
    float gainDb = 0, pan = 0, sendA = 0, sendB = 0;
    Tone tone;
    bool mute = false, solo = false, locked = false;
    std::vector<Block> blocks;
    std::array<AssetPtr, kVariants> assets, fills;              // fills : la meme boucle avec FILL enfonce
    std::vector<std::pair<juce::uint32, AssetPtr>> transitions; // cle = de | vers << 4 | longueur << 8
    juce::uint64 revision = nextRevision(); // change a chaque edition : les rendus deviennent perimes
    std::array<juce::uint64, kVariants> patternRevision = []
    {
        std::array<juce::uint64, kVariants> a;
        for (auto& x : a)
            x = nextRevision();
        return a;
    }();
    bool autoTrim = true; // mise a niveau visible au premier rendu
    int variant = 0;
    int kept = 0;  // variantes verrouillees (un bit chacune) : VARIER n'y touche pas
    int part = -1; // partie correspondante dans le morceau RX

    Track() = default;
    Track (const Track&);
    Track& operator= (const Track&);
    Track (Track&&) = default;
    Track& operator= (Track&&) = default;
};

struct Section
{
    int from = 0, len = 8;
    String name;
};

struct BusState
{
    String type;
    std::vector<float> p;
    float db = -3;
    Tone tone;
};
struct RxSong; // morceau RANDOMIZER X complet, garde pour refaire ou ajouter une piste

struct RackLink
{
    int from = 0, to = 0, kind = 0;
    float amount = 0.6f;
};

constexpr float kMasterDb = 0; // volume general de depart

struct Project
{
    String name { "Sans titre" }, styleId { "TECHNO_CARREE" };
    double bpm = 128;
    int root = 0, scale = 0;
    int length = 64; // en mesures
    std::vector<Section> sections;
    std::vector<std::pair<float, float>> movement; // (mesure, valeur 0..2)
    std::array<Track, kTracks> tracks;
    std::array<BusState, 2> buses;
    std::vector<RackLink> links;
    float masterDb = kMasterDb;
    Tone masterTone;
    float glue = 0; // compresseur du mix entier, 0 = retire
    bool limiter = true, limiterLoud = false;
    float ceilingDb = -1, pushDb = 0;
    int nextId = kFirstInst;
    std::shared_ptr<const RxSong> song;

    juce::uint64 assetKey (int track, int variant, double sampleRate, bool fill = false) const;
    Neighbours above (int track, int variant) const; // pistes voisines ecoutees par NEI, de proche en proche
    std::vector<int> aboveTracks (int track, int variant) const;
    bool usesFill (int track, int variant) const;

    void touch (int track) { tracks[(size_t) track].revision = nextRevision(); }

    void touchPattern (int track, int variant)
    {
        tracks[(size_t) track].patternRevision[(size_t) variant] = nextRevision();
    }

    // un son entier (voix, modules, motifs, macros) pour la bibliotheque
    static juce::var soundToVar (const Construction&, const String& name);
    static std::unique_ptr<Construction> soundFromVar (const juce::var&, String& name, String& error);

    bool transitionAt (int track, int blockIndex, int& fromVariant) const;
    int blockAt (int track, int bar) const;

    juce::var toVar() const;
    bool fromVar (const juce::var&, String& error);
};

inline const char* const kVariantNames = "ABCDEFGH";
String roleName (const String& role);
} // namespace proteon
