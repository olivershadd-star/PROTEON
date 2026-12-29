// PROTEON - ANKS Labs
// Le moteur de lecture : une horloge, les clips deja calcules, la seule construction en direct, la console.
#pragma once
#include "Console.h"
#include "Render.h"
#include <atomic>

namespace proteon
{
// Passage d'un objet du fil de l'interface au fil audio, sans verrou ni allocation du cote audio.
template <typename T>
class Handoff
{
public:
    ~Handoff()
    {
        delete pending.exchange (nullptr);
        delete active;
        collect();
    }

    void publish (T* fresh) { delete pending.exchange (fresh); } // interface

    void collect()
    {
        T* x = nullptr;
        while (pop (x))
            delete x;
    } // interface

    T* current() const { return active; } // audio

    bool poll() // audio : vrai si un nouvel objet est arrive
    {
        if (pending.load (std::memory_order_acquire) == nullptr || full())
            return false;
        T* fresh = pending.exchange (nullptr, std::memory_order_acq_rel);
        if (! fresh)
            return false;
        if (active)
            push (active);
        active = fresh;
        return true;
    }

    void drop()
    {
        if (active && ! full())
        {
            push (active);
            active = nullptr;
        }
    } // audio
private:
    bool full() const { return (w.load() + 1) % N == r.load(); }

    void push (T* x)
    {
        bin[(size_t) w.load()] = x;
        w.store ((w.load() + 1) % N, std::memory_order_release);
    }

    bool pop (T*& x)
    {
        if (r.load() == w.load (std::memory_order_acquire))
            return false;
        x = bin[(size_t) r.load()];
        r.store ((r.load() + 1) % N);
        return true;
    }

    static constexpr int N = 32;
    std::array<T*, N> bin {};
    std::atomic<int> w { 0 }, r { 0 };
    std::atomic<T*> pending { nullptr };
    T* active = nullptr;
};

struct PlayPlan // tout ce que le fil audio lit du projet
{
    std::array<std::array<AssetPtr, kVariants>, kTracks> clips, fills;

    struct Transition
    {
        int bar = 0, len = 0;
        AssetPtr asset;
    };

    std::array<std::vector<Transition>, kTracks> transitions;
    std::array<std::vector<juce::int8>, kTracks> bars; // variante par mesure, -1 = silence
    int length = 64;
    juce::uint64 serial = 0;
};

struct BusSet
{
    std::array<std::unique_ptr<AudioModule>, 2> fx;
};

struct Preview // un son de la bibliotheque, joue tel quel
{
    std::shared_ptr<const juce::AudioBuffer<float>> audio;
    double rate = 48000;
    float gain = 1;
};

class AudioCore
{
public:
    void prepare (double sr);
    void process (float* l, float* r, int n);     // fil audio
    void keyboard (int note, float vel, bool on); // fil audio (MIDI)

    // ---- commandes de l'interface
    std::atomic<bool> playing { false }, arrangement { false }, metronome { false };
    std::atomic<bool> fill { false }, recording { false }; // FILL enfonce ; LIVE REC arme
    std::atomic<double> bpm { 128 }, masterGain { 1 };
    std::atomic<bool> limiter { true }, limiterLoud { false };
    std::atomic<float> ceilingDb { -1 }, pushDb { 0 };
    std::atomic<int> loopStart { 0 }, loopEnd { 0 }; // boucle d'arrangement, en mesures (fin <= debut : tout)

    // les reglages d'une tranche ; gain : niveau du son, avant les filtres ; fader : apres
    struct Mix
    {
        std::atomic<float> gain { 1 }, fader { 1 }, pan { 0 }, sendA { 0 }, sendB { 0 };
        std::atomic<float> lowCut { Tone::kLowest }, highCut { Tone::kHighest }, low { 0 }, mid { 0 }, high { 0 };
        std::atomic<bool> audible { true };
        void setTone (const Tone&);
        Tone tone() const;
        void copy (const Mix&);
    };

    std::array<Mix, kTracks> mix;
    std::array<Mix, 2> returns;          // reverbe et delay
    Mix whole;                           // filtres du mix entier
    std::atomic<float> glue { 0 };       // COLLE
    void copyConsole (const AudioCore&); // memes reglages de table (export)

    int latency() const { return master.latency(); } // avance de lecture du limiteur

    std::array<std::atomic<int>, kTracks> wanted; // variante demandee en Session, -1 = arret

    void seek (double pos16) { seekTo.store (pos16); }

    void setPlan (std::unique_ptr<PlayPlan> p) { plan.publish (p.release()); }

    void setBuses (std::unique_ptr<BusSet> b) { buses.publish (b.release()); }

    void setLive (std::unique_ptr<ConstructionEngine> e, int track, int variant); // e nul : fin de l'ecoute directe
    void livePattern (int variant, const Pattern&);
    void liveParam (Target, float value);
    void setPreview (std::unique_ptr<Preview>); // nul : silence
    void uiKey (int note, float vel, bool on);
    void collect();

