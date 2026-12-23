// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <array>
#include <atomic>
#include <memory>
#include <mutex>
#include <string>
#include <vector>
#include <cstdint>
#include <functional>

namespace anks::kinetakt { struct Project; }
namespace lab {
constexpr int Pads=16, Groups=8, Programs=16, PadLayers=4, PadColors=18, Steps=16, Block=256, Rate=48000, InsertSlots=4, InsertParameters=16;
constexpr float MasterCeiling=0.89125094f; // -1 dBFS sample-peak ceiling.
constexpr int Sequences=16, MaxBars=4, MaxSequenceSteps=Steps*MaxBars, MaxSongSteps=32;
constexpr int AutomationUnset=-1, AutomationResolution=1000, MaxEffectAutomationLanes=32;
enum class ProgramType { Drum=0, Keygroup=1 };
enum class EmptyPadColorMode { Off=0, Dim=1 };
enum class PadOffColorMode { Off=0, Dim=1 };
enum class PadOnColorMode { Off=0, Velocity=1, Full=2 };
enum class SamplePlayType { OneShot=0, NoteOff=1, NoteOn=2 };
enum class LayerPlayType { Cycle=0, Velocity=1, Random=2 };
struct ProgramInfo {
    std::string name;
    ProgramType type=ProgramType::Drum;
    bool used=false;
    // These are the three independent controls exposed by KICK's Color
    // Editor. They belong to the Program just like the individual pad colors.
    EmptyPadColorMode emptyPadColor=EmptyPadColorMode::Off;
    PadOffColorMode padOffColor=PadOffColorMode::Dim;
    PadOnColorMode padOnColor=PadOnColorMode::Velocity;
};
struct TrackData {
    std::string name;
    ProgramType program=ProgramType::Drum;
    int sourcePad=0;
    double level=1;
    double pan=0;
    bool mute=false;
    bool solo=false;
    bool armed=false;
};
// Values 1 and 2 are kept stable for KICKLAB 3 projects written by 0.2.3.
enum class InsertEffect {
    None=0, Lowpass=1, PurestDrive=2, Highpass=3, Isolator=4,
    Tube2=5, Mojo=6, DrumSlam=7, ButterComp2=8, SoftGate=9,
    Chorus=10, StarChild=11, Reverb=12, Loud=13, Mackity=14,
    Baxandall2=15, Biquad2=16, Pressure5=17, Pop2=18,
    AutoPan=19, ChorusEnsemble=20, PurestEcho=21, TapeDelay2=22,
    Chamber2=23, Galactic=24, DeRez2=25, BitGlitter=26,
    PurestGain=27, EveryTrim=28, GlitchShifter=29, TremoSquare=30,
    Fracture=31, Count=32
};
struct InsertState {
    InsertEffect effect=InsertEffect::None;
    bool bypass=false;
    std::array<double,InsertParameters> parameters{};
};
struct InsertEffectInfo {
    InsertEffect effect;
    const char* name;
    const char* category;
    int parameterCount;
    std::array<const char*,InsertParameters> parameterNames;
    std::array<double,InsertParameters> defaults;
    int tailBlocks;
};
const std::array<InsertEffectInfo,31>& insertEffectCatalog();
InsertState defaultInsertState(InsertEffect effect);
struct PadEdit {
    double start=0, end=1, gain=1, semitones=0, fadeMs=2;
    // Program-level mixer values. These belong to the pad sound, independently
    // of the sequence Track Mixer.
    double pan=0;
    bool mute=false;
    double attack=0, decay=0, sustain=1, release=0;
    // Loop Sync changes playback speed so a loop recorded at sourceBpm follows
    // the project tempo. It remains opt-in for ordinary one-shots.
    bool loopSync=false;
    double sourceBpm=120;
    SamplePlayType samplePlay=SamplePlayType::OneShot;
    LayerPlayType layerPlay=LayerPlayType::Velocity;
    int chokeGroup=-1;
    int color=0;
    bool insertsBypass=false;
    std::array<InsertState,InsertSlots> inserts{};
    PadEdit(){inserts[0]=defaultInsertState(InsertEffect::Lowpass);inserts[0].bypass=true;inserts[1]=defaultInsertState(InsertEffect::PurestDrive);inserts[1].bypass=true;}
};
struct PadLayerInfo {
    std::string name="Vide",path;
    double duration=0;
    int velocityStart=1,velocityEnd=127;
    bool reverse=false,loaded=false;
};
struct StepEvent {
    int velocity=127;
    int probability=100;
    int ratchet=1;
    int length=1;
};
enum class TrackAutomationParameter { Level=0, Pan=1 };
struct TrackAutomation {
    // -1 means that no point exists at this step. Values use a fixed 0..1000
    // range so projects are deterministic and the audio thread never needs to
    // allocate while reading automation.
    std::array<int,MaxSequenceSteps> level{};
    std::array<int,MaxSequenceSteps> pan{};
    TrackAutomation(){level.fill(AutomationUnset);pan.fill(AutomationUnset);}
};
struct EffectAutomationLane {
    // Sparse sequence-local lane.  Thirty-two simultaneous automated FX
    // parameters are enough for a performance while keeping Snapshot small
    // and deterministic (the audio thread never allocates).
    int pad=-1,slot=0,parameter=0;
    std::array<int,MaxSequenceSteps> values{};
    EffectAutomationLane(){values.fill(AutomationUnset);}
};
enum class PerformanceMode { Drum=0, Chromatic=1, Major=2, Minor=3 };

// ---------------------------------------------------------------------------
// TRIG — Elektron-style sequencer layer.
// Every track owns up to 64 steps, its own length and speed. A step may carry
// a note trig and/or up to eight parameter locks. A step without a note trig
// but with locks is a "trigless lock".
// ---------------------------------------------------------------------------
constexpr int TrigTracks=16, TrigMaxSteps=64, TrigLocksPerStep=8, TrigMidiCcs=8;
constexpr int TrigLockResolution=1000;
enum class TrigTrackType : uint8_t { Audio=0, Midi=1 };
// Lockable parameters. Audio tracks use Pitch..FX, MIDI tracks use Cc0..Cc7.
enum TrigParam : uint8_t {
    TrigPitch=0, TrigStart, TrigEnd, TrigAttack, TrigDecay, TrigSustain, TrigRelease, TrigLevel, TrigPan,
    TrigFxFirst=9,                                   // 4 slots x 6 parameters
    TrigCcFirst=TrigFxFirst+InsertSlots*6,           // 33
    TrigSendReverb=TrigCcFirst+TrigMidiCcs,          // 41: send to the shared reverb
    TrigSendDelay,                                   // 42: send to the shared delay
    // v0.9: per-track filter (Elektron FLTR page), sample lock, chord notes of MIDI tracks.
    TrigFilterType,TrigFilterFreq,TrigFilterReso,TrigFilterAttack,TrigFilterDecay,TrigFilterSustain,TrigFilterRelease,TrigFilterDepth, // 43–50
    TrigSample,                                      // 51: sample of the project pool (0 = the track's own)
    TrigNote2,TrigNote3,TrigNote4,                   // 52–54: chord notes (offsets), MIDI tracks
    TrigParamCount                                   // 55
};
constexpr int TrigExtraFirst=TrigFilterType, TrigExtraCount=TrigParamCount-TrigFilterType;
inline bool trigIsExtra(int param){return param>=TrigExtraFirst&&param<TrigParamCount;}
inline bool trigIsFilter(int param){return param>=TrigFilterType&&param<=TrigFilterDepth;}
inline bool trigIsChordNote(int param){return param>=TrigNote2&&param<=TrigNote4;}
constexpr int FilterTypes=5, PoolSize=128, ArpModes=6, ArpSpeeds=6;
constexpr int TrigCcPitchBend=128, TrigCcAftertouch=129;   // special "CC numbers" of the CC MIDI page
const char* filterTypeName(int type);
const char* arpModeName(int mode);
const char* arpSpeedName(int speed);
double arpSpeedSteps(int speed);
std::string trigCcNumberName(int number);
// Chord note offset of a TrigNote2–4 value: 0 = off, otherwise −24…+24 semitones.
inline int trigChordOffset(double value,bool& on){const int n=int(value*49.+.5);on=n>0;return n-25;}
inline bool trigIsCc(int param){return param>=TrigCcFirst&&param<TrigCcFirst+TrigMidiCcs;}
inline bool trigIsSend(int param){return param==TrigSendReverb||param==TrigSendDelay;}
// Shared send effects (Elektron style): one reverb and one delay for all tracks.
constexpr int DelayDivisions=9;
const char* delayDivisionName(int division);
double delayDivisionSteps(int division);           // in sixteenth notes
struct SendFx {
    double reverbDecay=.55,reverbSize=.75,reverbTone=.55,reverbReturn=.8;
    int delayDivision=5;                             // 1/8
    double delayFeedback=.4,delayTone=.6,delayReturn=.7;
    bool delayPingPong=true;
};
constexpr int trigFxParam(int slot,int parameter){return TrigFxFirst+slot*6+parameter;}
// Trig conditions. Codes from TrigCondCycleFirst encode the A:B cycles.
enum TrigCondition : uint8_t {
    TrigCondNone=0, TrigCondFill, TrigCondNotFill, TrigCondPre, TrigCondNotPre,
    TrigCondNei, TrigCondNotNei, TrigCondFirst, TrigCondNotFirst, TrigCondCycleFirst
};
int trigConditionCount();                       // total number of codes
std::string trigConditionName(int code);        // "—", "FILL", "1:4"...
bool trigConditionCycle(int code,int& a,int& b);// true for A:B codes
int trigConditionFromCycle(int a,int b);
struct TrigLock { uint8_t param=0; int16_t value=0; };
struct TrigStep {
    bool trig=false;
    int8_t note=-1;          // MIDI tracks: note (−1 = track default)
    uint8_t velocity=100;
    uint8_t length=1;        // in track steps, 1–64 (MIDI gate / NoteOn pads)
    uint8_t probability=100; // 0–100 %
    uint8_t condition=TrigCondNone;
    int8_t micro=0;          // −23..+23, in 1/24 of a step
    uint8_t retrig=1;        // 1–8 hits inside the step
    bool slide=false;        // locked values glide to the next lock of the track
    uint8_t lockCount=0;
    std::array<TrigLock,TrigLocksPerStep> locks{};
    int findLock(int param)const{for(int i=0;i<lockCount;++i)if(locks[i].param==param)return i;return -1;}
    bool empty()const{return !trig&&lockCount==0&&!slide;}
};
// Track speed: 2x, 1x, 1/2, 1/4, 1/8 of the sixteenth-note clock.
constexpr int TrigSpeeds=5;
double trigSpeedFactor(int speed);
const char* trigSpeedName(int speed);
// One LFO per track. Its output is added to a destination parameter live.
enum TrigLfoWave : uint8_t { LfoSine=0, LfoTriangle, LfoSawUp, LfoSawDown, LfoSquare, LfoRandom, LfoWaves };
enum TrigLfoMode : uint8_t { LfoFree=0, LfoTrig, LfoOneShot, LfoModes };
constexpr int TrigLfoSpeeds=10;
double trigLfoCycleSteps(int speed);      // length of one LFO cycle in track steps
const char* trigLfoSpeedName(int speed);
const char* trigLfoWaveName(int wave);
const char* trigLfoModeName(int mode);
constexpr uint8_t TrigLfoNone=255;
struct TrigLfo { uint8_t wave=LfoSine, speed=5, mode=LfoFree, destination=TrigLfoNone; int8_t depth=0; };
struct TrigTrack {
    TrigLfo lfo{};
    int16_t sendReverb=0,sendDelay=0;                // 0–1000
    // Filter, sample and chord notes (0–1000, see TrigExtraFirst): open low-pass, own sample, no chord.
    std::array<int16_t,TrigExtraCount> extra{{0,1000,0,0,400,0,200,500,0,0,0,0}};
    uint8_t arpMode=0,arpSpeed=1,arpOctaves=1,arpGate=50; // arpeggiator of MIDI tracks (mode 0 = off)
    TrigTrackType type=TrigTrackType::Audio;
    uint8_t length=16;       // 1–64 steps
    uint8_t speed=1;         // index for trigSpeedFactor
    uint8_t midiChannel=0;   // 0–15
    uint8_t defaultNote=60;
    uint8_t defaultVelocity=100;
    uint8_t defaultLength=1;
    std::array<uint8_t,TrigMidiCcs> ccNumber{{74,71,73,72,1,10,7,91}};
    std::array<int16_t,TrigMidiCcs> ccValue{{-1,-1,-1,-1,-1,-1,-1,-1}}; // −1 = not sent
    std::array<TrigStep,TrigMaxSteps> steps{};
};
// A scene stores values for any track/parameter. The crossfader morphs from
// scene A to scene B; parameters missing in a scene keep their own value.
constexpr int TrigScenes=16, TrigSceneLocks=64;
struct TrigSceneLock { uint8_t track=0, param=0; int16_t value=0; };
struct TrigScene {
    uint8_t count=0;
    std::array<TrigSceneLock,TrigSceneLocks> locks{};
    int find(int track,int param)const{for(int i=0;i<count;++i)if(locks[i].track==track&&locks[i].param==param)return i;return -1;}
};
struct TrigPattern {
    int sceneA=0, sceneB=1;
    std::array<TrigScene,TrigScenes> scenes{};
    // 0 = INF: tracks run freely and a queued pattern changes every 16 steps.
    int masterLength=0;
    int swing=50;            // 50–80 %
    std::array<TrigTrack,TrigTracks> tracks{};
};
// Normalised 0..1 value helpers shared by the engine and the interface.
double trigParamBase(const struct PadEdit& edit,int param);
void trigParamApply(struct PadEdit& edit,int param,double normalised);
std::string trigParamName(int param,const struct PadEdit* edit=nullptr);
std::string trigParamDisplay(int param,double normalised);
// Base value of any lockable parameter for a track (sound, effects, CC, sends).
double trigTrackBase(const PadEdit& edit,const TrigTrack& track,int param);
struct MidiEvent { uint64_t frame=0; uint32_t message=0; };

struct SequenceData {
    std::string name;
    // A pattern contains events only. Its sounds and pad settings live in the
    // independently reusable Program referenced here.
    int program=0;
    int bars=1;
    PerformanceMode mode=PerformanceMode::Drum;
    int sourcePad=12;
    int rootNote=48;
    std::array<std::array<bool,MaxSequenceSteps>,Pads> drum{};
    std::array<int,MaxSequenceSteps> melody{};
    std::array<std::array<StepEvent,MaxSequenceSteps>,Pads> drumEvents{};
    std::array<StepEvent,MaxSequenceSteps> melodyEvents{};
    std::array<TrackData,Pads> tracks{};
    std::array<TrackAutomation,Pads> trackAutomation{};
    std::array<EffectAutomationLane,MaxEffectAutomationLanes> effectAutomation{};
    TrigPattern trig{};
    SequenceData(){
        melody.fill(-1);
        for(int track=0;track<Pads;++track){tracks[track].name="Track "+std::to_string(track+1);tracks[track].sourcePad=track;}
    }
};
struct SongStep {
    int sequence=0;
    int repeats=1;
};
const char* insertEffectName(InsertEffect effect);
int insertParameterCount(InsertEffect effect);
const char* insertParameterName(InsertEffect effect,int parameter);
struct Snapshot {
    std::array<std::string,Pads> names{},paths{};
    // Projection of the selected sequence and visible bar for the Windows grid.
    std::array<std::array<bool,Steps>,Pads> pattern{};
    std::array<int,Steps> melody{};
    std::array<SequenceData,Sequences> sequences{};
    std::array<ProgramInfo,Programs> programs{};
    std::array<SongStep,MaxSongSteps> song{};
    std::array<std::vector<float>,Pads> waveforms{};
    std::array<std::array<PadLayerInfo,PadLayers>,Pads> layers{};
    std::array<bool,Pads> active{};
    std::array<PadEdit,Pads> edits{};
    std::array<double,Pads> durations{}, progress{};
    std::array<float,Pads> trackPeaks{};
    double tempo=120,volume=.65;
    bool playing=false,songPlaying=false,noteRepeat=false,arpeggiator=false;
    int repeatDivision=16;
    int step=-1,playBar=0,viewBar=0,sequence=0,queuedSequence=-1,group=0,queuedGroup=-1;
    int program=0,queuedProgram=-1;
    int selectedTrack=0;
    int songLength=0,songPosition=-1,songRepeat=0;
    // mixPeak is the summed floating-point bus before the Master fader;
    // preLimiterPeak is after that fader; peak is the final limited output.
    float mixPeak=0,peak=0,preLimiterPeak=0,limiterReductionDb=0;
    // TRIG playheads (−1 while stopped) and live performance state.
    std::array<int,TrigTracks> trigPlayStep{};
    std::array<bool,TrigTracks> trigFlash{};
    bool fill=false,midiClockOut=true;
    double crossfader=0;      // 0 = scene A, 1 = scene B
    std::array<double,TrigTracks> trigLfo{};   // current LFO outputs (−1..1), for display
    std::array<uint8_t,TrigTracks> trackOutput{}; // plugin: 0 = main mix, 1–8 = separate outputs 2–9
    SendFx sendFx{};
    std::array<bool,Sequences> patternUsed{};       // patterns holding at least one step
    std::array<std::string,PoolSize+1> poolNames{};  // sample pool, slots 1–128 (empty = free)
    bool hostSync=false;
};
class Engine {
public:
    Engine(); ~Engine();
    // Modular integration: this Engine is a sequencing facade, never an audio engine.
    std::function<void()> changed;
    std::function<void(int,int,double)> command;
    std::function<bool(int,const std::string&,std::string&)> file;
    std::function<void(Snapshot&)> feedback;
    anks::kinetakt::Project& modularProject();
    const anks::kinetakt::Project& modularProject() const;
    void modularPublish();
    void modularRestore(const anks::kinetakt::Project&);

