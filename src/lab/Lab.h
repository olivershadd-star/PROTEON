// PROTEON - ANKS Labs
// Le chef d'orchestre : projet, editions, et l'arbitre qui n'autorise qu'un seul calcul lourd a la fois.
#pragma once
#include "../audio/Audio.h"
#include "../core/Hybrid.h"
#include "../core/Variation.h"
#include <map>
#include <set>
#include <juce_events/juce_events.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <deque>

namespace proteon
{
inline juce::uint32 now()
{
    return juce::Time::getMillisecondCounter();
}

class Lab : private juce::Timer, private juce::Thread, public juce::ChangeBroadcaster
{
public:
    Lab();
    ~Lab() override;
    void prepare (double sr);

    Project project;
    AudioCore core;
    HybridOptions hybrid;
    DrawOptions draw;
    int selected = 0;

    // ---- recherche
    void random();
    void redrawSelected();
    void addTrack (const String& role);
    void addManual(); // construction manuelle, oscillateurs de MODULAR
    void removeTrack (int);
    void badDraw();
    void structure();

    // ---- edition de la construction selectionnee
    Construction* current() { return project.tracks[(size_t) selected].c.get(); }

    Track& track() { return project.tracks[(size_t) selected]; }

    int variant() { return track().variant; }

    void select (int track);
    void selectVariant (int v);

    float get (Target t) { return current() ? getParam (*current(), t, variant()) : 0.0f; }

    void set (Target, float value, bool needsRebuild = false);
    void setPattern (const Pattern&);
    void lockSteps (const std::set<int>& steps, Target, float value); // value dans l'unite du reglage
    void unlockSteps (const std::set<int>& steps, Target);
    void varySteps (bool wholeSong, float amount); // remplit les autres variantes depuis celle choisie
    void generateSteps (int id, Target lastTouched);
    void keepVariant (int v); // verrou : VARIER n'y touche plus
    void setRecording (bool);
    void addModule (const String& type, int at = -1); // -1 : a la fin de la chaine
    void addRack (int index, int at = -1);
    void swapModule (int id, const String& type); // un autre module a la meme place
    void swapForRack (int id, int index);
    void removeModule (int id);
    void moveModule (int id, int delta);
    void placeModule (int id, int to); // glisser-deposer dans la chaine
    void setOn (int id, bool);
    void setSource (SourceKind);
    void loadWave (const juce::File&);
    void setLane (Target, std::vector<juce::Point<float>> points);
    void setTune (int semitones);
    void setLife (const std::function<void (Life&)>&);

    // ---- les huit macros
    void assignMacro (int macro, Target);
    void clearMacro (int macro); // plus de cible ni de mouvement
    void stopMotion (int macro); // retour a la main
    void setMacro (int macro, const char* tag, const std::function<void (Macro&)>&);
    void recordGesture (int macro); // arme ou arrete l'enregistrement d'un geste

    int gestureMacro() const { return gesture.macro; }

    bool gestureRunning() const { return gesture.running; }

    void learn (int macro); // le prochain potard tourne sur le controleur commandera ce macro
    void forgetController (int macro);

    int learning() const { return learnMacro; }

    int controllerOf (int macro) const { return macroCc[(size_t) macro]; }

    void copyVariant (int from, int to);
    void copySoundTo (int track);

    // ---- console, arrangement
    void launch (int track, int variant); // pad ou case : joue ou arrete
    void launchRow (int variant);
    void stopAll();
    void setMix (int track, std::function<void (Track&)>);
    void setMaster (float db);
    void setBus (int k, std::function<void (BusState&)>);    // retour de la reverbe ou du delay
    void setBusParam (int k, int param, float value);        // un reglage de l'effet lui-meme
    void setMasterSettings (std::function<void (Project&)>); // limiteur
    void levelAll();                                         // tous les volumes a 0, chaque son a son niveau
    void setBpm (double);
    void paintBlock (int track, int bar, int len, int slot); // slot -1 : efface
    void toggleTransition (int track, int bar);
    void setLength (int bars);
    void syncMix();
    float levelOf (const Track&) const; // niveau du son : regle, ou prudent tant que rien n'est calcule

    // ---- transport, direct
    void play (bool);
    void setArrangement (bool);
    void setDirect (bool latched);

    bool directLatched() const { return latched; }

    bool liveActive() const { return live; }

    void key (int note, float vel, bool on);
    std::atomic<bool> midiSeen { false };