    struct Played
    {
        int note = 0;
        float vel = 0;
        bool on = false;
        double pos16 = 0;
    };

    bool popPlayed (Played&); // notes jouees pendant LIVE REC

    void controller (int cc, int channel, float value); // fil audio (MIDI)

    struct Turned
    {
        int cc = 0, channel = 1;
        float value = 0;
    };

    bool popTurned (Turned&); // potards tournes sur un controleur

    // les derniers echantillons sortis, pour l'analyseur de l'ecran
    static constexpr int kScope = 8192;
    std::array<std::atomic<float>, kScope> scope;
    std::atomic<int> scopeAt { 0 };

    // ---- etat lu par l'interface
    std::atomic<double> pos16 { 0 };
    std::atomic<int> liveTrack { -1 };
    std::atomic<juce::uint64> seenPlan { 0 };
    std::array<std::atomic<int>, kTracks> sounding; // variante entendue, -1 = rien
    std::array<std::atomic<float>, kTracks * 2> peaks;
    std::array<std::atomic<float>, 4> returnPeaks;
    std::array<std::atomic<float>, 2> masterPeak;
    // plus forte crete depuis la derniere remise a zero, pour les chiffres de la table
    std::array<std::atomic<float>, kTracks> hold;
    std::array<std::atomic<float>, 2> returnHold;
    std::atomic<float> masterHold { 0 };
    void clearHolds();
    std::atomic<float> livePeak { 0 }; // crete du direct avant tout reglage
    std::atomic<float> cpu { 0 }, cpuMax { 0 }, reduction { 0 }, glued { 0 };
    std::atomic<bool> previewing { false };
    AudioCore();

private:
    struct Voice
    {
        const AudioAsset* a = nullptr;
        double cursor = -1, origin = 0;
        float g = 0, goal = 0;
        int variant = -1;
    };

    struct Cmd
    {
        int kind = 0, a = 0, b = 0;
        float v = 0;
    };

    // ---- au debut de chaque bloc : ce que l'interface a demande
    void takePlan();
    void takeFill();
    void takeLive();
    void takeCommands();
    void takePattern();
    void takeTransport();
    int untilBarEnd (int n);             // avance a la mesure suivante au besoin, renvoie la longueur sans coupure
    void report (int n, double seconds); // positions et charge montrees a l'ecran

    // ---- le son, par morceaux de 128 echantillons au plus
    void chunk (float* l, float* r, int n);
    void mixTrack (int track, float* l, float* r, int n, float smooth);
    void mixLiveTail (float* l, float* r, int n);
    void mixBuses (float* l, float* r, int n);
    void click (float* l, float* r, int n);
    void playPreview (float* l, float* r, int n);
    void barChange (juce::int64 bar);
    const AudioAsset* clipOf (int track, int variant) const;
    void played (int note, float vel, bool on);
    void start (int track, const AudioAsset*, int variant, double origin16);
    void playVoice (Voice&, float* l, float* r, int n, double pos, double tempo);
    double sr = 48000, position = 0;
    juce::int64 lastBar = -1;
    bool wasPlaying = false, fillNow = false;
    std::atomic<double> seekTo { -1 };
    Handoff<PlayPlan> plan;
    Handoff<BusSet> buses;
    Handoff<ConstructionEngine> live;
    std::atomic<int> nextLive { -1 }, nextLiveVariant { 0 };
    std::atomic<bool> stopLive { false };
    int liveNow = -1, liveVariant = 0;
    std::array<std::array<Voice, 2>, kTracks> voices;
    std::array<float, kTracks> gi {}, gl {}, gr {}, sa {}, sb {};
    std::array<ToneFilter, kTracks> tones;
    std::array<ToneFilter, 2> returnTones;
    std::array<float, 2> returnGain {};
    std::array<int, kTracks> armed {};
    float mg = 0, liveTailL = 0, liveTailR = 0, liveLastL = 0, liveLastR = 0, clickEnv = 0, clickPhase = 0,
          clickHz = 1000;
    Limiter master;
    ToneFilter wholeTone;
    Glue glueFx;
    Handoff<Preview> preview;
    std::atomic<bool> stopPreview { false };
    double previewAt = 0;
    float previewFade = 0;
    juce::AbstractFifo ccFifo { 256 };
    std::array<Turned, 256> ccs;
    juce::AbstractFifo fifo { 1024 };
    std::array<Cmd, 1024> cmds;
    juce::AbstractFifo recFifo { 256 };
    std::array<Played, 256> recs;
    juce::SpinLock patternLock;
    Pattern patternIn;
    int patternVariant = -1;
    static constexpr int kChunk = 128;
    float bl[2][kChunk] {}, br[2][kChunk] {}, tl[kChunk] {}, tr[kChunk] {};
};
} // namespace proteon