    Engine(const Engine&)=delete;
    Engine& operator=(const Engine&)=delete;
    bool load(int pad,const std::string& path,std::string& error,bool preserveEdit=false);
    bool loadLayer(int pad,int layer,const std::string& path,std::string& error);
    bool preview(const std::string& path,std::string& error);
    void stopPreview();
    void trigger(int pad);
    void triggerPitch(int pad,int semitones);
    void triggerVelocity(int pad,int semitones,int velocity);
    void release(int pad);
    void releasePerformancePad(int performancePad);
    void setEdit(int pad, const PadEdit& edit);
    void setLayerVelocityRange(int pad,int layer,int start,int end);
    void setLayerReverse(int pad,int layer,bool reverse);
    void setPadLevel(int pad,double level);
    void setPadPan(int pad,double pan);
    void setPadMute(int pad,bool mute);
    void togglePadMute(int pad);
    void setInsertEffect(int pad,int slot,InsertEffect effect);
    void setInsertBypass(int pad,int slot,bool bypass);
    void setInsertsBypass(int pad,bool bypass);
    void setInsertParameter(int pad,int slot,int parameter,double value);
    void toggle(int pad,int step);
    void setStepEvent(int track,int absoluteStep,const StepEvent& event,bool melodic=false);
    bool insertStepEvent(int trackOrNote,int absoluteStep,bool melodic=false);
    bool moveStepEvent(int sourceTrack,int sourceStep,int destinationTrackOrNote,int destinationStep,bool melodic=false);
    bool deleteStepEvent(int track,int absoluteStep,bool melodic=false);
    void clearPattern(); void demoPattern();
    void resetProject();
    void selectSequence(int sequence);
    void queueSequence(int sequence);
    void copySequence(int source,int destination);
    // Copy one complete 16-step bar, including all drum tracks, melodic notes
    // and their Events metadata.  Programs/kits remain independent.
    bool copyBar(int sourceSequence,int sourceBar,int destinationSequence,int destinationBar);
    bool clearBar(int sequence,int bar);
    int createProgram(const std::string& name,ProgramType type=ProgramType::Drum);
    int duplicateProgram(int source,const std::string& name="");
    bool renameProgram(int program,const std::string& name);
    bool deleteProgram(int program);
    bool assignProgramToSequence(int sequence,int program);
    bool copyProgramPad(int sourcePad,int destinationPad,std::string& error);
    bool deleteProgramPad(int pad);
    int eraseNotes(int sequence,int track,int firstStep,int lastStep);
    void setProgramPadColor(int pad,int color,bool allPads=false);
    void resetProgramPadColors();
    void setProgramColorModes(EmptyPadColorMode emptyMode,PadOffColorMode offMode,PadOnColorMode onMode);
    void setSequenceBars(int bars);
    void setViewBar(int bar);
    void setGroup(int group);
    void setPerformanceMode(PerformanceMode mode);
    void setMelodicSourcePad(int pad);
    void setRootNote(int note);
    void selectTrack(int track);
    void setTrackLevel(int track,double level);
    void setTrackPan(int track,double pan);
    void setTrackMute(int track,bool mute);
    void setTrackSolo(int track,bool solo);
    void setTrackArmed(int track,bool armed);
    void setTrackProgram(int track,ProgramType program);
    void setTrackAutomationPoint(int track,int absoluteStep,TrackAutomationParameter parameter,double value);
    void clearTrackAutomationPoint(int track,int absoluteStep,TrackAutomationParameter parameter);
    void clearTrackAutomation(int track,TrackAutomationParameter parameter);
    void setEffectAutomationPoint(int pad,int slot,int parameter,int absoluteStep,double value);
    void clearEffectAutomationPoint(int pad,int slot,int parameter,int absoluteStep);
    void clearEffectAutomation(int pad,int slot,int parameter);
    void resetMeters();
    int performanceNote(int performancePad)const;
    // Records onto the running sequence, snapped to 1/4, 1/8 or 1/16.
    // note < 0 records a drum hit on pad; otherwise it records the MIDI note.
    bool recordHit(int pad,int note,int quantizeDivision,int velocity=127);
    void addSongStep(int sequence,int repeats);
    void editSongStep(int position,int sequence,int repeats);
    void deleteSongStep(int position);
    void clearSong();
    void playSong();
    void setPlaying(bool); void stop();
    void setTempo(double); void setVolume(double);
    void setNoteRepeat(bool enabled,bool arpeggiator=false);
    void setRepeatDivision(int division);
    void setRepeatVoice(int pad,int semitones,bool held);
    void holdArpeggioNote(int sourcePad,int note,bool held);
    Snapshot snapshot();
    // light = only the selected pattern's sequence data (what the interface draws).
    void snapshotTo(Snapshot& target,bool light=false);
    // Exactly Block stereo frames; UI waveform copies do not hold render locks.
    void render(float* interleaved);
    bool save(const std::string&,std::string& error);
    // Saves or replaces only the sixteen pads of the active Drum Program.
    // Patterns, Song and global project state are not part of a kit. Paths
    // inside sampleRoot are stored relatively.
    bool saveKit(const std::string&,const std::string& sampleRoot,std::string& error);
    bool openKit(const std::string&,const std::string& sampleRoot,std::string& error);
    // Renders exactly one cycle of the currently active sequence through the
    // real mixer and insert chain, as stereo 48 kHz / 24-bit PCM.
    // cycles: how many full pattern cycles to render (trig conditions such as 1:4 need several).
    bool exportCurrentPatternWav(const std::string&,std::string& error,int cycles=1);
    bool open(const std::string&,std::string& error);