    // ---- bibliotheque, sons figes
    static juce::File soundsFolder(); // les sons enregistres (.proteon-son)
    static juce::File frozenFolder(); // les sons figes (WAV)

    juce::Array<juce::File> libraries() const { return folders; }

    void addLibrary (const juce::File&);
    void removeLibrary (const juce::File&);
    juce::Result saveSound (const juce::File&); // la construction choisie
    juce::Result loadSound (const juce::File&); // sur la piste choisie
    void hear (const juce::File&);              // pre-ecoute d'un WAV
    void hush();
    enum class Freeze
    {
        Note,      // la source seule, une note avec sa queue
        Source,    // la source seule, toute la boucle
        Everything // la boucle avec ses modules
    };
    void freeze (Freeze, bool load);

    // ---- rendus
    enum class Cell
    {
        Empty,
        Waiting,
        Rendering,
        Stale,
        Ready
    };
    Cell cell (int track, int variant) const;

    bool rendering() const { return busy; }

    int waiting() const { return waitingCount; }

    String status() const;
    double lastRenderSeconds = 0, lastRenderAudio = 0;

    // ---- historique, fichiers
    void remember (const String& tag);
    void undo();
    void redo();

    bool canUndo() const { return ! past.empty(); }

    bool canRedo() const { return ! future.empty(); }

    void newProject();
    juce::Result save (const juce::File&);
    juce::Result open (const juce::File&);
    juce::Result exportMix (const juce::File& wav);
    juce::Result exportLoops (const juce::File& folder, int& count);
    juce::File file;
    static juce::File folder();
    static juce::Result writeWav (const juce::File&, const juce::AudioBuffer<float>&, double rate, int bits);
    String message; // dernier evenement a montrer
    juce::uint32 messageTime = 0;
    void say (const String&);

    void forceTick() { timerCallback(); }

    bool allReady();

private:
    void timerCallback() override;
    void run() override;
    void edited (bool structural);
    void publishPlan();
    void publishBuses();
    void startLive();
    void stopLive();
    bool nextRequest (RenderRequest&, bool countOnly = false);
    void store (RenderRequest&, AssetPtr);
    juce::uint64 transitionKey (int t, int from, int to, int len, int bar) const;

    static juce::uint32 transitionId (int from, int to, int len, int bar)
    {
        return (juce::uint32) (from | (to << 4) | (len << 8) | ((bar % 16) << 20));
    }

    void replaced();
    void drainPlayed();
    static void forget (Construction&, int block); // plus rien ne vise un module retire
    void insert (ModuleInst, int at);
    void swapInst (int id, ModuleInst);
    void followGesture(); // suit le potard pendant l'enregistrement d'un geste
    void drainControllers();
    void frozen (const RenderRequest&, const AssetPtr&);
    int freeTrack() const;
    void readSettings();
    void writeSettings() const;
    void loadWaveAudio (Construction&);

    struct Gesture
    {
        int macro = -1, track = -1, last = 0;
        bool running = false;
        double start = 0;
        float value = 0;
        Drawing drawing;
    } gesture;

    struct FreezeJob
    {
        bool wanted = false, load = false;
        Freeze kind = Freeze::Everything;
        int track = 0, variant = 0;
        String name;
    } freezing;

    std::array<int, kMacros> macroCc;
    int learnMacro = -1;
    juce::Array<juce::File> folders;
    double sr = 48000;
    bool latched = false, live = false, liveDirty = false;
    std::map<int, std::pair<int, double>> recHeld; // note tenue pendant LIVE REC : pas, debut
    float cautious = kCautious;                    // niveau d'une piste jouee en direct avant son premier calcul
    static constexpr float kCautious = -9;
    juce::uint32 liveUntil = 0, bpmChanged = 0;
    std::array<juce::uint8, kTracks> requested {};
    int waitingCount = 0;
    // un seul travail a la fois sur le fil de rendu
    std::unique_ptr<RenderRequest> job;
    AssetPtr result;
    std::atomic<bool> busy { false }, done { false }, cancel { false };
    int jobTrack = -1, jobVariant = -1;
    juce::WaitableEvent wake;
    juce::uint64 planSerial = 0;
    std::vector<std::tuple<juce::uint64, juce::uint32, AssetPtr>> graveyard;
    std::vector<AssetPtr> lastAssets;
    std::deque<Project> past, future;
    String lastTag;
    juce::uint32 lastRemember = 0;
};
} // namespace proteon