    // ----- TRIG sequencer -----
    void trigToggle(int track,int step);
    void trigSetStep(int track,int step,const TrigStep& value);
    // Writes a lock; a step without note trig becomes a trigless lock.
    bool trigSetLock(int track,int step,int param,double normalised);
    void trigClearLock(int track,int step,int param);
    void trigClearLocks(int track,int step);
    // Changes track settings (type, length, speed, MIDI...) but keeps steps.
    void trigSetTrackConfig(int track,const TrigTrack& config);
    void trigSetTrack(int track,const TrigTrack& complete);
    void trigClearTrack(int track);
    void trigSetMasterLength(int length);
    void trigSetSwing(int swing);
    void trigSetCcBase(int track,int cc,int value);
    void setFill(bool active);
    void setMidiClockOut(bool enabled);
    // Live input: plays the track now (audio pad or MIDI note) and records it
    // when record is true and the transport runs.
    void trigPlayLive(int track,int note,int velocity,bool pressed,bool record);
    void sendMidi(uint32_t message);
    bool popMidi(MidiEvent& event);
    uint64_t renderedFrames()const;
    // Converts the steps of a KICK project into TRIG tracks.
    void trigImportKickSteps();
    // Replaces a whole pattern (used by undo / paste).
    void trigSetPattern(int sequence,const TrigPattern& pattern);
    bool trigSetSceneValue(int scene,int track,int param,double normalised);
    void trigClearSceneValue(int scene,int track,int param);
    void trigClearScene(int scene);
    void trigSetSceneAB(int a,int b);
    void setCrossfader(double position);
    void trigSetLfo(int track,const TrigLfo& lfo);
    void setSendFx(const SendFx& settings);
    // Sample pool of the project (sample locks): returns the slot (1–128), 0 on error.
    int poolAdd(const std::string& path,std::string& error);
    bool poolLoad(int slot,const std::string& path,std::string& error);
    void poolRemove(int slot);
    // ----- plugin host -----
    // When synced, the host transport drives play/stop, tempo and position.
    void setHostSync(bool enabled);
    void setHostTransport(bool playing,double quarterNotes,double bpm);
    void setMultiOut(bool enabled);
    void setTrackOutput(int track,int output);    // 0 = main, 1–8 = separate outputs
    // Copies the last rendered block of a pad (Block frames per channel).
    void trackBlock(int pad,float* left,float* right)const;
    std::array<uint8_t,TrigTracks> trackOutputs();
private:
    bool openKick(const std::string&,std::string& error);
    struct Impl; std::unique_ptr<Impl> impl;
};
}
