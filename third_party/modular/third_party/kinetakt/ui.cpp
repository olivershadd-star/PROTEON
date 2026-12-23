// SPDX-License-Identifier: AGPL-3.0-or-later
// TRIG — Elektron-style sequencer interface (platform independent).
#include "ui.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <initializer_list>
#include <random>
#include <chrono>
#include <functional>

namespace trig {
namespace {
using namespace lab;
constexpr Color Bg{16, 21, 30}, Panel{24, 30, 42}, Panel2{31, 39, 54}, Line{46, 57, 76}, Ink{236, 241, 248}, Muted{140, 154, 176},
    Dim{86, 98, 120};
constexpr Color Blue{25, 185, 255}, Red{239, 52, 62}, Yellow{245, 195, 67}, Orange{255, 138, 76}, Green{76, 217, 140}, White{255, 255, 255};
Color mix(Color a, Color b, double t) {
    t = std::clamp(t, 0., 1.);
    return {(unsigned char)(a.r + (b.r - a.r) * t), (unsigned char)(a.g + (b.g - a.g) * t), (unsigned char)(a.b + (b.b - a.b) * t)};
}
struct Rect {
    int x = 0, y = 0, w = 0, h = 0;
    bool in(int a, int b) const { return a >= x && a < x + w && b >= y && b < y + h; }
};
std::string noteName(int note) {
    static const char* names[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    note = std::clamp(note, 0, 127);
    return std::string(names[note % 12]) + std::to_string(note / 12 - 1);
}
std::string patternName(int index) { return std::string(1, char('A' + index)); }
std::string fileStem(const std::string& path) { return std::filesystem::u8path(path).stem().u8string(); }

// ----- layout: an Elektron-style panel -----
// Left: function keys. Centre: the screen. Right: data entry knobs A–H and page keys.
// Bottom: page LEDs and the 16 trig keys, with transport keys on the left.
Rect fnKey(int col, int row) { return {16 + col * 99, 80 + row * 58, 88, 48}; }
const Rect KeyTrk = fnKey(0, 0), KeyPtn = fnKey(1, 0), KeyMute = fnKey(2, 0);
const Rect KeyFunc = fnKey(0, 1), KeyPerf = fnKey(1, 1), KeySounds = fnKey(2, 1);
const Rect KeyFile = fnKey(0, 2), KeyKit = fnKey(1, 2), KeySong = fnKey(2, 2);
const Rect KeySettings = fnKey(0, 3), KeyGenerate = fnKey(1, 3), KeyPatternMenu = fnKey(2, 3);
const Rect KeyMidiOut{16, 80 + 4 * 58, 286, 48};
const Rect PadUp = fnKey(1, 5), PadLeft = fnKey(0, 6), PadDown = fnKey(1, 6), PadRight = fnKey(2, 6);
const Rect KeyFill{16, 596, 88, 40}, KeyLive{115, 596, 88, 40}, KeyClock{214, 596, 88, 40};
const Rect KeyRec{16, 660, 88, 110}, KeyPlay{115, 660, 88, 110}, KeyStop{214, 660, 88, 110};
// Screen
const Rect Screen{316, 16, 740, 548};
const Rect ScreenTrack{328, 22, 420, 36}, HeaderTempo{760, 22, 92, 36}, HeaderSwing{858, 22, 72, 36}, HeaderMaster{936, 22, 110, 36};
const Rect ScreenSub{470, 64, 460, 36}, ScreenAction{940, 64, 106, 36};
const Rect Graph{328, 108, 716, 226};
Rect cellRect(int i) { return {328 + (i % 4) * 180, 344 + (i / 4) * 106, 174, 100}; }
// Knobs and page keys
Rect knobRect(int i) { return {1076 + (i % 4) * 127, 16 + (i / 4) * 190, 121, 182}; }
Rect pageKey(int i) { return {1076 + i * 85, 400, 79, 50}; }
Rect trackBox(int i) { return {1076 + i * 127, 480, 121, 48}; }
Rect trackSmall(int i) { return {1076 + i * 170, 536, 162, 28}; }
// Page LEDs and trig keys
const Rect KeyPage{316, 596, 88, 40};
Rect stepPageRect(int p) { return {412 + p * 70, 596, 62, 40}; }
const Rect FollowRect{700, 596, 100, 40}, PageCopy{808, 596, 130, 40}, PagePaste{946, 596, 130, 40};
const Rect ModeInfo{1090, 596, 494, 40};
constexpr int StepY = 660, StepH = 110, StepW = 72;
Rect stepRect(int i) { return {316 + i * 78 + (i / 4) * 6, StepY, StepW, StepH}; }
const Rect LatchInfo{316, 806, 560, 40}, LatchCopy{884, 806, 170, 40}, LatchPaste{1060, 806, 170, 40}, LatchClear{1236, 806, 170, 40},
    LatchRelease{1412, 806, 170, 40};
// Sound browser overlay (covers the screen, knobs and keys).
const Rect BrowserPanel{316, 16, 1268, 844}, BrowserClose{316 + 1268 - 130, 24, 118, 34}, BrowserLoad{316 + 1268 - 420, 24, 282, 34};
constexpr int BrowserListY = 118, BrowserRowH = 30, BrowserRows = 22;
Rect browserTab(int i) { return {316 + 14 + i * 176, 24, 170, 34}; }
const Rect BrowserResample{316 + 14, 860 - 50, 300, 36}, BrowserChop{316 + 330, 860 - 50, 300, 36};
// PERF view (scenes, crossfader) inside the screen
Rect sceneRect(int i) { return {328 + (i % 8) * 89, 112 + (i / 8) * 58, 83, 50}; }
const Rect Crossfader{400, 256, 572, 40};

enum class Field { Note = 0, Velocity, Length, Probability, Condition, Micro, Retrig, Slide, Count };
struct Knob {
    std::string label, display;
    double value = 0;
    bool enabled = false, locked = false, scene = false;
    int kind = 0;    // 0 none, 1 lockable parameter, 2 trig field, 3 LFO, 4 LFO output, 5 shared effect
    int id = 0;      // TrigParam or Field
    int ccSlot = -1; // MIDI CC page: slot index (its CC number is editable)
};
struct Macro {
    int track = -1, param = -1;
    double value = .5;
    int midiChannel = -1, midiCc = -1;
};
} // namespace

struct TrigUI::Impl {
    TrigUI& ui;
    Engine& engine;
    Host& host;
    std::filesystem::path base, project;
    std::unique_ptr<Snapshot> snap = std::make_unique<Snapshot>();
    bool playing = false, record = false, follow = true, fillKey = false, fillMouse = false;
    int dragKnob = -1, dragMacro = -1, dragHeader = -1, dragStartY = 0, dragStartX = 0, mouseX = 0, mouseY = 0;
    // v0.8: the last clicked step is edited on the TRIG page (no right-click needed).
    int focusStep = -1;
    bool dragMoved = false, lastKnobClean = false;
    double dragStart = 0;
    int paintStep = -1;
    bool paintValue = false;
    int lastParam = -1, lastTrack = -1;
    std::array<Macro, 8> macros{};
    int learnMacro = -1;
    std::unique_ptr<TrigTrack> trackClipboard;
    std::unique_ptr<TrigPattern> patternClipboard;
    int tickCount = 0;
    // v0.2: scenes, clipboards, undo.
    bool padMode = false;
    bool browserOpen = false;
    int browserTabIndex = 0, browserScroll = 0, browserSelected = -1, browserClickTick = -100;
    std::filesystem::path customFolder;
    std::vector<std::filesystem::path> browserFiles;
    bool sceneView = false;
    int editScene = -1;
    bool dragFader = false;
    int faderChannel = -1, faderCc = -1;
    bool learnFader = false;
    std::vector<std::pair<int, TrigStep>> stepClipboard;
    std::unique_ptr<std::array<TrigStep, 16>> pageClipboard;
    std::unique_ptr<TrigScene> sceneClipboard;
    // Undo covers the pattern and the sounds of its kit (PadEdits).
    struct UndoEntry {
        int sequence = 0;
        TrigPattern pattern;
        decltype(Snapshot::edits) edits;
    };
    std::vector<UndoEntry> undoStack, redoStack;
    std::unique_ptr<UndoEntry> committed;
    int committedSequence = -1;
    // v0.7: hold a step + wheel = lock, double-click = reset, hover help, repaint on change.
    int pressStep = -1;
    bool pressPending = false;
    int lastKnobClick = -1;
    std::chrono::steady_clock::time_point lastKnobTime{};
    std::string hover;
    bool repaintFlag = true;
    uint64_t lastSignature = 0;
    bool undoCheck = false, gestureOpen = false, gesturePushed = false;
    int lastChangeTick = -100;
    std::string lastGesture, gesture;
    Impl(TrigUI& owner, Engine& e, Host& h, std::filesystem::path dir) : ui(owner), engine(e), host(h), base(std::move(dir)) {
        loadSettings();
    }

    // ----- state helpers -----
    void refresh() {
        engine.snapshotTo(*snap, true);
        playing = snap->playing;
        if (undoCheck) {
            undoCheck = false;
            trackUndo();
        } else if (committedSequence != snap->sequence)
            commit();
    }
    // ----- undo: the sequencer data of the current pattern is versioned -----
    static bool sameStep(const TrigStep& a, const TrigStep& b) {
        if (a.trig != b.trig || a.note != b.note || a.velocity != b.velocity || a.length != b.length || a.probability != b.probability ||
            a.condition != b.condition || a.micro != b.micro || a.retrig != b.retrig || a.slide != b.slide || a.lockCount != b.lockCount)
            return false;
        for (int i = 0; i < a.lockCount; ++i)
            if (a.locks[size_t(i)].param != b.locks[size_t(i)].param || a.locks[size_t(i)].value != b.locks[size_t(i)].value) return false;
        return true;
    }
    static bool samePattern(const TrigPattern& a, const TrigPattern& b) {
        if (a.masterLength != b.masterLength || a.swing != b.swing || a.sceneA != b.sceneA || a.sceneB != b.sceneB) return false;
        for (int sc = 0; sc < TrigScenes; ++sc) {
            const auto& x = a.scenes[size_t(sc)];
            const auto& y = b.scenes[size_t(sc)];
            if (x.count != y.count) return false;
            for (int i = 0; i < x.count; ++i)
                if (x.locks[size_t(i)].track != y.locks[size_t(i)].track || x.locks[size_t(i)].param != y.locks[size_t(i)].param ||
                    x.locks[size_t(i)].value != y.locks[size_t(i)].value)
                    return false;
        }
        for (int t = 0; t < TrigTracks; ++t) {
            const auto& x = a.tracks[size_t(t)];
            const auto& y = b.tracks[size_t(t)];
            if (x.type != y.type || x.length != y.length || x.speed != y.speed || x.midiChannel != y.midiChannel ||
                x.defaultNote != y.defaultNote || x.defaultVelocity != y.defaultVelocity || x.defaultLength != y.defaultLength ||
                x.ccNumber != y.ccNumber || x.ccValue != y.ccValue || x.lfo.wave != y.lfo.wave || x.lfo.speed != y.lfo.speed ||
                x.lfo.mode != y.lfo.mode || x.lfo.destination != y.lfo.destination || x.lfo.depth != y.lfo.depth ||
                x.sendReverb != y.sendReverb || x.sendDelay != y.sendDelay || x.extra != y.extra || x.arpMode != y.arpMode ||
                x.arpSpeed != y.arpSpeed || x.arpOctaves != y.arpOctaves || x.arpGate != y.arpGate)
                return false;
            for (int i = 0; i < TrigMaxSteps; ++i)
                if (!sameStep(x.steps[size_t(i)], y.steps[size_t(i)])) return false;
        }
        return true;
    }
    static bool sameEdit(const PadEdit& a, const PadEdit& b) {
        if (a.start != b.start || a.end != b.end || a.gain != b.gain || a.semitones != b.semitones || a.fadeMs != b.fadeMs ||
            a.pan != b.pan || a.mute != b.mute || a.attack != b.attack || a.decay != b.decay || a.sustain != b.sustain ||
            a.release != b.release)
            return false;
        if (a.loopSync != b.loopSync || a.sourceBpm != b.sourceBpm || a.samplePlay != b.samplePlay || a.layerPlay != b.layerPlay ||
            a.chokeGroup != b.chokeGroup || a.insertsBypass != b.insertsBypass)
            return false;
        for (int s = 0; s < InsertSlots; ++s) {
            const auto& x = a.inserts[size_t(s)];
            const auto& y = b.inserts[size_t(s)];
            if (x.effect != y.effect || x.bypass != y.bypass || x.parameters != y.parameters) return false;
        }
        return true;
    }
    bool sameEdits(const decltype(Snapshot::edits)& a, const decltype(Snapshot::edits)& b) const {
        for (size_t i = 0; i < a.size(); ++i)
            if (!sameEdit(a[i], b[i])) return false;
        return true;
    }
    void fillEntry(UndoEntry& entry) const {
        entry.sequence = snap->sequence;
        entry.pattern = pattern();
        entry.edits = snap->edits;
    }
    void commit() {
        committed = std::make_unique<UndoEntry>();
        fillEntry(*committed);
        committedSequence = snap->sequence;
    }
    void trackUndo() {
        if (!committed || committedSequence != snap->sequence) {
            commit();
            return;
        }
        if (samePattern(committed->pattern, pattern()) && sameEdits(committed->edits, snap->edits)) return;
        const bool coalesce = (gestureOpen && gesturePushed) ||
                              (!gestureOpen && !gesture.empty() && gesture == lastGesture && tickCount - lastChangeTick < 20);
        if (!coalesce) {
            undoStack.push_back(std::move(*committed));
            if (undoStack.size() > 64) undoStack.erase(undoStack.begin());
            redoStack.clear();
        }
        if (gestureOpen) gesturePushed = true;
        lastGesture = gesture;
        lastChangeTick = tickCount;
        commit();
    }
    void undo(bool redo) {
        auto& from = redo ? redoStack : undoStack;
        auto& to = redo ? undoStack : redoStack;
        if (from.empty()) {
            status(redo ? "Rien à rétablir." : "Rien à annuler.");
            return;
        }
        refresh();
        auto entry = std::make_unique<UndoEntry>(std::move(from.back()));
        from.pop_back();
        if (entry->sequence != snap->sequence) {
            engine.selectSequence(entry->sequence);
            refresh();
        }
        to.emplace_back();
        fillEntry(to.back());
        engine.trigSetPattern(entry->sequence, entry->pattern);
        ui.latched.clear();
        for (int pad = 0; pad < int(entry->edits.size()); ++pad)
            if (!sameEdit(entry->edits[size_t(pad)], snap->edits[size_t(pad)])) engine.setEdit(pad, entry->edits[size_t(pad)]);
        engine.snapshotTo(*snap);
        commit();
        ui.dirty = true;
        updateTitle();
        status(redo ? "Rétabli." : "Annulé (Ctrl+Y pour rétablir).");
    }
    const TrigPattern& pattern() const { return snap->sequences[snap->sequence].trig; }
    const TrigTrack& track(int t) const { return pattern().tracks[std::clamp(t, 0, TrigTracks - 1)]; }
    const TrigTrack& current() const { return track(ui.selectedTrack); }
    bool isMidi(int t) const { return track(t).type == TrigTrackType::Midi; }
    void changed() {
        ui.dirty = true;
        undoCheck = true;
        updateTitle();
    }
    void updateTitle() {
        host.setTitle("KINETAKT — " + (project.empty() ? std::string("Reinitialiser le sequencage") : project.filename().u8string()) +
                      (ui.dirty ? " *" : ""));
    }
    std::string trackName(int t) const {
        if (isMidi(t)) return "MIDI · canal " + std::to_string(track(t).midiChannel + 1);
        const auto& name = snap->names[t];
        return name.empty() ? "Vide" : name;
    }
    int pages() const { return (current().length + 15) / 16; }
    // Audio: TRIG, SRC, FILTRE, AMP, FX1–FX4, LFO, FX COMMUNS. MIDI: TRIG, NOTES, CC MIDI, LFO, FX COMMUNS.
    static constexpr int PageSrc = 1, PageFilter = 2, PageAmp = 3, PageFx = 4, PageNotes = 1, PageCc = 2;
    int lfoPage(int t) const { return isMidi(t) ? 3 : PageFx + InsertSlots; }
    int sharedPage(int t) const { return lfoPage(t) + 1; }
    bool fxPage() const { return !isMidi(ui.selectedTrack) && ui.page >= PageFx && ui.page < PageFx + InsertSlots; }
    int fxSlot() const { return ui.page - PageFx; }
    static bool paramFits(bool midi, int param) {
        return midi ? (trigIsCc(param) || trigIsChordNote(param)) : param >= TrigPitch && param <= TrigPan;
    }
    // Keeps the LFO page when the track type changes; falls back to TRIG otherwise.
    void fixPage(bool wasLfo, bool wasShared = false) {
        if (wasLfo)
            ui.page = lfoPage(ui.selectedTrack);
        else if (wasShared)
            ui.page = sharedPage(ui.selectedTrack);
        else if (ui.page >= int(pageNames().size()) || (isMidi(ui.selectedTrack) && ui.page > 2))
            ui.page = 0;
    }
    void selectTrack(int t) {
        if (t != ui.selectedTrack) focusStep = -1;
        t = std::clamp(t, 0, TrigTracks - 1);
        const bool wasLfo = ui.page == lfoPage(ui.selectedTrack), wasShared = ui.page == sharedPage(ui.selectedTrack);
        if (t != ui.selectedTrack) ui.latched.clear();
        ui.selectedTrack = t;
        engine.selectTrack(t);
        ui.stepPage = std::min(ui.stepPage, std::max(0, pages() - 1));
        fixPage(wasLfo, wasShared);
    }
    void setType(int t, TrigTrackType type) {
        const bool wasLfo = ui.page == lfoPage(t), wasShared = ui.page == sharedPage(t);
        TrigTrack config = track(t);
        config.type = type;
        engine.trigSetTrackConfig(t, config);
        changed();
        refresh();
        fixPage(wasLfo, wasShared);
    }
    std::vector<std::string> pageNames() const {
        if (isMidi(ui.selectedTrack)) return {"TRIG", "NOTES", "MACROS", "LFO"};
        std::vector<std::string> names = {"TRIG", "SRC", "—", "AMP"};
        for (int slot = 0; slot < InsertSlots; ++slot) names.push_back("—");
        names.push_back("LFO");

        return names;
    }
    const TrigStep* firstLatched() const { return ui.latched.empty() ? nullptr : &current().steps[size_t(ui.latched.front())]; }
    // Steps edited by the TRIG page: the selection (right-click), otherwise the last clicked step.
    std::vector<int> fieldTargets() const {
        if (!ui.latched.empty()) return ui.latched;
        if (focusStep >= 0 && focusStep < current().length) return {focusStep};
        return {};
    }
    const TrigStep* fieldStep() const {
        const auto targets = fieldTargets();
        return targets.empty() ? nullptr : &current().steps[size_t(targets.front())];
    }

    // ----- knobs -----
    std::vector<Knob> knobs() const {
        std::vector<Knob> result(8);
        const int t = ui.selectedTrack;
        const auto& tr = current();
        const TrigStep* step = firstLatched();
        const TrigStep* fieldSt = fieldStep();
        auto field = [&](int slot, Field f, const std::string& label) {
            const TrigStep* step = fieldSt;
            Knob& k = result[size_t(slot)];
            k.kind = 2;
            k.id = int(f);
            k.label = label;
            k.enabled = true;
            int value = 0, minimum = 0, maximum = 1;
            std::string text;
            switch (f) {
            case Field::Note:
                minimum = 0;
                maximum = 127;
                value = step ? (step->note >= 0 ? step->note : tr.defaultNote) : tr.defaultNote;
                text = noteName(value);
                if (!isMidi(t)) {
                    k.enabled = false;
                    text = "SRC → PITCH";
                }
                break;
            case Field::Velocity:
                minimum = 1;
                maximum = 127;
                value = step ? step->velocity : tr.defaultVelocity;
                text = std::to_string(value);
                break;
            case Field::Length:
                minimum = 1;
                maximum = 64;
                value = step ? step->length : tr.defaultLength;
                text = std::to_string(value) + (value > 1 ? " pas" : " pas");
                break;
            case Field::Probability:
                minimum = 0;
                maximum = 100;
                value = step ? step->probability : 100;
                text = std::to_string(value) + " %";
                k.enabled = step != nullptr;
                break;
            case Field::Condition:
                minimum = 0;
                maximum = trigConditionCount() - 1;
                value = step ? step->condition : 0;
                text = trigConditionName(value);
                k.enabled = step != nullptr;
                break;
            case Field::Micro:
                minimum = -23;
                maximum = 23;
                value = step ? step->micro : 0;
                {
                    char buffer[16];
                    std::snprintf(buffer, sizeof(buffer), "%+d/24", value);
                    text = value == 0 ? "0" : buffer;
                }
                k.enabled = step != nullptr;
                break;
            case Field::Retrig:
                minimum = 1;
                maximum = 8;
                value = step ? step->retrig : 1;
                text = "x" + std::to_string(value);
                k.enabled = step != nullptr;
                break;
            case Field::Slide:
                minimum = 0;
                maximum = 1;
                value = step && step->slide ? 1 : 0;
                text = value ? "OUI" : "NON";
                k.enabled = step != nullptr;
                break;
            default: break;
            }
            k.value = maximum > minimum ? double(value - minimum) / (maximum - minimum) : 0;
            k.display = k.enabled ? text : "—";
        };
        auto param = [&](int slot, int id) {
            Knob& k = result[size_t(slot)];
            k.kind = 1;
            k.id = id;
            k.enabled = true;
            const PadEdit& edit = snap->edits[t];
            double base = trigTrackBase(edit, tr, id);
            k.label = trigParamName(id, &edit);
            if (trigIsCc(id)) {
                k.ccSlot = id - TrigCcFirst;
                k.label = "MACRO " + std::to_string(k.ccSlot + 1);
                k.ccSlot = -1;
            }
            double value = base;
            if (editScene >= 0) {
                const auto& sc = pattern().scenes[size_t(editScene)];
                const int at = sc.find(t, id);
                if (at >= 0) {
                    value = sc.locks[size_t(at)].value / double(TrigLockResolution);
                    k.scene = true;
                }
            } else if (step) {
                const int index = step->findLock(id);
                if (index >= 0) {
                    value = step->locks[size_t(index)].value / double(TrigLockResolution);
                    k.locked = true;
                }
            }
            k.value = value;
            k.display = trigParamDisplay(id, value);
            if (id == TrigSample) {
                const int slot = int(std::lround(value * PoolSize));
                if (slot > 0) {
                    const auto& path = snap->poolNames[size_t(slot)];
                    k.display = path.empty() ? "(vide)" : std::filesystem::u8path(path).stem().u8string().substr(0, 16);
                }
            }
            if (trigIsCc(id) && !k.locked && tr.ccValue[size_t(id - TrigCcFirst)] < 0) k.display = "—";
        };
        if (ui.page == 0) {
            field(0, Field::Note, "NOTE");
            field(1, Field::Velocity, "VÉLOCITÉ");
            field(2, Field::Length, "LONGUEUR");
            field(3, Field::Probability, "PROBABILITÉ");
            field(4, Field::Condition, "CONDITION");
            field(5, Field::Micro, "MICRO");
            field(6, Field::Retrig, "RETRIG");
            field(7, Field::Slide, "SLIDE");
        } else if (ui.page == lfoPage(t)) {
            const auto& lfo = tr.lfo;
            const auto dests = lfoDestinations(t);
            int destIndex = 0;
            for (size_t i = 0; i < dests.size(); ++i)
                if (dests[i] == int(lfo.destination)) destIndex = int(i);
            auto lf = [&](int slot, int id, const std::string& label, int value, int minimum, int maximum, const std::string& text) {
                Knob& k = result[size_t(slot)];
                k.kind = 3;
                k.id = id;
                k.label = label;
                k.enabled = true;
                k.value = maximum > minimum ? double(value - minimum) / (maximum - minimum) : 0;
                k.display = text;
            };
            lf(0, 0, "FORME", lfo.wave, 0, LfoWaves - 1, trigLfoWaveName(lfo.wave));
            lf(1, 1, "CYCLE", lfo.speed, 0, TrigLfoSpeeds - 1, trigLfoSpeedName(lfo.speed));
            lf(2, 2, "PROFONDEUR", lfo.depth, -100, 100, (lfo.depth > 0 ? "+" : "") + std::to_string(int(lfo.depth)));
            lf(3, 3, "DESTINATION", destIndex, 0, int(dests.size()) - 1,
               destIndex == 0 ? "aucune"
                              : trigParamName(dests[size_t(destIndex)], &snap->edits[t]) +
                                    (trigIsCc(dests[size_t(destIndex)])
                                         ? " (" + std::to_string(tr.ccNumber[size_t(dests[size_t(destIndex)] - TrigCcFirst)]) + ")"
                                         : ""));
            lf(4, 4, "MODE", lfo.mode, 0, LfoModes - 1, trigLfoModeName(lfo.mode));
            Knob& out = result[5];
            out.kind = 4;
            out.label = "SORTIE";
            out.enabled = true;
            out.value = (snap->trigLfo[t] + 1.) / 2.;
            char text[16];
            std::snprintf(text, sizeof(text), "%+.2f", snap->trigLfo[t]);
            out.display = text;
        } else if (ui.page == sharedPage(t)) {
            const auto& fx = snap->sendFx;
            auto pct = [](double v) { return std::to_string(int(std::lround(v * 100))) + " %"; };
            auto sf = [&](int slot, const std::string& label, double v, const std::string& text) {
                Knob& k = result[size_t(slot)];
                k.kind = 5;
                k.id = slot;
                k.label = label;
                k.enabled = true;
                k.value = std::clamp(v, 0., 1.);
                k.display = text;
            };
            sf(0, "RÉV · DÉCLIN", fx.reverbDecay, pct(fx.reverbDecay));
            sf(1, "RÉV · TAILLE", fx.reverbSize, pct(fx.reverbSize));
            sf(2, "RÉV · TIMBRE", fx.reverbTone, pct(fx.reverbTone));
            sf(3, "RÉV · RETOUR", fx.reverbReturn, pct(fx.reverbReturn));
            sf(4, "DLY · TEMPS", fx.delayDivision / double(DelayDivisions - 1), delayDivisionName(fx.delayDivision));
            sf(5, "DLY · RÉINJ.", fx.delayFeedback / .95, pct(fx.delayFeedback));
            sf(6, "DLY · TIMBRE", fx.delayTone, pct(fx.delayTone));
            sf(7, "DLY · RETOUR", fx.delayReturn, pct(fx.delayReturn));
        } else if (isMidi(t) && ui.page == PageNotes) {
            param(0, TrigNote2);
            param(1, TrigNote3);
            param(2, TrigNote4);
            auto arp = [&](int slot, int id, const std::string& label, int value, int count, const std::string& text) {
                Knob& k = result[size_t(slot)];
                k.kind = 6;
                k.id = id;
                k.label = label;
                k.enabled = true;
                k.value = count > 1 ? value / double(count - 1) : 0;
                k.display = text;
            };
            arp(4, 0, "ARP · MODE", tr.arpMode, ArpModes, arpModeName(tr.arpMode));
            arp(5, 1, "ARP · VITESSE", tr.arpSpeed, ArpSpeeds, arpSpeedName(tr.arpSpeed));
            arp(6, 2, "ARP · OCTAVES", tr.arpOctaves - 1, 4, std::to_string(tr.arpOctaves));
            arp(7, 3, "ARP · LONG.", (tr.arpGate - 5) / 5, 20, std::to_string(tr.arpGate) + " %");
        } else if (isMidi(t)) {
            for (int c = 0; c < TrigMidiCcs; ++c) param(c, TrigCcFirst + c);
        } else if (ui.page == PageSrc) {
            param(0, TrigPitch);
            param(1, TrigStart);
            param(2, TrigEnd);
            param(3, TrigLevel);
            param(4, TrigPan);

        } else if (ui.page == PageFilter) {
            param(0, TrigFilterFreq);
            param(1, TrigFilterReso);
            param(2, TrigFilterType);
            param(3, TrigFilterDepth);
            param(4, TrigFilterAttack);
            param(5, TrigFilterDecay);
            param(6, TrigFilterSustain);
            param(7, TrigFilterRelease);
        } else if (ui.page == PageAmp) {
            param(0, TrigAttack);
            param(1, TrigDecay);
            param(2, TrigSustain);
            param(3, TrigRelease);

        } else {
            const int slot = fxSlot();
            const auto effect = snap->edits[t].inserts[size_t(slot)].effect;
            const int count = std::min(6, insertParameterCount(effect));
            for (int p = 0; p < count; ++p) param(p, trigFxParam(slot, p));
        }
        return result;
    }
    static int fieldRange(Field f, int& minimum) {
        switch (f) {
        case Field::Note: minimum = 0; return 127;
        case Field::Velocity: minimum = 1; return 127;
        case Field::Length: minimum = 1; return 64;
        case Field::Probability: minimum = 0; return 100;
        case Field::Condition: minimum = 0; return trigConditionCount() - 1;
        case Field::Micro: minimum = -23; return 23;
        case Field::Retrig: minimum = 1; return 8;
        case Field::Slide: minimum = 0; return 1;
        default: minimum = 0; return 1;
        }
    }
    std::vector<int> lfoDestinations(int t) const {
        std::vector<int> list{int(TrigLfoNone)};
        if (isMidi(t)) {
            for (int c = 0; c < TrigMidiCcs; ++c) list.push_back(TrigCcFirst + c);
            return list;
        }
        for (int param :
             {int(TrigPitch), int(TrigStart), int(TrigAttack),
              int(TrigDecay), int(TrigSustain), int(TrigRelease), int(TrigLevel), int(TrigPan)})
            list.push_back(param);
        for (int slot = 0; slot < InsertSlots; ++slot) {
            const auto effect = snap->edits[t].inserts[size_t(slot)].effect;
            const int count = std::min(6, insertParameterCount(effect));
            for (int p = 0; p < count; ++p) list.push_back(trigFxParam(slot, p));
        }
        return list;
    }
    static int lfoRange(int id, int& minimum, int destinations) {
        switch (id) {
        case 0: minimum = 0; return LfoWaves - 1;
        case 1: minimum = 0; return TrigLfoSpeeds - 1;
        case 2: minimum = -100; return 100;
        case 3: minimum = 0; return destinations - 1;
        case 4: minimum = 0; return LfoModes - 1;
        default: minimum = 0; return 0;
        }
    }
    void setLfoField(int id, int value) {
        const int t = ui.selectedTrack;
        const auto dests = lfoDestinations(t);
        int minimum = 0;
        const int maximum = lfoRange(id, minimum, int(dests.size()));
        value = std::clamp(value, minimum, maximum);
        TrigLfo lfo = current().lfo;
        switch (id) {
        case 0: lfo.wave = uint8_t(value); break;
        case 1: lfo.speed = uint8_t(value); break;
        case 2: lfo.depth = int8_t(value); break;
        case 3: lfo.destination = uint8_t(dests[size_t(value)]); break;
        case 4: lfo.mode = uint8_t(value); break;
        default: return;
        }
        engine.trigSetLfo(t, lfo);
        changed();
        refresh();
        if (id == 3 || id == 2)
            status(lfo.destination == TrigLfoNone ? "LFO sans destination."
                                                  : "LFO → " + trigParamName(lfo.destination, &snap->edits[t]) +
                                                        (lfo.depth == 0 ? " : monte la PROFONDEUR pour l'entendre." : ""));
    }
    static double paramResolution(int id) {
        if (id == TrigPitch) return 48;
        if (id == TrigFilterType) return FilterTypes - 1;
        if (id == TrigSample) return PoolSize;
        if (trigIsChordNote(id)) return 49;
        if (trigIsCc(id)) return 127;
        return 100;
    }
    void setShared(int id, double v) {
        v = std::clamp(v, 0., 1.);
        SendFx fx = snap->sendFx;
        switch (id) {
        case 0: fx.reverbDecay = v; break;
        case 1: fx.reverbSize = v; break;
        case 2: fx.reverbTone = v; break;
        case 3: fx.reverbReturn = v; break;
        case 4: fx.delayDivision = int(std::lround(v * (DelayDivisions - 1))); break;
        case 5: fx.delayFeedback = v * .95; break;
        case 6: fx.delayTone = v; break;
        case 7: fx.delayReturn = v; break;
        default: return;
        }
        engine.setSendFx(fx);
        changed();
        refresh();
    }
    // Sets a lockable parameter: locks on latched steps, otherwise the sound itself.
    void setParam(int t, int id, double v, bool allowLocks = true) {
        v = std::clamp(v, 0., 1.);
        lastParam = id;
        lastTrack = t;
        if (allowLocks && editScene >= 0) {
            if (engine.trigSetSceneValue(editScene, t, id, v))
                status("SCÈNE " + std::to_string(editScene + 1) + " : T" + std::to_string(t + 1) + " " +
                       trigParamName(id, &snap->edits[t]) + " = " + trigParamDisplay(id, v));
            else
                status("La scène est pleine (64 valeurs).");
        } else if (allowLocks && t == ui.selectedTrack && !ui.latched.empty()) {
            if (id >= TrigFxFirst && id < TrigCcFirst) {
                const int slot = (id - TrigFxFirst) / 6;
                if (snap->edits[t].inserts[size_t(slot)].bypass) engine.setInsertBypass(t, slot, false);
            }
            bool full = false;
            for (int s : ui.latched)
                if (!engine.trigSetLock(t, s, id, v)) full = true;
            status(full ? "Un pas a déjà 8 locks : supprime-en un avant d'en ajouter."
                        : "LOCK " + trigParamName(id, &snap->edits[t]) + " = " + trigParamDisplay(id, v) + " sur " +
                              std::to_string(ui.latched.size()) + " pas.");
        } else if (id < TrigFxFirst) {
            PadEdit edit = snap->edits[t];
            trigParamApply(edit, id, v);
            engine.setEdit(t, edit);
        } else if (id < TrigCcFirst) {
            const int slot = (id - TrigFxFirst) / 6;
            if (snap->edits[t].inserts[size_t(slot)].bypass) {
                engine.setInsertBypass(t, slot, false);
                status("FX" + std::to_string(slot + 1) + " activé.");
            }
            engine.setInsertParameter(t, slot, (id - TrigFxFirst) % 6, v);
        } else if (trigIsSend(id)) {
            TrigTrack config = track(t);
            (id == TrigSendReverb ? config.sendReverb : config.sendDelay) = int16_t(std::lround(v * TrigLockResolution));
            engine.trigSetTrackConfig(t, config);
            status(std::string(id == TrigSendReverb ? "Envoi réverbe" : "Envoi delay") + " de la piste " + std::to_string(t + 1) + " : " +
                   trigParamDisplay(id, v) + " · règle l'effet sur la page FX COMMUNS.");
        } else if (trigIsExtra(id)) {
            TrigTrack config = track(t);
            config.extra[size_t(id - TrigExtraFirst)] = int16_t(std::lround(v * TrigLockResolution));
            engine.trigSetTrackConfig(t, config);
        } else
            engine.trigSetCcBase(t, id - TrigCcFirst, int(std::lround(v * 127)));
        changed();
        refresh();
    }
    void addToPool(const std::string& path, bool assign) {
        std::string error;
        const int slot = engine.poolAdd(path, error);
        refresh();
        if (!slot) {
            status("Réserve : " + error);
            return;
        }
        if (assign) setParam(ui.selectedTrack, TrigSample, slot / double(PoolSize));
        status("« " + std::filesystem::u8path(path).stem().u8string() + " » est dans la réserve (n° " + std::to_string(slot) +
               "). Sélectionne des pas (clic droit) puis tourne SAMPLE pour le jouer sur ces pas seulement.");
    }
    void setArp(int id, int value) {
        TrigTrack config = current();
        switch (id) {
        case 0: config.arpMode = uint8_t(std::clamp(value, 0, ArpModes - 1)); break;
        case 1: config.arpSpeed = uint8_t(std::clamp(value, 0, ArpSpeeds - 1)); break;
        case 2: config.arpOctaves = uint8_t(std::clamp(value + 1, 1, 4)); break;
        default: config.arpGate = uint8_t(std::clamp(value * 5 + 5, 5, 100)); break;
        }
        engine.trigSetTrackConfig(ui.selectedTrack, config);
        changed();
        refresh();
        if (id == 0 && config.arpMode > 0)
            status("Arpégiateur : il joue les notes de l'accord (NOTE 2–4) pendant la longueur de chaque pas. Allonge les pas pour "
                   "l'entendre.");
    }
    static int arpCount(int id) { return id == 0 ? ArpModes : (id == 1 ? ArpSpeeds : (id == 2 ? 4 : 20)); }
    void setField(Field f, int value) {
        int minimum = 0;
        const int maximum = fieldRange(f, minimum);
        value = std::clamp(value, minimum, maximum);
        const int t = ui.selectedTrack;
        const auto targets = fieldTargets();
        if (!targets.empty()) {
            int placed = 0;
            for (int s : targets) {
                if (!current().steps[size_t(s)].trig && f != Field::Slide) {
                    engine.trigToggle(t, s); // an empty step gets a trig instead of ignoring the knob
                    refresh();
                    ++placed;
                }
                TrigStep st = current().steps[size_t(s)];
                switch (f) {
                case Field::Slide: st.slide = value != 0; break;
                case Field::Note: st.note = int8_t(value); break;
                case Field::Velocity: st.velocity = uint8_t(value); break;
                case Field::Length: st.length = uint8_t(value); break;
                case Field::Probability: st.probability = uint8_t(value); break;
                case Field::Condition: st.condition = uint8_t(value); break;
                case Field::Micro: st.micro = int8_t(value); break;
                case Field::Retrig: st.retrig = uint8_t(value); break;
                default: break;
                }
                engine.trigSetStep(t, s, st);
            }
            if (placed) status("Trig posé sur " + std::to_string(placed) + " pas vide(s) pour pouvoir le régler.");
        } else {
            TrigTrack config = current();
            if (f == Field::Note)
                config.defaultNote = uint8_t(value);
            else if (f == Field::Velocity)
                config.defaultVelocity = uint8_t(value);
            else if (f == Field::Length)
                config.defaultLength = uint8_t(value);
            else
                return;
            engine.trigSetTrackConfig(t, config);
        }
        changed();
        refresh();
    }
    void knobDelta(int index, double units) {
        const auto list = knobs();
        if (index < 0 || index >= int(list.size())) return;
        const auto& k = list[size_t(index)];
        if (!k.enabled || !k.kind) return;
        if (k.kind == 4) return;
        if (atLimit(k, units)) return;
        if (k.kind == 6) {
            const int value = int(std::lround(k.value * (arpCount(k.id) - 1)));
            setArp(k.id, value + (units > 0 ? 1 : -1));
            return;
        }
        if (k.kind == 5) {
            if (k.id == 4)
                setShared(4, (snap->sendFx.delayDivision + int(units)) / double(DelayDivisions - 1));
            else
                setShared(k.id, k.value + units / 100.);
            return;
        }
        if (k.kind == 3) {
            int minimum = 0;
            const int maximum = lfoRange(k.id, minimum, int(lfoDestinations(ui.selectedTrack).size()));
            const int value = int(std::lround(minimum + k.value * (maximum - minimum)));
            setLfoField(k.id, value + int(units));
            return;
        }
        if (k.kind == 2) {
            int minimum = 0;
            const int maximum = fieldRange(Field(k.id), minimum);
            const int value = int(std::lround(minimum + k.value * (maximum - minimum)));
            setField(Field(k.id), value + int(units));
        } else
            setParam(ui.selectedTrack, k.id, k.value + units / paramResolution(k.id));
    }
    // Pushing a knob past its end says so in the status bar instead of doing nothing silently.
    bool atLimit(const Knob& k, double direction) {
        if (direction > 0 && k.value >= .999) {
            status(k.label + " est déjà au maximum (" + k.display + ") : tourne dans l'autre sens.");
            return true;
        }
        if (direction < 0 && k.value <= .001) {
            status(k.label + " est déjà au minimum (" + k.display + ") : tourne dans l'autre sens.");
            return true;
        }
        return false;
    }
    void knobAbsolute(int index, double start, int pixels, bool fine) {
        const auto list = knobs();
        if (index < 0 || index >= int(list.size())) return;
        const auto& k = list[size_t(index)];
        if (!k.enabled || !k.kind) return;
        const double raw = start + pixels / (fine ? 800. : 200.);
        if ((raw > 1 || raw < 0) && atLimit(k, raw > 1 ? 1 : -1)) return;
        const double v = std::clamp(raw, 0., 1.);
        if (k.kind == 4) return;
        if (k.kind == 5) {
            setShared(k.id, v);
            return;
        }
        if (k.kind == 6) {
            setArp(k.id, int(std::lround(v * (arpCount(k.id) - 1))));
            return;
        }
        if (k.kind == 3) {
            int minimum = 0;
            const int maximum = lfoRange(k.id, minimum, int(lfoDestinations(ui.selectedTrack).size()));
            setLfoField(k.id, int(std::lround(minimum + v * (maximum - minimum))));
            return;
        }
        if (k.kind == 2) {
            int minimum = 0;
            const int maximum = fieldRange(Field(k.id), minimum);
            setField(Field(k.id), int(std::lround(minimum + v * (maximum - minimum))));
        } else {
            double value = v;
            if (k.id == TrigPitch || trigIsCc(k.id)) {
                const double r = paramResolution(k.id);
                value = std::round(v * r) / r;
            }
            setParam(ui.selectedTrack, k.id, value);
        }
    }
    // First launch: the 8 macros already do something on the demo kit.
    void defaultMacros() {
        for (const auto& m : macros)
            if (m.track >= 0) return;
        const std::pair<int, int> defaults[8] = {{0, TrigPitch},      {0, TrigDecay},       {1, TrigDecay},     {2, TrigDecay},
                                                 {1, TrigSendReverb}, {12, TrigFilterFreq}, {4, TrigSendDelay}, {12, TrigDecay}};
        for (int i = 0; i < 8; ++i) {
            auto& m = macros[size_t(i)];
            m.track = defaults[i].first;
            m.param = defaults[i].second;
            m.value = trigTrackBase(snap->edits[size_t(m.track)], track(m.track), m.param);
        }
        saveSettings();
    }
    void setMacro(int index, double value) {
        auto& m = macros[size_t(index)];
        m.value = std::clamp(value, 0., 1.);
        if (m.track < 0 || m.param < 0) {
            status("M" + std::to_string(index + 1) + " n'est pas assignée : touche un potard, puis clic droit sur la macro.");
            return;
        }
        setParam(m.track, m.param, m.value, false);
    }

    // ----- status / settings -----
    void status(const std::string& text) { ui.status = text; }
    std::filesystem::path settingsPath() const { return base / "KINETAKT-settings.txt"; }
    void saveSettings() {
        std::ofstream f(settingsPath().u8string(), std::ios::trunc);
        if (!f) return;
        f << "TRIGSETTINGS 1\n";
        for (const auto& m : macros)
            f << "M " << m.track << ' ' << m.param << ' ' << m.value << ' ' << m.midiChannel << ' ' << m.midiCc << '\n';
        f << "PADS " << padMode << '\n';
        f << "FOLLOW " << follow << '\n';
        f << "FADER " << faderChannel << ' ' << faderCc << '\n';
        if (!customFolder.empty()) f << "FOLDER " << customFolder.u8string() << '\n';
    }
    void loadSettings() {
        std::error_code ec;
        const auto path = std::filesystem::exists(settingsPath(), ec) ? settingsPath() : base / "ELEKTAKT-settings.txt"; // before 0.7.1
        std::ifstream f(path.u8string());
        std::string tag;
        int version = 0;
        if (!f || !(f >> tag >> version) || tag != "TRIGSETTINGS") return;
        for (auto& m : macros) {
            Macro parsed;
            if (!(f >> tag >> parsed.track >> parsed.param >> parsed.value >> parsed.midiChannel >> parsed.midiCc) || tag != "M") return;
            if (parsed.track >= TrigTracks || parsed.param >= TrigParamCount) parsed = Macro{};
            m = parsed;
        }
        int value = 1;
        if (f >> tag >> value && tag == "PADS") {
            padMode = value != 0;
            f >> tag >> value;
        }
        if (tag == "FOLLOW") follow = value != 0;
        int channel = -1, cc = -1;
        if (f >> tag >> channel >> cc && tag == "FADER") {
            faderChannel = channel;
            faderCc = std::clamp(cc, -1, 127);
        }
        std::string line;
        while (std::getline(f, line))
            if (line.rfind("FOLDER ", 0) == 0) customFolder = std::filesystem::u8path(line.substr(7));
    }

    // ----- project -----
    bool saveProject(bool ask) {
        auto path = project;
        if (ask || path.empty()) {
            const auto chosen = host.savePath("Enregistrer le projet KINETAKT", "project",
                                              project.empty() ? "projet.kinetakt" : project.filename().u8string());
            if (chosen.empty()) return false;
            path = std::filesystem::u8path(chosen);
            if (path.extension() != ".kinetakt") {
                if (path.extension() == ".elektakt") path.replace_extension();
                path += ".kinetakt";
            }
        }
        std::string error;
        if (!engine.save(path.u8string(), error)) {
            status("Enregistrement impossible : " + error);
            return false;
        }
        project = path;
        ui.dirty = false;
        updateTitle();
        status("Projet enregistré : " + path.filename().u8string());
        return true;
    }
    bool confirmDiscard() {
        if (!ui.dirty) return true;
        return host.confirm("Le projet a des modifications non enregistrées. Les abandonner ?");
    }
    void openProject(const std::string& kind) {
        if (!confirmDiscard()) return;
        const auto chosen = host.openPath(kind == "kick" ? "Importer un projet KICK" : "Ouvrir un projet KINETAKT", kind);
        if (chosen.empty()) return;
        host.stopAudio();
        std::string error;
        const bool ok = engine.open(chosen, error);
        host.startAudio();
        if (!ok) {
            status("Ouverture impossible : " + error);
            return;
        }
        project = kind == "kick" ? std::filesystem::path() : std::filesystem::u8path(chosen);
        ui.dirty = kind == "kick";
        ui.latched.clear();
        refresh();
        updateTitle();
        status(error.empty() ? (kind == "kick" ? "Projet KICK importé : ses pas sont devenus des trigs. Enregistre-le en .kinetakt."
                                               : "Projet ouvert : " + fileStem(chosen))
                             : error);
    }
    void newProject() {
        if (!confirmDiscard()) return;
        host.stopAudio();
        engine.resetProject();
        loadKit();
        host.startAudio();
        project.clear();
        ui.dirty = false;
        ui.latched.clear();
        ui.selectedTrack = 0;
        ui.page = 0;
        ui.stepPage = 0;
        refresh();
        updateTitle();
        status("Nouveau projet : kit de démonstration chargé, pattern vide.");
    }
    void loadKit() {
        static const char* files[16] = {"01-Kick.wav",   "02-Snare.wav",   "03-Closed-Hat.wav", "04-Open-Hat.wav",
                                        "05-Clap.wav",   "06-Low-Tom.wav", "07-Mid-Tom.wav",    "08-High-Tom.wav",
                                        "09-Rim.wav",    "10-Shaker.wav",  "11-Claves.wav",     "12-Cowbell.wav",
                                        "13-Bass-C.wav", "14-Bass-E.wav",  "15-Bass-G.wav",     "16-Chime.wav"};
        std::string error;
        for (int p = 0; p < 16; ++p) {
            const auto path = base / "demo-kit" / files[p];
            if (std::filesystem::exists(path)) engine.load(p, path.u8string(), error);
        }
    }
    // One WAV per audio track that has trigs (solo), plus the full mix.
    // ----- sound browser -----
    std::filesystem::path browserFolder() const {
        return browserTabIndex == 0 ? base / "demo-kit" : browserTabIndex == 1 ? base / "samples" : customFolder;
    }
    void scanBrowser() {
        browserFiles.clear();
        browserScroll = 0;
        browserSelected = -1;
        const auto folder = browserFolder();
        std::error_code ec;
        if (folder.empty() || !std::filesystem::is_directory(folder, ec)) return;
        for (auto it =
                 std::filesystem::recursive_directory_iterator(folder, std::filesystem::directory_options::skip_permission_denied, ec);
             it != std::filesystem::recursive_directory_iterator() && browserFiles.size() < 4000; it.increment(ec)) {
            if (ec) break;
            if (!it->is_regular_file(ec)) continue;
            auto ext = it->path().extension().u8string();
            for (auto& c : ext) c = char(std::tolower(static_cast<unsigned char>(c)));
            if (ext == ".wav") browserFiles.push_back(it->path());
        }
        std::sort(browserFiles.begin(), browserFiles.end());
    }
    void openBrowser() {
        browserOpen = true;
        scanBrowser();
        status("SONS : clic = écouter · double-clic ou CHARGER = mettre sur la piste " + std::to_string(ui.selectedTrack + 1) +
               " · Échap = fermer.");
    }
    void closeBrowser() {
        browserOpen = false;
        engine.stopPreview();
    }
    void loadSelected() {
        if (browserSelected < 0 || browserSelected >= int(browserFiles.size())) return;
        engine.stopPreview();
        loadSampleFile(ui.selectedTrack, browserFiles[size_t(browserSelected)].u8string());
    }
    void browserClick(int x, int y, bool right) {
        if (right) return;
        if (BrowserClose.in(x, y)) {
            closeBrowser();
            return;
        }
        if (BrowserLoad.in(x, y)) {
            loadSelected();
            return;
        }
        for (int i = 0; i < 3; ++i)
            if (browserTab(i).in(x, y)) {
                browserTabIndex = i;
                if (i == 2) {
                    const auto chosen = host.openPath("Choisis un WAV : son dossier sera parcouru", "wav");
                    if (!chosen.empty()) {
                        customFolder = std::filesystem::u8path(chosen).parent_path();
                        saveSettings();
                    }
                }
                scanBrowser();
                return;
            }
        if (BrowserResample.in(x, y)) {
            resample();
            return;
        }
        if (BrowserChop.in(x, y)) {
            chop(false);
            return;
        }
        if (y >= BrowserListY && y < BrowserListY + BrowserRows * BrowserRowH) {
            const int index = browserScroll + (y - BrowserListY) / BrowserRowH;
            if (index >= int(browserFiles.size())) return;
            if (index == browserSelected && tickCount - browserClickTick < 12) {
                loadSelected();
                return;
            }
            browserSelected = index;
            browserClickTick = tickCount;
            std::string error;
            if (!engine.preview(browserFiles[size_t(index)].u8string(), error))
                status("Écoute impossible : " + error);
            else
                status("Écoute : " + browserFiles[size_t(index)].filename().u8string() + " — double-clic ou CHARGER pour la piste " +
                       std::to_string(ui.selectedTrack + 1) + ".");
        }
    }
    void paintBrowser(Painter& p) {
        const auto& r = BrowserPanel;
        p.round(r.x, r.y, r.w, r.h, 12, Panel);
        p.roundFrame(r.x, r.y, r.w, r.h, 12, Orange, 2);
        static const char* tabs[3] = {"KIT DÉMO", "SAMPLES", "AUTRE DOSSIER…"};
        for (int i = 0; i < 3; ++i) button(p, browserTab(i), tabs[i], browserTabIndex == i, Orange, 12);
        button(p, BrowserLoad, "CHARGER SUR LA PISTE " + std::to_string(ui.selectedTrack + 1), false, Green, 12, browserSelected >= 0);
        button(p, BrowserClose, "FERMER", false, Blue, 12);
        const auto folder = browserFolder();
        p.text(r.x + 14, 66, r.w - 28, 30,
               folder.empty() ? "Aucun dossier : clique sur AUTRE DOSSIER et choisis un WAV dedans."
                              : folder.u8string() + " — " + std::to_string(browserFiles.size()) + " fichier(s) WAV",
               11, Muted, Align::Left);
        if (browserFiles.empty())
            p.text(r.x + 14, BrowserListY, r.w - 28, 40,
                   browserTabIndex == 1 ? "Le dossier samples est vide : rééchantillonne un pattern ou copie tes WAV dedans."
                                        : "Aucun WAV ici.",
                   14, Dim, Align::Left);
        for (int row = 0; row < BrowserRows; ++row) {
            const int index = browserScroll + row;
            if (index >= int(browserFiles.size())) break;
            const int y = BrowserListY + row * BrowserRowH;
            const bool selected = index == browserSelected;
            p.round(r.x + 10, y, r.w - 20, BrowserRowH - 3, 5, selected ? mix(Panel2, Orange, .35) : (row % 2 ? Panel : Panel2));
            std::error_code ec;
            auto rel = std::filesystem::relative(browserFiles[size_t(index)], folder, ec);
            const std::string name = ec ? browserFiles[size_t(index)].filename().u8string() : rel.u8string();
            p.text(r.x + 22, y, r.w - 60, BrowserRowH - 3, name, 13, selected ? White : Ink, Align::Left, selected);
        }
        if (int(browserFiles.size()) > BrowserRows) {
            const int h = BrowserRows * BrowserRowH;
            const int bar = std::max(30, h * BrowserRows / int(browserFiles.size()));
            const int pos = (h - bar) * browserScroll / std::max(1, int(browserFiles.size()) - BrowserRows);
            p.round(r.x + r.w - 14, BrowserListY + pos, 6, bar, 3, Dim);
        }
        button(p, BrowserResample, "RÉÉCHANTILLONNER LE PATTERN ICI", false, Red, 12);
        button(p, BrowserChop, "DÉCOUPER LE SAMPLE (CHOP)", false, Yellow, 12, !isMidi(ui.selectedTrack));
        p.text(r.x + 650, 860 - 50, r.w - 664, 36, "molette = défiler · glisse aussi un WAV depuis Windows sur une piste", 11, Muted,
               Align::Left);
    }
    // Renders the current pattern to samples/ and loads the result on the selected track.
    void resample() {
        const int cycles = askCycles();
        if (!cycles) return;
        const int t = ui.selectedTrack;
        std::error_code ec;
        std::filesystem::create_directories(base / "samples", ec);
        const auto stamp = std::to_string(
            std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count() % 1000000);
        const auto file = base / "samples" / std::filesystem::u8path("resample-" + patternName(snap->sequence) + "-" + stamp + ".wav");
        host.stopAudio();
        std::string error;
        const bool ok = engine.exportCurrentPatternWav(file.u8string(), error, cycles);
        host.startAudio();
        if (!ok) {
            status("Rééchantillonnage impossible : " + error);
            return;
        }
        if (isMidi(t)) setType(t, TrigTrackType::Audio);
        if (engine.load(t, file.u8string(), error)) {
            changed();
            refresh();
            if (browserOpen && browserTabIndex == 1) scanBrowser();
            status("Pattern rééchantillonné sur la piste " + std::to_string(t + 1) + " (" + file.filename().u8string() +
                   "). Utilise DÉCOUPER pour le jouer en tranches.");
        } else
            status("Fichier créé mais pas chargé : " + error);
    }
    // Chop: one trig per step, each playing the next slice of the sample (START/END locks).
    void chop(bool shuffled) {
        const int t = ui.selectedTrack;
        if (isMidi(t)) {
            status("Le découpage se fait sur une piste son.");
            return;
        }
        if (snap->names[t].empty()) {
            status("Charge d'abord un sample sur la piste.");
            return;
        }
        const int choice =
            host.popup({{"8 tranches"}, {"16 tranches"}, {"32 tranches"}, {"", false, true, true}, {"16 tranches, ordre au hasard"}});
        if (choice < 0) return;
        const int slices = choice == 0 ? 8 : choice == 2 ? 32 : 16;
        shuffled = shuffled || choice == 4;
        std::vector<int> order(static_cast<size_t>(slices));
        for (int i = 0; i < slices; ++i) order[size_t(i)] = i;
        if (shuffled) std::shuffle(order.begin(), order.end(), rng);
        TrigTrack config = current();
        if (config.length < slices) {
            config.length = uint8_t(std::min(slices, TrigMaxSteps));
            engine.trigSetTrackConfig(t, config);
        }
        for (int i = 0; i < slices && i < TrigMaxSteps; ++i) {
            TrigStep st;
            st.trig = true;
            st.velocity = current().defaultVelocity;
            st.length = 1;
            engine.trigSetStep(t, i, st);
            engine.trigSetLock(t, i, TrigStart, order[size_t(i)] / double(slices));
            engine.trigSetLock(t, i, TrigEnd, (order[size_t(i)] + 1) / double(slices));
        }
        changed();
        refresh();
        ui.latched.clear();
        status(std::to_string(slices) + " tranches posées sur les pas (locks START / END). Mélange-les avec GÉNÉRER ou Ctrl+Z.");
    }
    // Conditions like 1:4 or !1ST only play on later passes: let the user render several cycles.
    int askCycles() {
        const int choice = host.popup(
            {{"Durée : 1 cycle"}, {"Durée : 2 cycles"}, {"Durée : 4 cycles (conseillé avec des conditions)"}, {"Durée : 8 cycles"}});
        return choice < 0 ? 0 : (1 << choice);
    }
    void exportStems() {
        const int cycles = askCycles();
        if (!cycles) return;
        const auto chosen =
            host.savePath("Exporter les stems : choisis le dossier et le nom de base", "wav", patternName(snap->sequence) + ".wav");
        if (chosen.empty()) return;
        auto basePath = std::filesystem::u8path(chosen);
        const auto folder = basePath.parent_path();
        const auto stem = basePath.stem().u8string();
        std::array<bool, TrigTracks> wasMuted{}, wasSolo{};
        for (int u = 0; u < TrigTracks; ++u) {
            wasMuted[size_t(u)] = snap->sequences[snap->sequence].tracks[u].mute;
            wasSolo[size_t(u)] = snap->sequences[snap->sequence].tracks[u].solo;
        }
        std::vector<int> used;
        for (int t = 0; t < TrigTracks; ++t) {
            if (isMidi(t)) continue;
            bool any = false;
            for (const auto& st : track(t).steps) any = any || st.trig;
            if (any) used.push_back(t);
        }
        if (used.empty()) {
            status("Aucune piste son avec des trigs dans ce pattern.");
            return;
        }
        host.stopAudio();
        std::string error;
        int written = 0;
        auto clean = [](std::string name) {
            for (auto& c : name)
                if (c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|') c = '_';
            return name;
        };
        bool ok = engine.exportCurrentPatternWav((folder / std::filesystem::u8path(stem + "-mix.wav")).u8string(), error, cycles);
        if (ok) ++written;
        for (int t : used) {
            for (int u = 0; u < TrigTracks; ++u) { engine.setTrackSolo(u, u == t); }
            engine.setTrackMute(t, false);
            char number[8];
            std::snprintf(number, sizeof(number), "%02d", t + 1);
            const auto file = folder / std::filesystem::u8path(stem + "-T" + number + "-" + clean(trackName(t)) + ".wav");
            if (engine.exportCurrentPatternWav(file.u8string(), error, cycles))
                ++written;
            else
                ok = false;
        }
        for (int u = 0; u < TrigTracks; ++u) {
            engine.setTrackSolo(u, wasSolo[size_t(u)]);
            engine.setTrackMute(u, wasMuted[size_t(u)]);
        }
        host.startAudio();
        refresh();
        status(ok ? std::to_string(written) + " fichiers WAV exportés dans " + folder.filename().u8string() +
                        " (mix + une piste par son, 48 kHz / 24 bits)."
                  : "Export incomplet : " + error);
    }
    // ----- generator: euclidean / random / mutation / random locks -----
    std::mt19937 rng{uint32_t(std::chrono::steady_clock::now().time_since_epoch().count())};
    double random01() { return std::uniform_real_distribution<double>(0., 1.)(rng); }
    void writeSteps(const std::vector<TrigStep>& steps) {
        for (int i = 0; i < int(steps.size()); ++i) engine.trigSetStep(ui.selectedTrack, i, steps[size_t(i)]);
        changed();
        refresh();
    }
    TrigStep newTrig() {
        TrigStep st;
        st.trig = true;
        st.velocity = current().defaultVelocity;
        st.length = current().defaultLength;
        return st;
    }
    void generateMenu() {
        const int t = ui.selectedTrack;
        const int length = current().length;
        const bool canLock = lastParam >= 0 && lastTrack == t && lastParam != TrigPitch;
        const std::string lockName = canLock ? trigParamName(lastParam, &snap->edits[t]) : "(touche d'abord un potard de cette piste)";
        const int choice = host.popup({{"Euclidien : 3 coups"},
                                       {"Euclidien : 4 coups"},
                                       {"Euclidien : 5 coups"},
                                       {"Euclidien : 7 coups"},
                                       {"Euclidien : 9 coups"},
                                       {"Euclidien : 11 coups"},
                                       {"", false, true, true},
                                       {"Aléatoire léger (25 %)"},
                                       {"Aléatoire moyen (50 %)"},
                                       {"Aléatoire dense (75 %)"},
                                       {"", false, true, true},
                                       {"Muter : varier 20 % des pas"},
                                       {"Vélocités au hasard (humaniser)"},
                                       {"Accidents : probabilités et conditions au hasard"},
                                       {"Locks au hasard sur " + lockName, false, canLock},
                                       {"Hauteurs au hasard (gamme mineure)", false, !isMidi(t) || true},
                                       {"", false, true, true},
                                       {"Décaler la piste d'un pas →"},
                                       {"Décaler la piste d'un pas ←"},
                                       {"Inverser l'ordre des pas"},
                                       {"", false, true, true},
                                       {"Découpage : START / END", false, false}});
        if (choice < 0) return;
        std::vector<TrigStep> steps(current().steps.begin(), current().steps.begin() + length);
        static const int hits[6] = {3, 4, 5, 7, 9, 11};
        if (choice <= 5) {
            const int k = std::min(hits[choice], length);
            std::vector<TrigStep> out(static_cast<size_t>(length));
            for (int i = 0; i < length; ++i) {
                const bool on = ((i * k) % length) < k;
                out[size_t(i)] = on ? (steps[size_t(i)].trig ? steps[size_t(i)] : newTrig()) : TrigStep{};
                if (!on && steps[size_t(i)].lockCount && !steps[size_t(i)].trig) out[size_t(i)] = steps[size_t(i)];
            }
            writeSteps(out);
            status("Euclidien " + std::to_string(k) + " sur " + std::to_string(length) + " pas. Ctrl+Z si ça ne te plaît pas.");
        } else if (choice >= 7 && choice <= 9) {
            const double density = choice == 7 ? .25 : choice == 8 ? .5 : .75;
            for (auto& st : steps) {
                const bool on = random01() < density;
                if (on && !st.trig)
                    st = newTrig();
                else if (!on && st.trig)
                    st = TrigStep{};
            }
            writeSteps(steps);
            status("Pas tirés au hasard (" + std::to_string(int(density * 100)) + " %). Écoute, garde ou Ctrl+Z.");
        } else if (choice == 11) {
            int changes = std::max(1, length / 5);
            for (int n = 0; n < changes; ++n) {
                auto& st = steps[size_t(std::uniform_int_distribution<int>(0, length - 1)(rng))];
                if (st.trig)
                    st = TrigStep{};
                else
                    st = newTrig();
            }
            writeSteps(steps);
            status("Mutation : " + std::to_string(changes) + " pas changés.");
        } else if (choice == 12) {
            for (auto& st : steps)
                if (st.trig)
                    st.velocity = uint8_t(std::clamp(int(st.velocity) + std::uniform_int_distribution<int>(-30, 20)(rng), 20, 127));
            writeSteps(steps);
            status("Vélocités humanisées.");
        } else if (choice == 13) {
            for (auto& st : steps) {
                if (!st.trig) continue;
                const double r = random01();
                if (r < .25)
                    st.probability = uint8_t(std::uniform_int_distribution<int>(40, 90)(rng));
                else if (r < .40) {
                    static const int cycles[][2] = {{1, 2}, {2, 2}, {1, 3}, {1, 4}, {3, 4}, {4, 4}};
                    const auto& c = cycles[std::uniform_int_distribution<int>(0, 5)(rng)];
                    st.condition = uint8_t(trigConditionFromCycle(c[0], c[1]));
                } else if (r < .48)
                    st.retrig = uint8_t(std::uniform_int_distribution<int>(2, 4)(rng));
                else if (r < .55)
                    st.micro = int8_t(std::uniform_int_distribution<int>(-8, 8)(rng));
            }
            writeSteps(steps);
            status("Accidents semés : probabilités, cycles, retrigs et micro-décalages au hasard.");
        } else if (choice == 14 && canLock) {
            const double base = trigTrackBase(snap->edits[t], current(), lastParam);
            int written = 0;
            for (int i = 0; i < length; ++i)
                if (steps[size_t(i)].trig && random01() < .6) {
                    engine.trigSetLock(t, i, lastParam, std::clamp(base + (random01() - .5) * .8, 0., 1.));
                    ++written;
                }
            changed();
            refresh();
            status(std::to_string(written) + " locks de " + lockName + " tirés au hasard autour de la valeur actuelle.");
        } else if (choice == 15) {
            static const int minor[] = {0, 3, 5, 7, 10, 12};
            int written = 0;
            for (int i = 0; i < length; ++i) {
                if (!steps[size_t(i)].trig || random01() > .7) continue;
                const int semis = minor[std::uniform_int_distribution<int>(0, 5)(rng)];
                if (isMidi(t)) {
                    TrigStep st = steps[size_t(i)];
                    st.note = int8_t(std::clamp(int(current().defaultNote) + semis, 0, 127));
                    engine.trigSetStep(t, i, st);
                } else
                    engine.trigSetLock(t, i, TrigPitch, (semis + 24) / 48.);
                ++written;
            }
            changed();
            refresh();
            status(std::to_string(written) + " hauteurs tirées dans la gamme mineure.");
        } else if (choice >= 17 && choice <= 18) {
            std::vector<TrigStep> out(static_cast<size_t>(length));
            const int shift = choice == 17 ? 1 : length - 1;
            for (int i = 0; i < length; ++i) out[size_t((i + shift) % length)] = steps[size_t(i)];
            writeSteps(out);
            status("Piste décalée.");
        } else if (choice == 19) {
            std::reverse(steps.begin(), steps.end());
            writeSteps(steps);
            status("Pas inversés.");
        } else if (choice == 21) {
            chop(false);
            return;
        }
        ui.latched.clear();
    }
    void exportWav() {
        const int cycles = askCycles();
        if (!cycles) return;
        const auto chosen = host.savePath("Exporter le pattern en WAV", "wav", patternName(snap->sequence) + ".wav");
        if (chosen.empty()) return;
        host.stopAudio();
        std::string error;
        const bool ok = engine.exportCurrentPatternWav(chosen, error, cycles);
        host.startAudio();
        status(ok ? "WAV exporté (48 kHz / 24 bits, " + std::to_string(cycles) +
                        " cycle(s)) : " + std::filesystem::u8path(chosen).filename().u8string()
                  : "Export impossible : " + error);
    }

    // ----- menus -----
    void fileMenu() {
        const int choice = host.popup({{"Reinitialiser le sequencage"},
                                       {"Ouvrir un projet Modular…"},
                                       {"Enregistrer"},
                                       {"Enregistrer sous…"},
                                       {"", false, true, true},
                                       {"Import KICK indisponible dans Modular", false, false},
                                       {"", false, true, true},
                                       {"Sons : bibliotheque de Modular", false, false},
                                       {"Sons inclus dans le projet Modular", false, false},
                                       {"", false, true, true},
                                       {"WAV : utiliser le bounce de Modular", false, false},
                                       {"Stems : utiliser les pistes de Modular", false, false},
                                       {"", false, true, true},
                                       {"Fermer : bouton Rack", false, false}});
        switch (choice) {
        case 0: newProject(); break;
        case 1: openProject("project"); break;
        case 2: saveProject(false); break;
        case 3: saveProject(true); break;
        case 5: openProject("kick"); break;
        case 7: {
            const auto chosen = host.openPath("Charger un kit", "kit");
            if (chosen.empty()) break;
            std::string error;
            if (engine.openKit(chosen, (base / "samples").u8string(), error)) {
                changed();
                status("Kit chargé : " + fileStem(chosen));
            } else
                status("Kit illisible : " + error);
            break;
        }
        case 8: {
            const auto chosen = host.savePath("Enregistrer le kit", "kit", "kit.kickkit");
            if (chosen.empty()) break;
            std::string error;
            status(engine.saveKit(chosen, (base / "samples").u8string(), error) ? "Kit enregistré." : "Impossible : " + error);
            break;
        }
        case 10: exportWav(); break;
        case 11: exportStems(); break;
        case 13: host.quit(); break;
        default: break;
        }
    }
    void deviceMenu(const std::vector<std::string>& names, int current, const std::string& none, std::function<void(int)> select) {
        std::vector<MenuItem> items{{none, current < 0}};
        for (size_t i = 0; i < names.size(); ++i) items.push_back({names[i], int(i) == current});
        const int choice = host.popup(items);
        if (choice < 0) return;
        select(choice - 1);
    }
    void settingsMenu() {
        if (host.isPlugin()) {
            const int choice = host.popup({{"Sortie des pistes MIDI…"},
                                           {"", false, true, true},
                                           {"Notes reçues de Live : la piste sélectionnée en chromatique", !padMode},
                                           {"Notes reçues de Live : pads 36–51 → pistes 1–16", padMode},
                                           {"", false, true, true},
                                           {"Suivre la tête de lecture", follow}});
            if (choice == 0)
                deviceMenu(host.midiOutputs(), host.midiOutput(), "Aucune sortie MIDI", [&](int i) { host.selectMidiOutput(i); });
            else if (choice == 2 || choice == 3) {
                padMode = choice == 3;
                saveSettings();
            } else if (choice == 5) {
                follow = !follow;
                saveSettings();
            }
            return;
        }
        const int choice = host.popup({{"Audio : Options de Modular", false, false},
                                       {"MIDI : Options de Modular", false, false},
                                       {"Destinations fixes : audio 1–15, synthé 16", false, false},
                                       {"", false, true, true},
                                       {"Entrée MIDI : la piste sélectionnée en chromatique", !padMode},
                                       {"Entrée MIDI : pads, notes 36–51 → pistes 1–16 (MPK mini, LPD8…)", padMode},
                                       {"", false, true, true},
                                       {"Suivre la tête de lecture", follow}});
        if (choice == 0) {
            const auto outs = host.audioOutputs();
            std::vector<MenuItem> items{{"Sortie Windows par défaut", host.audioOutput() < 0}};
            for (size_t i = 0; i < outs.size(); ++i) items.push_back({outs[i], int(i) == host.audioOutput()});
            const int pick = host.popup(items);
            if (pick >= 0) host.selectAudioOutput(pick - 1);
        } else if (choice == 1)
            deviceMenu(host.midiInputs(), host.midiInput(), "Aucune entrée MIDI", [&](int i) { host.selectMidiInput(i); });
        else if (choice == 2)
            deviceMenu(host.midiOutputs(), host.midiOutput(), "Aucune sortie MIDI", [&](int i) { host.selectMidiOutput(i); });
        else if (choice == 4 || choice == 5) {
            padMode = choice == 5;
            saveSettings();
            status(padMode ? "Mode pads : notes 36 à 51 → pistes 1 à 16." : "Mode chromatique : ton clavier joue la piste sélectionnée.");
        } else if (choice == 7) {
            follow = !follow;
            saveSettings();
        }
    }
    void trackMenu(int t) {
        selectTrack(t);
        const bool midi = isMidi(t);
        const auto& seq = snap->sequences[snap->sequence];
        const int choice = host.popup({{"Piste audio Modular (1–15)", !midi, false},
                                       {"Synthé Modular (16)", midi, false},
                                       {"", false, true, true},
                                       {"Charger un sample…", false, !midi},
                                       {"Boucle / One-shot…", false, !midi},
                                       {"", false, true, true},
                                       {"Muet", seq.tracks[t].mute},
                                       {"Solo", seq.tracks[t].solo},
                                       {"", false, true, true},
                                       {"Copier la piste"},
                                       {"Coller la piste", false, trackClipboard != nullptr},
                                       {"Effacer les pas de la piste"},
                                       {"", false, true, true},
                                       {"Bounce : utiliser le panneau de Modular", false, false},
                                       {"Découpage : START / END", false, false},
                                       {"", false, true, true},
                                       {"Sortie audio de la piste…", false, !midi && host.outputCount() > 1}});
        TrigTrack config = current();
        switch (choice) {
        case 0: setType(t, TrigTrackType::Audio); break;
        case 1:
            setType(t, TrigTrackType::Midi);
            status("Piste " + std::to_string(t + 1) + " en MIDI : choisis la sortie MIDI dans Réglages (loopMIDI pour Ableton).");
            break;
        case 3: loadSample(t); break;
        case 4: {
            auto edit = snap->edits[size_t(t)];
            const int mode = host.popup({{"Boucle synchronisée, gate", edit.loopSync},
                                        {"One-shot entier", !edit.loopSync && edit.samplePlay == SamplePlayType::OneShot},
                                        {"One-shot avec gate", !edit.loopSync && edit.samplePlay != SamplePlayType::OneShot}});
            if (mode >= 0) {
                edit.loopSync = mode == 0;
                edit.samplePlay = mode == 1 ? SamplePlayType::OneShot : SamplePlayType::NoteOn;
                engine.setEdit(t, edit);
                changed();
            }
            break;
        }
        case 6:
            engine.setTrackMute(t, !seq.tracks[t].mute);
            changed();
            break;
        case 7:
            engine.setTrackSolo(t, !seq.tracks[t].solo);
            changed();
            break;
        case 9:
            trackClipboard = std::make_unique<TrigTrack>(current());
            status("Piste copiée.");
            break;
        case 10:
            if (trackClipboard) {
                engine.trigSetTrack(t, *trackClipboard);
                changed();
                status("Piste collée.");
            }
            break;
        case 11:
            engine.trigClearTrack(t);
            ui.latched.clear();
            changed();
            status("Pas de la piste effacés.");
            break;
        case 13: resample(); break;
        case 14: chop(false); break;
        case 16: outputMenu(t); break;
        default: break;
        }
        refresh();
    }
    void outputMenu(int t) {
        std::vector<MenuItem> items{{"Sortie principale (mix)", snap->trackOutput[size_t(t)] == 0}};
        for (int o = 1; o < host.outputCount(); ++o)
            items.push_back({"Sortie " + std::to_string(o + 1) + " (piste Ableton séparée)", snap->trackOutput[size_t(t)] == o});
        const int choice = host.popup(items);
        if (choice < 0) return;
        engine.setTrackOutput(t, choice);
        changed();
        refresh();
        status(choice == 0
                   ? "Piste " + std::to_string(t + 1) + " dans le mix principal."
                   : "Piste " + std::to_string(t + 1) + " → Sortie " + std::to_string(choice + 1) +
                         " : dans Live, crée une piste audio et choisis KINETAKT / Sortie " + std::to_string(choice + 1) + " en entrée.");
    }
    void channelMenu(int t) {
        std::vector<MenuItem> items;
        for (int c = 0; c < 16; ++c) items.push_back({"Canal " + std::to_string(c + 1), track(t).midiChannel == c});
        const int choice = host.popup(items);
        if (choice < 0) return;
        TrigTrack config = track(t);
        config.midiChannel = uint8_t(choice);
        engine.trigSetTrackConfig(t, config);
        changed();
        refresh();
    }
    void loadSample(int t) {
        const auto chosen = host.openPath("Charger un sample WAV", "wav");
        if (!chosen.empty()) loadSampleFile(t, chosen);
    }
    void loadSampleFile(int t, const std::string& path) {
        std::string error;
        if (isMidi(t)) {
            TrigTrack config = track(t);
            config.type = TrigTrackType::Audio;
            engine.trigSetTrackConfig(t, config);
        }
        if (engine.load(t, path, error)) {
            changed();
            status("Piste " + std::to_string(t + 1) + " : " + fileStem(path));
        } else
            status("WAV refusé : " + error);
        refresh();
    }
    // A page beyond the track length: make the track longer (empty, or repeating its steps).
    void extendMenu(int page) {
        const int length = current().length, target = (page + 1) * 16;
        const int choice = host.popup({{"La piste fait " + std::to_string(length) + " pas.", false, false},
                                       {"Allonger à " + std::to_string(target) + " pas (nouveaux pas vides)"},
                                       {"Allonger à " + std::to_string(target) + " pas en recopiant les pas existants"}});
        if (choice < 1) return;
        const TrigTrack before = current();
        setTrackLength(target);
        if (choice == 2)
            for (int s = length; s < target; ++s) engine.trigSetStep(ui.selectedTrack, s, before.steps[size_t(s % length)]);
        changed();
        refresh();
        ui.stepPage = page;
        status("Piste allongée à " + std::to_string(target) + " pas.");
    }
    void headerMenu(int which) {
        std::vector<MenuItem> items;
        std::vector<double> values;
        if (which == 0) {
            for (double v :
                 {70., 80., 90., 95., 100., 110., 115., 120., 122., 124., 126., 128., 130., 135., 140., 150., 160., 170., 174., 180.}) {
                values.push_back(v);
                char text[24];
                std::snprintf(text, sizeof(text), "%.0f BPM", v);
                items.push_back({text, std::abs(snap->tempo - v) < .05});
            }
        } else if (which == 1) {
            for (int v = 50; v <= 80; v += 2) {
                values.push_back(v);
                items.push_back(
                    {std::to_string(v) + " %" + (v == 50 ? "  (droit)" : (v == 66 ? "  (ternaire)" : "")), pattern().swing == v});
            }
        } else if (which == 2) {
            for (int v : {0, 8, 12, 16, 24, 32, 48, 64}) {
                values.push_back(v);
                items.push_back(
                    {v == 0 ? std::string("INF (chaque piste boucle seule)") : std::to_string(v) + " pas", pattern().masterLength == v});
            }
        } else {
            lengthMenu();
            return;
        }
        const int choice = host.popup(items);
        if (choice < 0) return;
        if (which == 0) engine.setTempo(values[size_t(choice)]);
        if (which == 1) engine.trigSetSwing(int(values[size_t(choice)]));
        if (which == 2) engine.trigSetMasterLength(int(values[size_t(choice)]));
        changed();
        refresh();
    }
    // A click (no drag) on some knobs opens the list of their values.
    bool knobMenu(int index) {
        const auto list = knobs();
        const auto& k = list[size_t(index)];
        if (!k.enabled) return false;
        std::vector<MenuItem> items;
        int current = 0;
        std::function<void(int)> apply;
        if (k.kind == 2 && Field(k.id) == Field::Condition) {
            const TrigStep* st = fieldStep();
            current = st ? st->condition : 0;
            for (int c = 0; c < trigConditionCount(); ++c)
                items.push_back({std::string(trigConditionName(c)) + conditionHelp(c), c == current});
            apply = [&](int c) { setField(Field::Condition, c); };
        } else if (k.kind == 3 && k.id == 3) {
            const auto dests = lfoDestinations(ui.selectedTrack);
            for (size_t i = 0; i < dests.size(); ++i)
                items.push_back({i == 0 ? std::string("aucune") : trigParamName(dests[i], &snap->edits[size_t(ui.selectedTrack)]),
                                 dests[i] == int(this->current().lfo.destination)});
            apply = [&](int c) {
                setLfoField(3, c);
                if (c > 0 && this->current().lfo.depth == 0) setLfoField(2, 50);
            };
        } else if (k.kind == 3 && (k.id == 0 || k.id == 1 || k.id == 4)) {
            const int count = k.id == 0 ? LfoWaves : (k.id == 1 ? TrigLfoSpeeds : LfoModes);
            const auto& lfo = this->current().lfo;
            const int value = k.id == 0 ? lfo.wave : (k.id == 1 ? lfo.speed : lfo.mode);
            for (int c = 0; c < count; ++c)
                items.push_back({k.id == 0 ? trigLfoWaveName(c) : (k.id == 1 ? trigLfoSpeedName(c) : trigLfoModeName(c)), c == value});
            const int id = k.id;
            apply = [&, id](int c) { setLfoField(id, c); };
        } else if (k.kind == 5 && k.id == 4) {
            for (int c = 0; c < DelayDivisions; ++c) items.push_back({delayDivisionName(c), c == snap->sendFx.delayDivision});
            apply = [&](int c) { setShared(4, c / double(DelayDivisions - 1)); };
        } else if (k.kind == 6 && k.id <= 1) {
            const int count = arpCount(k.id), value = int(std::lround(k.value * (count - 1)));
            for (int c = 0; c < count; ++c) items.push_back({k.id == 0 ? arpModeName(c) : arpSpeedName(c), c == value});
            const int id = k.id;
            apply = [&, id](int c) { setArp(id, c); };
        } else if (k.kind == 1 && k.id == TrigFilterType) {
            const int value = int(std::lround(k.value * (FilterTypes - 1)));
            for (int c = 0; c < FilterTypes; ++c) items.push_back({filterTypeName(c), c == value});
            apply = [&](int c) { setParam(ui.selectedTrack, TrigFilterType, c / double(FilterTypes - 1)); };
        } else if (k.kind == 1 && trigIsChordNote(k.id)) {
            static const std::pair<int, const char*> intervals[] = {
                {0, "— (pas de note)"}, {3, "+3  tierce mineure"}, {4, "+4  tierce majeure"},       {5, "+5  quarte"},
                {7, "+7  quinte"},      {9, "+9  sixte"},          {10, "+10  septième mineure"},   {11, "+11  septième majeure"},
                {12, "+12  octave"},    {14, "+14  neuvième"},     {-12, "−12  octave en dessous"}, {-5, "−5  quarte en dessous"}};
            bool on = false;
            const int current = trigChordOffset(k.value, on);
            for (const auto& [offset, name] : intervals) items.push_back({name, offset == 0 ? !on : (on && offset == current)});
            const int id = k.id;
            apply = [&, id](int c) {
                const int offset = intervals[size_t(c)].first;
                setParam(ui.selectedTrack, id, offset == 0 && c == 0 ? 0. : (offset + 25) / 49.);
            };
        } else if (k.kind == 1 && k.id == TrigSample) {
            // Sample lock: the track's own sample, or one of the project pool.
            const int value = int(std::lround(k.value * PoolSize));
            std::vector<int> slots{0};
            items.push_back({"Le sample de la piste", value == 0});
            for (int slot = 1; slot <= PoolSize; ++slot) {
                const auto& path = snap->poolNames[size_t(slot)];
                if (path.empty()) continue;
                slots.push_back(slot);
                items.push_back({std::to_string(slot) + " · " + std::filesystem::u8path(path).stem().u8string(), value == slot});
            }
            items.push_back({"Ajouter un WAV à la réserve…"});
            if (int(slots.size()) > 1) items.push_back({"Retirer de la réserve…"});
            apply = [&, slots](int c) {
                if (c < int(slots.size())) {
                    setParam(ui.selectedTrack, TrigSample, slots[size_t(c)] / double(PoolSize));
                    return;
                }
                if (c == int(slots.size())) {
                    const auto path = host.openPath("Ajouter un WAV à la réserve", "wav");
                    if (!path.empty()) addToPool(path, true);
                    return;
                }
                std::vector<MenuItem> remove;
                for (size_t i = 1; i < slots.size(); ++i)
                    remove.push_back(
                        {std::to_string(slots[i]) + " · " + std::filesystem::u8path(snap->poolNames[size_t(slots[i])]).stem().u8string()});
                const int r = host.popup(remove);
                if (r >= 0) {
                    engine.poolRemove(slots[size_t(r + 1)]);
                    changed();
                    refresh();
                }
            };
        } else
            return false;
        const int choice = host.popup(items);
        if (choice >= 0) apply(choice);
        return true;
    }
    static std::string conditionHelp(int condition) {
        const std::string name = trigConditionName(condition);
        if (condition == TrigCondNone) return "  (joue toujours)";
        if (name == "FILL") return "  (seulement avec FILL)";
        if (name == "!FILL") return "  (seulement sans FILL)";
        if (name == "1ST") return "  (premier passage seulement)";
        if (name == "!1ST") return "  (sauf le premier passage)";
        if (name == "PRE") return "  (si le trig précédent a joué)";
        if (name == "!PRE") return "  (si le trig précédent n'a pas joué)";
        if (name == "NEI") return "  (si la piste voisine a joué)";
        if (name == "!NEI") return "  (si la piste voisine n'a pas joué)";
        const auto colon = name.find(':');
        if (colon != std::string::npos) return "  (joue au passage " + name.substr(0, colon) + " sur " + name.substr(colon + 1) + ")";
        return "";
    }
    void lengthMenu() {
        static const int lengths[] = {4, 6, 8, 12, 16, 24, 32, 48, 64};
        std::vector<MenuItem> items;
        for (int l : lengths) items.push_back({std::to_string(l) + " pas", current().length == l});
        const int choice = host.popup(items);
        if (choice < 0) return;
        setTrackLength(lengths[choice]);
    }
    void setTrackLength(int length) {
        TrigTrack config = current();
        config.length = uint8_t(std::clamp(length, 1, TrigMaxSteps));
        engine.trigSetTrackConfig(ui.selectedTrack, config);
        ui.latched.erase(std::remove_if(ui.latched.begin(), ui.latched.end(), [&](int s) { return s >= config.length; }), ui.latched.end());
        changed();
        refresh();
        ui.stepPage = std::min(ui.stepPage, pages() - 1);
    }
    void speedMenu() {
        std::vector<MenuItem> items;
        for (int s = 0; s < TrigSpeeds; ++s) items.push_back({std::string("Vitesse ") + trigSpeedName(s), current().speed == s});
        const int choice = host.popup(items);
        if (choice < 0) return;
        TrigTrack config = current();
        config.speed = uint8_t(choice);
        engine.trigSetTrackConfig(ui.selectedTrack, config);
        changed();
        refresh();
    }
    void effectMenu(int slot) {
        const auto& catalog = insertEffectCatalog();
        std::vector<MenuItem> items{{"Aucun effet"}};
        const auto currentEffect = snap->edits[ui.selectedTrack].inserts[size_t(slot)].effect;
        for (const auto& info : catalog)
            items.push_back({std::string(info.category) + " · " + info.name +
                                 (info.effect == InsertEffect::Reverb ? "   (lourd : préfère l'ENVOI RÉVERBE)" : ""),
                             info.effect == currentEffect});
        const int choice = host.popup(items);
        if (choice < 0) return;
        const auto chosen = choice == 0 ? InsertEffect::None : catalog[size_t(choice - 1)].effect;
        engine.setInsertEffect(ui.selectedTrack, slot, chosen);
        engine.setInsertBypass(ui.selectedTrack, slot, false);
        if (chosen == InsertEffect::Reverb)
            status("Reverb en insert : environ 5 % du processeur par piste. La réverbe commune (ENVOI RÉVERBE, page AMP) coûte 1 % pour "
                   "toutes les pistes.");
        // Old locks of this slot belong to the previous effect: remove them.
        for (int s = 0; s < TrigMaxSteps; ++s)
            for (int p = 0; p < 6; ++p)
                if (current().steps[size_t(s)].findLock(trigFxParam(slot, p)) >= 0)
                    engine.trigClearLock(ui.selectedTrack, s, trigFxParam(slot, p));
        changed();
        refresh();
    }
    void patternMenu(int index) {
        const int choice = host.popup({{"Copier le pattern " + patternName(index)},
                                       {"Coller dans le pattern " + patternName(index), false, patternClipboard != nullptr},
                                       {"Effacer le pattern " + patternName(index)}});
        if (choice < 0) return;
        if (choice == 0) {
            auto full = std::make_unique<Snapshot>();
            engine.snapshotTo(*full);
            patternClipboard = std::make_unique<TrigPattern>(full->sequences[size_t(index)].trig);
            status("Pattern " + patternName(index) + " copié.");
            return;
        }
        if (index != snap->sequence) {
            engine.selectSequence(index);
            refresh();
        }
        if (choice == 0) {
            status("Pattern " + patternName(index) + " copié.");
        } else if (choice == 1 && patternClipboard) {
            for (int t = 0; t < TrigTracks; ++t) engine.trigSetTrack(t, patternClipboard->tracks[size_t(t)]);
            engine.trigSetMasterLength(patternClipboard->masterLength);
            engine.trigSetSwing(patternClipboard->swing);
            changed();
            status("Collé dans " + patternName(index) + ".");
        } else if (choice == 2) {
            for (int t = 0; t < TrigTracks; ++t) engine.trigClearTrack(t);
            ui.latched.clear();
            changed();
            status("Pattern " + patternName(index) + " effacé.");
        }
        refresh();
    }
    void songMenu() {
        const int choice = host.popup({{"Ajouter " + patternName(snap->sequence) + " ×1"},
                                       {"Ajouter " + patternName(snap->sequence) + " ×2"},
                                       {"Ajouter " + patternName(snap->sequence) + " ×4"},
                                       {"Retirer le dernier", false, snap->songLength > 0},
                                       {"Effacer le song", false, snap->songLength > 0},
                                       {"", false, true, true},
                                       {"Jouer le song", false, snap->songLength > 0}});
        if (choice >= 0 && choice <= 2)
            engine.addSongStep(snap->sequence, choice == 0 ? 1 : choice == 1 ? 2 : 4);
        else if (choice == 3)
            engine.deleteSongStep(snap->songLength - 1);
        else if (choice == 4)
            engine.clearSong();
        else if (choice == 6) {
            ui.latched.clear();
            engine.playSong();
            status("Song : chaque pattern dure sa longueur maître (16 pas si INF).");
        }
        if (choice >= 0 && choice != 6) changed();
        refresh();
    }
    void kitMenu() {
        const int program = snap->program;
        const bool own = program != 0;
        const int choice = host.popup({{"Kit propre à ce pattern (copie du kit actuel)", false, !own},
                                       {"Revenir au kit A", false, own},
                                       {"", false, true, true},
                                       {"Sons : bibliotheque de Modular", false, false},
                                       {"Sons inclus dans le projet Modular", false, false}});
        if (choice == 0) {
            const int copy = engine.duplicateProgram(program, "Kit " + patternName(snap->sequence));
            if (copy >= 0) {
                engine.assignProgramToSequence(snap->sequence, copy);
                changed();
                status("Le pattern " + patternName(snap->sequence) + " a maintenant son propre kit.");
            } else
                status("Plus de place pour un nouveau kit (16 maximum).");
        } else if (choice == 1) {
            engine.assignProgramToSequence(snap->sequence, 0);
            changed();
        } else if (choice == 3 || choice == 4) {
            const bool load = choice == 3;
            const auto chosen = load ? host.openPath("Charger un kit", "kit") : host.savePath("Enregistrer le kit", "kit", "kit.kickkit");
            if (!chosen.empty()) {
                std::string error;
                const bool ok = load ? engine.openKit(chosen, (base / "samples").u8string(), error)
                                     : engine.saveKit(chosen, (base / "samples").u8string(), error);
                status(ok ? (load ? "Kit chargé." : "Kit enregistré.") : "Impossible : " + error);
                if (ok && load) changed();
            }
        }
        refresh();
    }
    void macroMenu(int index) {
        auto& m = macros[size_t(index)];
        const bool canAssign = lastParam >= 0 && lastTrack >= 0;
        const std::string target = canAssign ? "T" + std::to_string(lastTrack + 1) + " " + trigParamName(lastParam, &snap->edits[lastTrack])
                                             : "(touche d'abord un potard)";
        const int choice = host.popup({{"Assigner à " + target, false, canAssign},
                                       {"MIDI Learn (tourne un potard de ton contrôleur)"},
                                       {"Désassigner", false, m.track >= 0}});
        if (choice == 0) {
            m.track = lastTrack;
            m.param = lastParam;
            const auto& edit = snap->edits[size_t(lastTrack)];
            m.value = trigTrackBase(edit, track(lastTrack), lastParam);
            status("M" + std::to_string(index + 1) + " → " + target);
        } else if (choice == 1) {
            learnMacro = index;
            status("MIDI Learn M" + std::to_string(index + 1) + " : tourne un potard de ton contrôleur.");
        } else if (choice == 2) {
            m = Macro{};
        }
        saveSettings();
    }

    // ----- transport -----
    void togglePlay() {
        if (snap->playing) {
            engine.stop();
        } else {
            engine.setPlaying(true);
        }
        refresh();
    }
    void stop() {
        engine.stop();
        refresh();
    }
    void selectPattern(int index) {
        if (snap->playing) {
            engine.queueSequence(index);
            status("Pattern " + patternName(index) + " en attente : il démarre à la fin du cycle.");
        } else {
            engine.selectSequence(index);
            ui.latched.clear();
            focusStep = -1;
        }
        refresh();
    }
    void toggleLatch(int step) {
        auto it = std::find(ui.latched.begin(), ui.latched.end(), step);
        if (it == ui.latched.end())
            ui.latched.push_back(step);
        else
            ui.latched.erase(it);
        if (!ui.latched.empty() && ui.page != 0 && false) ui.page = 0;
        const auto& st = current().steps[size_t(step)];
        status(ui.latched.empty() ? "Sélection relâchée."
                                  : std::to_string(ui.latched.size()) + " pas sélectionné(s) : tourne un potard pour poser un lock" +
                                        (st.trig ? "" : " (pas vide = trigless lock)") + ". Échap pour relâcher.");
    }
    void clearLatchedLocks() {
        for (int s : ui.latched) engine.trigClearLocks(ui.selectedTrack, s);
        if (!ui.latched.empty()) {
            changed();
            status("Locks effacés.");
        }
        refresh();
    }

    // ----- painting -----
    void button(Painter& p, const Rect& r, const std::string& label, bool active, Color color = Blue, int size = 15, bool enabled = true) {
        p.round(r.x, r.y, r.w, r.h, 7, active ? color : (enabled ? Panel2 : Panel));
        if (!active) p.roundFrame(r.x, r.y, r.w, r.h, 7, enabled ? Line : Panel2);
        p.text(r.x, r.y, r.w, r.h, label, size, active ? Bg : (enabled ? Ink : Dim), Align::Center, true);
    }
    void valueBox(Painter& p, const Rect& r, const std::string& caption, const std::string& value, Color accent = Ink) {
        p.round(r.x, r.y, r.w, r.h, 7, Panel2);
        p.roundFrame(r.x, r.y, r.w, r.h, 7, Line);
        p.text(r.x + 8, r.y + 3, r.w - 16, 16, caption, 11, Muted, Align::Left, true);
        p.text(r.x + 8, r.y + 17, r.w - 16, r.h - 19, value, 17, accent, Align::Left, true);
    }
    void drawKnob(Painter& p, const Rect& r, const Knob& k, bool hot) {
        p.round(r.x, r.y, r.w, r.h, 10, hot ? Panel2 : Panel);
        if (!k.kind) {
            p.roundFrame(r.x, r.y, r.w, r.h, 10, Panel2);
            p.text(r.x, r.y + r.h / 2 - 10, r.w, 20, "—", 13, Dim, Align::Center);
            return;
        }
        const Color mark = k.scene ? Green : Red;
        const bool marked = k.locked || k.scene;
        p.roundFrame(r.x, r.y, r.w, r.h, 11, marked ? mark : Line, marked ? 2 : 1);
        p.text(r.x + 6, r.y + 10, r.w - 12, 20, k.label, 13, k.enabled ? (marked ? mark : Muted) : Dim, Align::Center, true);
        const bool large = r.h > 180;
        const int cx = r.x + r.w / 2, cy = r.y + (large ? 92 : 70), radius = large ? 42 : 32;
        p.arc(cx, cy, radius, 135, 270, Line, 8);
        if (k.enabled) {
            const Color c = marked ? mark : (k.kind == 2 ? Yellow : (k.kind >= 3 ? Orange : Blue));
            p.arc(cx, cy, radius, 135, std::max(1., 270 * k.value), c, 8);
            const double angle = (135 + 270 * k.value) * 3.14159265 / 180.;
            p.line(cx, cy, cx + int(std::cos(angle) * (radius - 14)), cy + int(std::sin(angle) * (radius - 14)), Ink, 3);
        }
        p.disc(cx, cy, 7, k.enabled ? Ink : Dim);
        p.text(r.x + 4, r.y + r.h - (large ? 50 : 44), r.w - 8, 24, k.display, large ? 16 : 14, k.enabled ? Ink : Dim, Align::Center, true);
        if (k.locked)
            p.text(r.x + 4, r.y + r.h - 26, r.w - 8, 18, "LOCK · 2 clics = retirer", 11, Red, Align::Center);
        else if (k.scene)
            p.text(r.x + 4, r.y + r.h - 26, r.w - 8, 18, "SCÈNE · 2 clics = retirer", 11, Green, Align::Center);
        else if (k.ccSlot >= 0 && large)
            p.text(r.x + 4, r.y + r.h - 26, r.w - 8, 18, "molette titre = n° CC", 11, Dim, Align::Center);
    }
    void sceneMenu(int index) {
        const auto& pat = pattern();
        const bool has = pat.scenes[size_t(index)].count > 0;
        const int choice = host.popup({{"Mettre en A (crossfader à gauche)", pat.sceneA == index},
                                       {"Mettre en B (crossfader à droite)", pat.sceneB == index},
                                       {"", false, true, true},
                                       {"Copier la scène", false, has},
                                       {"Coller dans la scène " + std::to_string(index + 1), false, sceneClipboard != nullptr},
                                       {"Effacer la scène", false, has}});
        if (choice == 0)
            engine.trigSetSceneAB(index, pat.sceneB);
        else if (choice == 1)
            engine.trigSetSceneAB(pat.sceneA, index);
        else if (choice == 3)
            sceneClipboard = std::make_unique<TrigScene>(pat.scenes[size_t(index)]);
        else if (choice == 4 && sceneClipboard) {
            engine.trigClearScene(index);
            for (int i = 0; i < sceneClipboard->count; ++i) {
                const auto& l = sceneClipboard->locks[size_t(i)];
                engine.trigSetSceneValue(index, l.track, l.param, l.value / double(TrigLockResolution));
            }
        } else if (choice == 5)
            engine.trigClearScene(index);
        if (choice >= 0 && choice != 3) changed();
        refresh();
    }
    void copySteps() {
        stepClipboard.clear();
        if (ui.latched.empty()) return;
        auto sorted = ui.latched;
        std::sort(sorted.begin(), sorted.end());
        for (int s : sorted) stepClipboard.emplace_back(s - sorted.front(), current().steps[size_t(s)]);
        status(std::to_string(stepClipboard.size()) + " pas copiés (avec leurs locks).");
    }
    void pasteSteps() {
        if (stepClipboard.empty() || ui.latched.empty()) return;
        const int start = *std::min_element(ui.latched.begin(), ui.latched.end());
        int pasted = 0;
        for (const auto& entry : stepClipboard) {
            const int at = start + entry.first;
            if (at >= current().length) break;
            engine.trigSetStep(ui.selectedTrack, at, entry.second);
            ++pasted;
        }
        changed();
        refresh();
        status(std::to_string(pasted) + " pas collés à partir du pas " + std::to_string(start + 1) + ".");
    }
    void copyPage() {
        pageClipboard = std::make_unique<std::array<TrigStep, 16>>();
        for (int i = 0; i < 16; ++i) (*pageClipboard)[size_t(i)] = current().steps[size_t(ui.stepPage * 16 + i)];
        status("Page " + std::to_string(ui.stepPage + 1) + " copiée.");
    }
    void pastePage() {
        if (!pageClipboard) return;
        for (int i = 0; i < 16; ++i) {
            const int at = ui.stepPage * 16 + i;
            if (at >= current().length) break;
            engine.trigSetStep(ui.selectedTrack, at, (*pageClipboard)[size_t(i)]);
        }
        changed();
        refresh();
        status("Page collée sur les pas " + std::to_string(ui.stepPage * 16 + 1) + "–" + std::to_string(ui.stepPage * 16 + 16) + ".");
    }
    void setFader(double v) {
        engine.setCrossfader(v);
        refresh();
    }
    // ----- Elektron-style panel -----
    // Trig keys: GRID (steps), PADS (play the tracks), or a function held: TRK (tracks), PTN (patterns), MUTE.
    bool gridMode = true, trkHold = false, ptnHold = false, muteMode = false, funcLatch = false;
    int padDown = -1;
    bool func(int modifiers) const { return funcLatch || (modifiers & ModControl) != 0; }
    static constexpr Color ScreenBg{7, 9, 13}, ScreenLine{38, 46, 60}, ScreenInk{226, 236, 246}, ScreenDim{96, 110, 130};
    std::string pageTitle() const {
        const int sel = ui.selectedTrack;
        if (ui.page == sharedPage(sel)) return "FX COMMUNS";
        if (ui.page == lfoPage(sel)) return "MOD";
        if (isMidi(sel)) return ui.page == 0 ? "TRIG" : (ui.page == PageNotes ? "NOTES" : "MACROS");
        if (fxPage()) return "FX " + std::to_string(fxSlot() + 1);
        static const char* names[] = {"TRIG", "SRC", "FLTR", "AMP"};
        return ui.page < 4 ? names[ui.page] : "";
    }
    // Page key → page (−1 = no page for this track type). FUNC + FLTR / AMP = the shared effects.
    int pageForKey(int key, bool function) const {
        const int sel = ui.selectedTrack;
        if (function && (key == 2 || key == 3)) return -1;
        if (isMidi(sel)) {
            switch (key) {
            case 0: return 0;
            case 1: return PageNotes;
            case 3: return PageCc;
            case 5: return lfoPage(sel);
            default: return -1;
            }
        }
        switch (key) {
        case 0: return 0;
        case 1: return PageSrc;
        case 2: return -1;
        case 3: return PageAmp;
        case 4: return -1;
        default: return lfoPage(sel);
        }
    }
    bool pageKeyActive(int key) const {
        const int sel = ui.selectedTrack;
        if (ui.page == sharedPage(sel)) return false;
        if (key == 4) return fxPage();
        const int target = pageForKey(key, false);
        return target >= 0 && target == ui.page;
    }
    void pressPageKey(int key, bool function) {
        const int target = pageForKey(key, function);
        if (target < 0) {
            status("Cette touche n'a pas de page sur une piste MIDI (pages : TRIG, SRC = notes, AMP = CC, MOD = LFO).");
            return;
        }
        const bool again = target == ui.page;
        ui.page = target;
        funcLatch = false;
        if (fxPage())
            status("FX " + std::to_string(fxSlot() + 1) + " · " + effectNameOf(fxSlot()) + " — re-clic sur FX = emplacement suivant.");
        (void)again;
    }
    std::string effectNameOf(int slot) const {
        const auto effect = snap->edits[size_t(ui.selectedTrack)].inserts[size_t(slot)].effect;
        return effect == InsertEffect::None ? "vide" : insertEffectName(effect);
    }
    void panelKey(Painter& p, const Rect& r, const std::string& label, bool lit, Color led, const std::string& under = "") {
        p.round(r.x, r.y, r.w, r.h, 6, lit ? mix(Panel2, led, .22) : Panel2);
        p.roundFrame(r.x, r.y, r.w, r.h, 6, lit ? led : Line, lit ? 2 : 1);
        p.round(r.x + 8, r.y + 7, 12, 5, 2, lit ? led : mix(Panel, led, .25));
        p.text(r.x + 4, r.y, r.w - 8, r.h, label, 12, lit ? White : Ink, Align::Center, true);
        if (!under.empty()) p.text(r.x - 4, r.y + r.h + 1, r.w + 8, 14, under, 11, Orange, Align::Center);
    }
    // One parameter cell on the screen (same order as the knobs A–H).
    void drawCell(Painter& p, const Rect& r, const Knob& k, int index, bool hot) {
        const bool marked = k.locked || k.scene;
        const Color mark = k.scene ? Green : Red;
        p.round(r.x, r.y, r.w, r.h, 6, hot ? Color{16, 20, 28} : Color{11, 14, 20});
        p.roundFrame(r.x, r.y, r.w, r.h, 6, marked ? mark : ScreenLine, marked ? 2 : 1);
        p.text(r.x + 8, r.y + 6, 16, 16, std::string(1, char('A' + index)), 11, ScreenDim, Align::Left, true);
        if (!k.kind) {
            p.text(r.x, r.y, r.w, r.h, "—", 14, ScreenLine, Align::Center);
            return;
        }
        p.text(r.x + 24, r.y + 6, r.w - 30, 16, k.label, 11, k.enabled ? (marked ? mark : ScreenDim) : ScreenLine, Align::Left, true);
        p.text(r.x + 6, r.y + 28, r.w - 12, 36, k.display, 19, k.enabled ? ScreenInk : ScreenLine, Align::Center, true);
        p.fill(r.x + 10, r.y + r.h - 16, r.w - 20, 4, ScreenLine);
        if (k.enabled && k.kind != 4)
            p.fill(r.x + 10, r.y + r.h - 16, std::max(2, int((r.w - 20) * std::clamp(k.value, 0., 1.))), 4, marked ? mark : Blue);
        if (k.locked) p.text(r.x + r.w - 26, r.y + 6, 20, 14, "L", 11, Red, Align::Right, true);
    }
    // A data entry knob: the screen shows what it does; the knob shows its letter, position and value.
    void drawPanelKnob(Painter& p, const Rect& r, const Knob& k, int index, bool hot) {
        const bool marked = k.locked || k.scene;
        const Color mark = k.scene ? Green : Red;
        p.round(r.x, r.y, r.w, r.h, 10, hot ? Panel2 : Panel);
        p.roundFrame(r.x, r.y, r.w, r.h, 10, marked ? mark : Line, marked ? 2 : 1);
        p.text(r.x + 10, r.y + 8, 30, 22, std::string(1, char('A' + index)), 16, marked ? mark : Muted, Align::Left, true);
        const int cx = r.x + r.w / 2, cy = r.y + 84, radius = 40;
        p.disc(cx, cy, radius + 6, Color{12, 15, 21});
        p.arc(cx, cy, radius, 135, 270, Line, 6);
        if (k.kind && k.enabled) {
            const Color c = marked ? mark : (k.kind == 2 ? Yellow : (k.kind >= 3 ? Orange : Blue));
            p.arc(cx, cy, radius, 135, std::max(1., 270 * std::clamp(k.value, 0., 1.)), c, 6);
            const double angle = (135 + 270 * std::clamp(k.value, 0., 1.)) * 3.14159265 / 180.;
            p.line(cx, cy, cx + int(std::cos(angle) * (radius - 10)), cy + int(std::sin(angle) * (radius - 10)), Ink, 3);
        }
        p.disc(cx, cy, 6, k.kind && k.enabled ? Ink : Dim);
        p.text(r.x + 4, r.y + 136, r.w - 8, 18, k.kind ? k.label : "", 11, k.enabled ? Muted : Dim, Align::Center, true);
        p.text(r.x + 4, r.y + 154, r.w - 8, 22, k.kind ? k.display : "—", 14, k.kind && k.enabled ? Ink : Dim, Align::Center, true);
    }
    // ----- screen graphics, one per page -----
    double knobValue(const std::vector<Knob>& list, int id) const {
        for (const auto& k : list)
            if (k.kind == 1 && k.id == id) return k.value;
        return 0;
    }
    void graphFilter(Painter& p, const Rect& g, const std::vector<Knob>& list) {
        const double freq = knobValue(list, TrigFilterFreq), reso = knobValue(list, TrigFilterReso);
        const int type = int(std::lround(knobValue(list, TrigFilterType) * (FilterTypes - 1)));
        const double depth = knobValue(list, TrigFilterDepth) * 2 - 1;
        const double fc = 20 * std::pow(1000., freq), k = 2 - 1.96 * reso;
        auto yOf = [&](double db) { return g.y + 20 + int((18 - std::clamp(db, -42., 18.)) / 60. * (g.h - 40)); };
        p.line(g.x, yOf(0), g.x + g.w, yOf(0), ScreenLine);
        int lastY = -1;
        for (int x = 0; x < g.w; x += 2) {
            const double f = 20 * std::pow(1000., double(x) / g.w), r = f / fc;
            const double den = std::sqrt((1 - r * r) * (1 - r * r) + (k * r) * (k * r));
            double h = 1 / den;
            if (type == 0) h = h * h;
            if (type == 2) h = r * r / den;
            if (type == 3) h = k * r / den;
            if (type == 4) h = std::abs(1 - r * r) / den;
            const int y = yOf(20 * std::log10(std::max(h, 1e-6)));
            if (lastY >= 0) p.line(g.x + x - 2, lastY, g.x + x, y, Blue, 2);
            lastY = y;
        }
        if (std::abs(depth) > .01) {
            const int x = g.x + int(std::clamp(freq + depth, 0., 1.) * g.w), x0 = g.x + int(freq * g.w);
            p.line(x0, g.y + g.h - 12, x, g.y + g.h - 12, Orange, 3);
            p.disc(x, g.y + g.h - 12, 5, Orange);
            p.text(g.x, g.y + g.h - 32, g.w, 16, "l'enveloppe déplace la fréquence jusqu'ici", 11, Orange, Align::Right);
        }
        p.text(g.x, g.y, g.w, 18, std::string(filterTypeName(type)) + " · " + trigParamDisplay(TrigFilterFreq, freq), 12, ScreenInk,
               Align::Left, true);
    }
    void graphEnvelope(Painter& p, const Rect& g, double attack, double decay, double sustain, double release, bool oneShot) {
        const double a = attack * attack * 2, d = decay * decay * 2, r = release * release * 4;
        const double s = oneShot && sustain >= .999 && decay > 0 ? 0 : sustain;
        const double hold = .35, total = std::max(.05, a + (decay > 0 ? d : 0) + hold + r);
        auto X = [&](double t) { return g.x + 10 + int(t / total * (g.w - 20)); };
        auto Y = [&](double v) { return g.y + g.h - 16 - int(v * (g.h - 40)); };
        double t = 0;
        p.line(X(0), Y(0), X(a), Y(1), Blue, 3);
        t = a;
        if (decay > 0) {
            p.line(X(t), Y(1), X(t + d), Y(s), Blue, 3);
            t += d;
        }
        const double level = decay > 0 ? s : sustain;
        p.line(X(t), Y(level), X(t + hold), Y(level), Blue, 3);
        p.line(X(t + hold), Y(level), X(t + hold + r), Y(0), Blue, 3);
        p.line(g.x, Y(0), g.x + g.w, Y(0), ScreenLine);
    }
    void graphLfo(Painter& p, const Rect& g) {
        const auto& lfo = current().lfo;
        const double depth = std::clamp(int(lfo.depth), -100, 100) / 100.;
        const int mid = g.y + g.h / 2;
        p.line(g.x, mid, g.x + g.w, mid, ScreenLine);
        int lastY = -1;
        for (int x = 0; x <= g.w; x += 3) {
            const double ph = double(x) / g.w * 2;
            const double q = ph - std::floor(ph);
            double w = 0;
            switch (lfo.wave) {
            case LfoSine: w = std::sin(q * 6.283185307179586); break;
            case LfoTriangle: w = 1 - 4 * std::abs(q - .5); break;
            case LfoSawUp: w = 2 * q - 1; break;
            case LfoSawDown: w = 1 - 2 * q; break;
            case LfoSquare: w = q < .5 ? 1 : -1; break;
            default: w = std::sin(std::floor(ph * 4) * 12.9898); break;
            }
            const int y = mid - int(w * (depth == 0 ? .15 : depth) * (g.h / 2 - 14));
            if (lastY >= 0) p.line(g.x + x - 3, lastY, g.x + x, y, depth == 0 ? ScreenDim : Orange, 2);
            lastY = y;
        }
        const double out = snap->trigLfo[size_t(ui.selectedTrack)];
        p.disc(g.x + g.w - 12, mid - int(out * (g.h / 2 - 14)), 6, Green);
        const auto dests = lfoDestinations(ui.selectedTrack);
        const std::string dest = lfo.destination == TrigLfoNone ? "aucune destination (clic sur C)"
                                                                : trigParamName(lfo.destination, &snap->edits[size_t(ui.selectedTrack)]);
        p.text(g.x, g.y, g.w, 18, "LFO → " + dest + (lfo.depth == 0 ? " · profondeur 0 : rien ne bouge" : ""), 12, ScreenInk, Align::Left,
               true);
    }
    void graphTrig(Painter& p, const Rect& g) {
        const auto& tr = current();
        const TrigStep* st = fieldStep();
        const auto targets = fieldTargets();
        if (st) {
            p.text(g.x, g.y, 300, 40,
                   targets.size() > 1 ? std::to_string(targets.size()) + " PAS" : "PAS " + std::to_string(targets.front() + 1), 28,
                   ScreenInk, Align::Left, true);
            std::string info = st->trig ? "trig" : (st->lockCount ? "lock sans note" : "vide");
            if (st->trig && st->condition != TrigCondNone) info += " · condition " + trigConditionName(st->condition);
            if (st->trig && st->probability < 100) info += " · " + std::to_string(st->probability) + " %";
            if (st->lockCount) info += " · " + std::to_string(st->lockCount) + " lock(s)";
            p.text(g.x, g.y + 42, g.w, 20, info, 13, ScreenDim, Align::Left);
        } else {
            p.text(g.x, g.y, g.w, 30, "AUCUN PAS CHOISI", 20, ScreenDim, Align::Left, true);
            p.text(g.x, g.y + 34, g.w, 20, "Clique une touche de pas : NOTE, VÉLOCITÉ, LONGUEUR, PROBABILITÉ, CONDITION… se règlent ici.",
                   12, ScreenDim, Align::Left);
        }
        // the whole track (up to 64 steps), playhead included
        const int cell = std::max(6, std::min(20, (g.w - 10) / std::max(16, int(tr.length)) - 2));
        const int playStep = snap->trigPlayStep[size_t(ui.selectedTrack)];
        for (int s = 0; s < tr.length; ++s) {
            const int x = g.x + (s % 32) * (cell + 2) + (s % 32) / 4 * 4, y = g.y + 110 + (s / 32) * (cell + 8);
            const auto& step = tr.steps[size_t(s)];
            Color c = step.trig ? Red : (step.lockCount ? mix(ScreenBg, Red, .4) : ScreenLine);
            if (s == playStep && snap->playing) c = White;
            p.round(x, y, cell, cell, 2, c);
            if (s / 16 == ui.stepPage) p.fill(x, y + cell + 2, cell, 2, ScreenDim);
        }
    }
    void graphNotes(Painter& p, const Rect& g) {
        const auto& tr = current();
        const TrigStep* st = fieldStep();
        const int root = st && st->note >= 0 ? st->note : tr.defaultNote;
        std::vector<int> notes{root};
        for (int k = 0; k < 3; ++k) {
            const int param = TrigNote2 + k;
            const int at = st ? st->findLock(param) : -1;
            const double v = at >= 0 ? st->locks[size_t(at)].value / double(TrigLockResolution)
                                     : tr.extra[size_t(param - TrigExtraFirst)] / double(TrigLockResolution);
            bool on = false;
            const int offset = trigChordOffset(v, on);
            if (on) notes.push_back(std::clamp(root + offset, 0, 127));
        }
        const int first = (root / 12 - 1) * 12, keys = 36;
        const int w = (g.w - 20) / 21;
        int whiteIndex = 0;
        for (int n = first; n < first + keys; ++n) {
            const int pc = n % 12;
            if (pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10) continue;
            const bool on = std::find(notes.begin(), notes.end(), n) != notes.end();
            p.round(g.x + 10 + whiteIndex * w, g.y + 60, w - 3, 110, 3, on ? Yellow : ScreenInk);
            ++whiteIndex;
        }
        whiteIndex = 0;
        for (int n = first; n < first + keys; ++n) {
            const int pc = n % 12;
            const bool black = pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10;
            if (!black) {
                ++whiteIndex;
                continue;
            }
            const bool on = std::find(notes.begin(), notes.end(), n) != notes.end();
            p.round(g.x + 10 + whiteIndex * w - w / 3, g.y + 60, w * 2 / 3, 66, 2, on ? Yellow : ScreenBg);
        }
        std::string text;
        for (int n : notes) text += noteName(n) + " ";
        p.text(g.x, g.y, g.w, 22, "ACCORD : " + text, 14, ScreenInk, Align::Left, true);
        p.text(g.x, g.y + 24, g.w, 20,
               tr.arpMode ? std::string("ARPÉGIATEUR ") + arpModeName(tr.arpMode) + " · " + arpSpeedName(tr.arpSpeed) + " · " +
                                std::to_string(tr.arpOctaves) + " oct."
                          : "arpégiateur coupé (E)",
               12, tr.arpMode ? Orange : ScreenDim, Align::Left);
    }
    void graphShared(Painter& p, const Rect& g) {
        const auto& fx = snap->sendFx;
        p.text(g.x, g.y, g.w / 2, 22, "RÉVERBE COMMUNE", 14, ScreenInk, Align::Left, true);
        p.text(g.x + g.w / 2, g.y, g.w / 2, 22,
               std::string("DELAY ") + delayDivisionName(fx.delayDivision) + (fx.delayPingPong ? " · PING-PONG" : ""), 14, ScreenInk,
               Align::Left, true);
        for (int i = 0; i < 40; ++i) {
            const double v = std::exp(-i / (4 + fx.reverbDecay * 30.));
            p.fill(g.x + 10 + i * 8, g.y + g.h - 20 - int(v * (g.h - 60)), 5, int(v * (g.h - 60)), mix(ScreenLine, Blue, fx.reverbReturn));
        }
        for (int i = 0; i < 8; ++i) {
            const double v = std::pow(fx.delayFeedback, i);
            const int x = g.x + g.w / 2 + 10 + i * 40;
            const int h = int(v * (g.h - 60));
            p.fill(x + (fx.delayPingPong && i % 2 ? 14 : 0), g.y + g.h - 20 - h, 10, h, mix(ScreenLine, Orange, fx.delayReturn));
        }
        p.text(g.x, g.y + 24, g.w, 18, "Les pistes y envoient du son avec ENVOI RÉVERBE / ENVOI DELAY (page AMP).", 11, ScreenDim,
               Align::Left);
    }
    void graphCc(Painter& p, const Rect& g) {
        const auto& tr = current();
        p.text(g.x, g.y, g.w, 22, "CANAL MIDI " + std::to_string(tr.midiChannel + 1) + " · 8 contrôleurs", 14, ScreenInk, Align::Left,
               true);
        for (int c = 0; c < TrigMidiCcs; ++c) {
            const int v = tr.ccValue[size_t(c)];
            const int x = g.x + 10 + c * 88;
            const int h = v < 0 ? 0 : int(v / 127. * (g.h - 80));
            p.round(x, g.y + g.h - 30 - (g.h - 80), 60, g.h - 80, 3, ScreenLine);
            if (h) p.round(x, g.y + g.h - 30 - h, 60, h, 3, Yellow);
            p.text(x - 10, g.y + g.h - 26, 80, 18, trigCcNumberName(tr.ccNumber[size_t(c)]), 11, ScreenDim, Align::Center);
        }
    }
    void graphFx(Painter& p, const Rect& g) {
        const auto& insert = snap->edits[size_t(ui.selectedTrack)].inserts[size_t(fxSlot())];
        if (insert.effect == InsertEffect::None) {
            p.round(g.x, g.y, g.w, g.h, 8, Color{14, 20, 30});
            p.roundFrame(g.x, g.y, g.w, g.h, 8, Blue, 2);
            p.text(g.x, g.y + g.h / 2 - 34, g.w, 32, "EMPLACEMENT VIDE — clique ici pour choisir un effet", 18, Blue, Align::Center, true);
            p.text(g.x, g.y + g.h / 2 + 6, g.w, 20, "31 effets Airwindows : filtres, saturations, compresseurs, delays, lo-fi…", 12,
                   ScreenDim, Align::Center);
            return;
        }
        std::string category;
        for (const auto& info : insertEffectCatalog())
            if (info.effect == insert.effect) category = info.category;
        p.text(g.x, g.y + 40, g.w, 50, insertEffectName(insert.effect), 34, insert.bypass ? ScreenDim : ScreenInk, Align::Center, true);
        p.text(g.x, g.y + 96, g.w, 20, category + (insert.bypass ? " · BYPASS" : ""), 13, insert.bypass ? Orange : ScreenDim,
               Align::Center);
        p.text(g.x, g.y + g.h - 24, g.w, 18, "Clic sur le nom (en haut) ou re-clic sur FX = changer d'emplacement / d'effet", 11, ScreenDim,
               Align::Center);
    }
    void paintScreen(Painter& p, const std::vector<Knob>& list) {
        const int sel = ui.selectedTrack;
        const auto& pat = pattern();
        const auto& tr = current();
        p.round(Screen.x - 6, Screen.y - 6, Screen.w + 12, Screen.h + 12, 12, Color{40, 46, 58});
        p.round(Screen.x, Screen.y, Screen.w, Screen.h, 8, ScreenBg);
        // header
        p.text(ScreenTrack.x, ScreenTrack.y, 58, ScreenTrack.h, patternName(snap->sequence), 28, Yellow, Align::Left, true);
        p.text(ScreenTrack.x + 44, ScreenTrack.y, ScreenTrack.w - 44, 20, "T" + std::to_string(sel + 1) + " · " + trackName(sel), 16,
               isMidi(sel) ? Yellow : ScreenInk, Align::Left, true);
        p.text(ScreenTrack.x + 44, ScreenTrack.y + 20, ScreenTrack.w - 44, 16,
               std::string(isMidi(sel) ? "MIDI canal " + std::to_string(tr.midiChannel + 1) : "SON") + " · " + std::to_string(tr.length) +
                   " pas · " + trigSpeedName(tr.speed) + " · clic = menu de la piste",
               11, ScreenDim, Align::Left);
        char text[48];
        std::snprintf(text, sizeof(text), "%.1f", snap->tempo);
        auto headerBox = [&](const Rect& r, const std::string& caption, const std::string& value) {
            p.roundFrame(r.x, r.y, r.w, r.h, 5, ScreenLine);
            p.text(r.x + 6, r.y + 1, r.w - 12, 14, caption, 11, ScreenDim, Align::Left, true);
            p.text(r.x + 6, r.y + 14, r.w - 12, 22, value, 15, ScreenInk, Align::Left, true);
        };
        headerBox(HeaderTempo, host.isPlugin() ? "TEMPO LIVE" : "TEMPO", text);
        headerBox(HeaderSwing, "SWING", std::to_string(pat.swing) + "%");
        headerBox(HeaderMaster, "LONG. MAÎTRE", pat.masterLength == 0 ? "INF" : std::to_string(pat.masterLength));
        p.line(Screen.x + 10, 62, Screen.x + Screen.w - 10, 62, ScreenLine);
        if (sceneView) {
            paintPerf(p);
            return;
        }
        // page title and sub-page
        p.text(328, 64, 140, 36, pageTitle(), 24, Blue, Align::Left, true);
        if (fxPage()) {
            const auto& insert = snap->edits[size_t(sel)].inserts[size_t(fxSlot())];
            for (int s = 0; s < InsertSlots; ++s)
                p.round(ScreenSub.x + s * 16, ScreenSub.y + 14, 10, 10, 2, s == fxSlot() ? Blue : ScreenLine);
            p.text(ScreenSub.x + 72, ScreenSub.y, ScreenSub.w - 72, ScreenSub.h, effectNameOf(fxSlot()) + " ▾", 16, ScreenInk, Align::Left,
                   true);
            if (insert.effect != InsertEffect::None) {
                p.round(ScreenAction.x, ScreenAction.y, ScreenAction.w, ScreenAction.h, 5, insert.bypass ? ScreenLine : Green);
                p.text(ScreenAction.x, ScreenAction.y, ScreenAction.w, ScreenAction.h, insert.bypass ? "BYPASS" : "ACTIF", 12,
                       insert.bypass ? ScreenInk : ScreenBg, Align::Center, true);
            }
        } else if (ui.page == sharedPage(sel)) {
            p.text(ScreenSub.x, ScreenSub.y, ScreenSub.w, ScreenSub.h, "réverbe + delay de toutes les pistes", 13, ScreenDim, Align::Left);
            p.round(ScreenAction.x, ScreenAction.y, ScreenAction.w, ScreenAction.h, 5, snap->sendFx.delayPingPong ? Green : ScreenLine);
            p.text(ScreenAction.x, ScreenAction.y, ScreenAction.w, ScreenAction.h, "PING-PONG", 12,
                   snap->sendFx.delayPingPong ? ScreenBg : ScreenInk, Align::Center, true);
        } else {
            static const char* subtitles[] = {"réglages du pas choisi", "le sample", "filtre de la piste", "enveloppe et envois"};
            const std::string sub =
                isMidi(sel) ? (ui.page == 0 ? "réglages du pas choisi"
                                            : (ui.page == PageNotes ? "accords et arpégiateur"
                                                                    : (ui.page == PageCc ? "macros de Modular" : "LFO de la piste")))
                            : (ui.page < 4 ? subtitles[ui.page] : "LFO de la piste");
            p.text(ScreenSub.x, ScreenSub.y, ScreenSub.w, ScreenSub.h, sub, 13, ScreenDim, Align::Left);
        }
        // graphic
        if (ui.page == 0)
            graphTrig(p, Graph);
        else if (ui.page == sharedPage(sel))
            graphShared(p, Graph);
        else if (ui.page == lfoPage(sel))
            graphLfo(p, Graph);
        else if (isMidi(sel))
            ui.page == PageNotes ? graphNotes(p, Graph) : graphCc(p, Graph);
        else if (ui.page == PageSrc)
            paintWaveform(p, Graph);
        else if (ui.page == PageFilter)
            graphFilter(p, Graph, list);
        else if (ui.page == PageAmp) {
            graphEnvelope(p, Graph, knobValue(list, TrigAttack), knobValue(list, TrigDecay), knobValue(list, TrigSustain),
                          knobValue(list, TrigRelease), true);
            p.text(Graph.x, Graph.y, Graph.w, 18,
                   "ENVELOPPE DU VOLUME · ENVOIS RÉVERBE " + trigParamDisplay(TrigSendReverb, knobValue(list, TrigSendReverb)) +
                       " / DELAY " + trigParamDisplay(TrigSendDelay, knobValue(list, TrigSendDelay)),
                   12, ScreenInk, Align::Left, true);
        } else if (fxPage())
            graphFx(p, Graph);
        // the 8 parameters, laid out like the knobs
        for (int i = 0; i < 8; ++i) drawCell(p, cellRect(i), list[size_t(i)], i, dragKnob == i || cellRect(i).in(mouseX, mouseY));
    }
    void paintPerf(Painter& p) {
        const auto& pat = pattern();
        p.text(328, 64, 300, 36, "PERF", 24, Green, Align::Left, true);
        p.text(ScreenSub.x, ScreenSub.y, 576, ScreenSub.h,
               editScene >= 0 ? "SCÈNE " + std::to_string(editScene + 1) + " EN ÉDITION : les potards de toutes les pistes écrivent dedans"
                              : "scènes : clic = éditer · clic droit = A / B, copier, effacer",
               12, editScene >= 0 ? Green : ScreenDim, Align::Left, editScene >= 0);
        for (int i = 0; i < TrigScenes; ++i) {
            const auto r = sceneRect(i);
            const bool editing = editScene == i;
            const auto& sc = pat.scenes[size_t(i)];
            p.round(r.x, r.y, r.w, r.h, 5, editing ? Green : Color{16, 20, 28});
            p.roundFrame(r.x, r.y, r.w, r.h, 5, sc.count ? mix(ScreenLine, Green, .6) : ScreenLine);
            p.text(r.x, r.y, r.w, r.h - 12, std::to_string(i + 1), 16, editing ? ScreenBg : ScreenInk, Align::Center, true);
            if (sc.count)
                p.text(r.x, r.y + r.h - 18, r.w, 14, std::to_string(sc.count) + " val.", 11, editing ? ScreenBg : ScreenDim, Align::Center);
            if (pat.sceneA == i) p.text(r.x + 4, r.y + 2, 14, 14, "A", 11, Blue, Align::Left, true);
            if (pat.sceneB == i) p.text(r.x + r.w - 16, r.y + 2, 14, 14, "B", 11, Yellow, Align::Left, true);
        }
        const auto& f = Crossfader;
        const double x = std::clamp(snap->crossfader, 0., 1.);
        p.text(328, f.y, 66, f.h, "A " + std::to_string(pat.sceneA + 1), 16, Blue, Align::Left, true);
        p.text(f.x + f.w + 6, f.y, 66, f.h, std::to_string(pat.sceneB + 1) + " B", 16, Yellow, Align::Right, true);
        p.round(f.x, f.y + 16, f.w, 8, 4, ScreenLine);
        if (x > 0) p.round(f.x, f.y + 16, std::max(8, int(f.w * x)), 8, 4, mix(Blue, Yellow, x));
        const int hx = f.x + int(f.w * x);
        p.round(hx - 14, f.y, 28, f.h, 6, ScreenInk);
        std::string info = "CROSSFADER " + std::to_string(int(std::lround(x * 100))) + " %";
        if (faderCc >= 0) info += " · CC " + std::to_string(faderCc);
        if (learnFader) info += " · LEARN : tourne un potard";
        p.text(328, f.y + f.h + 4, 716, 18, info + " · glisser ou molette · clic droit = MIDI Learn", 11, ScreenDim, Align::Center);
        // macros on the cells and on the knobs A–H
        for (int i = 0; i < 8; ++i) drawCell(p, cellRect(i), macroKnob(i), i, dragMacro == i);
    }
    Knob macroKnob(int i) const {
        const auto& m = macros[size_t(i)];
        Knob k;
        k.kind = 1;
        k.enabled = m.track >= 0;
        k.value = m.value;
        std::string name = m.track >= 0 ? trigParamName(m.param, &snap->edits[size_t(m.track)]) : "";
        if (name.rfind("ENVOI ", 0) == 0) name = name.substr(6);
        k.label = "M" + std::to_string(i + 1) + (m.track >= 0 ? " " + name : "");
        k.display = m.track >= 0 ? "T" + std::to_string(m.track + 1) + " " + trigParamDisplay(m.param, m.value) : "libre";
        if (learnMacro == i) k.display = "LEARN…";
        if (m.midiCc >= 0) k.label += " CC" + std::to_string(m.midiCc);
        return k;
    }
    // ----- trig keys -----
    std::string modeName() const {
        if (trkHold) return "TRK : choisis la piste";
        if (ptnHold) return "PTN : choisis le pattern";
        if (muteMode) return "MUTE : clic = muet / actif · clic droit = solo";
        if (!gridMode) return record ? "PADS + LIVE REC : ce que tu joues s'enregistre" : "PADS : les touches jouent les pistes";
        return record ? "GRID + LIVE REC" : "GRID : les touches posent les trigs";
    }
    void paintTrigKeys(Painter& p) {
        const int sel = ui.selectedTrack;
        const auto& tr = current();
        const auto& seq = snap->sequences[snap->sequence];
        const int playStep = snap->trigPlayStep[size_t(sel)];
        const bool blink = (tickCount / 6) % 2 == 0;
        for (int i = 0; i < 16; ++i) {
            const auto r = stepRect(i);
            Color led = Panel;
            std::string top, under;
            bool frame = false;
            Color frameColor = White;
            if (trkHold || muteMode || !gridMode) {
                const bool silent = seq.tracks[size_t(i)].mute;
                const Color type = isMidi(i) ? Yellow : Blue;
                if (muteMode)
                    led = silent ? Panel : (snap->trigFlash[size_t(i)] ? White : Green);
                else
                    led = i == sel ? type : (snap->trigFlash[size_t(i)] ? mix(Panel, type, .7) : mix(Panel, type, .18));
                if (seq.tracks[size_t(i)].solo) {
                    frame = true;
                    frameColor = Yellow;
                }
                top = std::to_string(i + 1);
                under = trackName(i).substr(0, 9);
            } else if (ptnHold) {
                const bool active = snap->sequence == i, queued = snap->queuedSequence == i;
                led = active ? Blue : (queued && blink ? Yellow : (snap->patternUsed[size_t(i)] ? mix(Panel, Blue, .3) : Panel));
                top = patternName(i);
                under = "pattern " + patternName(i);
            } else {
                const int step = ui.stepPage * 16 + i;
                top = std::to_string(step + 1);
                if (step >= tr.length) {
                    p.round(r.x, r.y, r.w, r.h, 8, Bg);
                    p.roundFrame(r.x, r.y, r.w, r.h, 8, Panel);
                    p.text(r.x, r.y + r.h + 2, r.w, 16, "", 11, Dim, Align::Center);
                    continue;
                }
                const auto& st = tr.steps[size_t(step)];
                const bool latched = std::find(ui.latched.begin(), ui.latched.end(), step) != ui.latched.end();
                if (st.trig)
                    led = st.lockCount && !blink ? mix(Panel, Red, .55) : Red;
                else if (st.lockCount)
                    led = mix(Panel, Red, .35);
                if (snap->playing && playStep == step) led = st.trig ? White : mix(Panel, White, .45);
                if (latched || (ui.latched.empty() && step == focusStep)) {
                    frame = true;
                    frameColor = latched ? White : Orange;
                }
                if (st.trig && st.condition != TrigCondNone)
                    under = trigConditionName(st.condition);
                else if (st.trig && st.probability < 100)
                    under = std::to_string(st.probability) + "%";
                else if (st.trig && st.retrig > 1)
                    under = "x" + std::to_string(st.retrig);
                else if (st.slide)
                    under = "SLIDE";
            }
            p.round(r.x, r.y, r.w, r.h, 8, Panel2);
            p.round(r.x + 6, r.y + 6, r.w - 12, 22, 4, led);
            p.roundFrame(r.x, r.y, r.w, r.h, 8, frame ? frameColor : (i % 4 == 0 ? Dim : Line), frame ? 3 : 1);
            p.text(r.x, r.y + 34, r.w, r.h - 40, top, 18, Ink, Align::Center, true);
            if (!under.empty()) p.text(r.x - 3, r.y + r.h + 2, r.w + 6, 16, under, 11, Orange, Align::Center);
        }
    }
    void paint(Painter& p) {
        refresh();
        const int sel = ui.selectedTrack;
        const auto& tr = current();
        p.fill(0, 0, DesignWidth, DesignHeight, Bg);
        p.text(16, 14, 286, 34, "KINETAKT", 26, Ink, Align::Left, true);
        p.text(18, 48, 286, 18, "MODULAR · AUDIO 1–15 / SYNTHÉ 16", 11, Blue, Align::Left, true);
        // function keys
        panelKey(p, KeyTrk, "TRK", trkHold, Blue);
        panelKey(p, KeyPtn, "PTN", ptnHold, Blue);
        panelKey(p, KeyMute, "MUTE", muteMode, Green);
        panelKey(p, KeyFunc, "FUNC", funcLatch, Orange);
        panelKey(p, KeyPerf, "PERF", sceneView, Green);
        panelKey(p, KeySounds, "MODULAR", false, Dim);
        panelKey(p, KeyFile, "FICHIER", false, Blue);
        panelKey(p, KeyKit, "SONS ↑", false, Dim);
        panelKey(p, KeySong, snap->songPlaying ? "SONG ▶" : "SONG", snap->songPlaying, Green);
        panelKey(p, KeySettings, "RÉGLAGES", false, Blue);
        panelKey(p, KeyGenerate, "GÉNÉRER", false, Orange);
        panelKey(p, KeyPatternMenu, "COPIER…", false, Blue);
        {
            const auto outs = host.midiOutputs();
            const int out = host.midiOutput();
            p.round(KeyMidiOut.x, KeyMidiOut.y, KeyMidiOut.w, KeyMidiOut.h, 6, Panel2);
            p.roundFrame(KeyMidiOut.x, KeyMidiOut.y, KeyMidiOut.w, KeyMidiOut.h, 6, Line);
            p.text(KeyMidiOut.x + 10, KeyMidiOut.y + 4, KeyMidiOut.w - 20, 14, host.isPlugin() ? "DESTINATIONS MODULAR" : "DESTINATIONS MODULAR",
                   11, Muted, Align::Left, true);
            p.text(KeyMidiOut.x + 10, KeyMidiOut.y + 20, KeyMidiOut.w - 20, 24,
                   "Audio 1–15 · Synthé 16", 13, out >= 0 ? Blue : Muted, Align::Left,
                   true);
        }
        panelKey(p, PadUp, "▲", false, Blue);
        panelKey(p, PadLeft, "◀", false, Blue);
        panelKey(p, PadDown, "▼", false, Blue);
        panelKey(p, PadRight, "▶", false, Blue);
        p.text(16, 492, 286, 50,
               pressStep >= 0 || !ui.latched.empty() || focusStep >= 0 ? "pas choisi : ◀▶ micro · ▲▼ retrig"
                                                                       : "◀▶ pages de pas · ▲▼ pistes",
               11, Muted, Align::Center);
        panelKey(p, KeyFill, "FILL", snap->fill, Yellow);
        panelKey(p, KeyLive, "LIVE REC", record, Red);
        if (host.isPlugin())
            panelKey(p, KeyClock, "SYNC LIVE", true, Green);
        else
            panelKey(p, KeyClock, "CLOCK", snap->midiClockOut, Blue);
        panelKey(p, KeyRec, "REC", gridMode, Red, "grid");
        panelKey(p, KeyPlay, "▶", snap->playing, Green, "play");
        panelKey(p, KeyStop, "■", false, Blue, "stop");
        // screen and knobs
        const auto list = knobs();
        paintScreen(p, list);
        for (int i = 0; i < 8; ++i) {
            if (sceneView)
                drawPanelKnob(p, knobRect(i), macroKnob(i), i, dragMacro == i);
            else
                drawPanelKnob(p, knobRect(i), list[size_t(i)], i, dragKnob == i || knobRect(i).in(mouseX, mouseY));
        }
        static const char* pageKeys[6] = {"TRIG", "SRC", "—", "AMP", "—", "MOD"};
        for (int i = 0; i < 6; ++i) {
            const bool exists = pageForKey(i, false) >= 0;
            std::string under = i == 2 ? "FUNC: delay" : (i == 3 ? "FUNC: réverbe" : "");
            if (isMidi(sel) && i == 1) under = "notes";
            if (isMidi(sel) && i == 3) under = "CC";
            panelKey(p, pageKey(i), pageKeys[i], pageKeyActive(i), Blue, under);
            if (!exists) p.round(pageKey(i).x, pageKey(i).y, pageKey(i).w, pageKey(i).h, 6, Color{24, 30, 42});
            if (!exists) p.text(pageKey(i).x, pageKey(i).y, pageKey(i).w, pageKey(i).h, pageKeys[i], 12, Dim, Align::Center, true);
        }
        valueBox(p, trackBox(0), "LONGUEUR", std::to_string(tr.length) + " pas");
        valueBox(p, trackBox(1), "VITESSE", trigSpeedName(tr.speed));
        {
            const Rect r = trackBox(2), a{r.x, r.y, r.w / 2, r.h}, b{r.x + r.w / 2, r.y, r.w - r.w / 2, r.h};
            button(p, a, "SON", !isMidi(sel), Blue, 12);
            button(p, b, "MIDI", isMidi(sel), Yellow, 12);
        }
        if (isMidi(sel))
            valueBox(p, trackBox(3), "CANAL MIDI", std::to_string(tr.midiChannel + 1), Yellow);
        else
            valueBox(p, trackBox(3), "SAMPLE ▾", trackName(sel));
        button(p, trackSmall(0), "COPIER PISTE", false, Blue, 11);
        button(p, trackSmall(1), "COLLER PISTE", false, Blue, 11, trackClipboard != nullptr);
        button(p, trackSmall(2), "EFFACER PISTE", false, Red, 11);
        // page LEDs
        panelKey(p, KeyPage, "PAGE", false, Blue);
        const int playStep = snap->trigPlayStep[size_t(sel)];
        for (int page = 0; page < 4; ++page) {
            const auto r = stepPageRect(page);
            const bool usable = page < pages();
            const bool playingHere = playStep >= 0 && playStep / 16 == page && snap->playing;
            p.round(r.x, r.y, r.w, r.h, 6, Panel2);
            p.round(r.x + 8, r.y + 8, r.w - 16, 8, 3,
                    ui.stepPage == page ? Red : (playingHere ? mix(Panel, Red, .5) : (usable ? mix(Panel, Red, .15) : Panel)));
            p.text(r.x, r.y + 18, r.w, 20, std::to_string(page + 1) + ":" + std::to_string(std::max(1, pages())) + (usable ? "" : " +"), 11,
                   usable ? Ink : Dim, Align::Center, true);
        }
        button(p, FollowRect, "SUIVRE", follow, Green, 11);
        button(p, PageCopy, "COPIER PAGE", false, Blue, 11);
        button(p, PagePaste, "COLLER PAGE", false, Blue, 11, pageClipboard != nullptr);
        p.text(ModeInfo.x, ModeInfo.y, ModeInfo.w, ModeInfo.h, modeName(), 12,
               trkHold || ptnHold ? Blue : (muteMode ? Green : (record ? Red : Muted)), Align::Right, true);
        paintTrigKeys(p);
        // selection bar under the keys
        if (ui.latched.empty()) {
            const std::string hint =
                trkHold || ptnHold || muteMode || !gridMode
                    ? "TRK / PTN / MUTE : clique une touche · REC = revenir aux pas"
                    : (focusStep >= 0 && focusStep < tr.length ? "PAS " + std::to_string(focusStep + 1) +
                                                                     " choisi (orange) : page TRIG = ses réglages · re-clic = le retirer · "
                                                                     "clic droit = maintenir pour les locks"
                                                               : "Clic = poser un trig · clic droit = maintenir le pas (HOLD) : les "
                                                                 "potards posent des LOCKS · FUNC + clic = lock sans note");
            p.text(LatchInfo.x, LatchInfo.y, 1268, LatchInfo.h, hint, 12, focusStep >= 0 ? Orange : Muted, Align::Left, focusStep >= 0);
        } else {
            int locks = 0;
            for (int s : ui.latched) locks += tr.steps[size_t(s)].lockCount;
            std::string listText;
            for (size_t i = 0; i < ui.latched.size() && i < 8; ++i) {
                if (i) listText += ", ";
                listText += std::to_string(ui.latched[i] + 1);
            }
            if (ui.latched.size() > 8) listText += "…";
            p.text(LatchInfo.x, LatchInfo.y, LatchInfo.w, LatchInfo.h,
                   editScene >= 0 ? "HOLD pas " + listText + " — les potards écrivent dans la SCÈNE " + std::to_string(editScene + 1)
                                  : "HOLD pas " + listText + " · " + std::to_string(locks) + " lock(s) : les potards posent des LOCKS",
                   13, editScene >= 0 ? Green : Red, Align::Left, true);
            button(p, LatchCopy, "COPIER LES PAS", false, Blue, 12);
            button(p, LatchPaste, "COLLER ICI", false, Blue, 12, !stepClipboard.empty());
            button(p, LatchClear, "EFFACER LOCKS", false, Red, 12);
            button(p, LatchRelease, "RELÂCHER (Échap)", false, Blue, 12);
        }
        if (browserOpen) paintBrowser(p);
        // status bar
        p.fill(0, DesignHeight - 30, DesignWidth, 30, Panel);
        p.line(0, DesignHeight - 30, DesignWidth, DesignHeight - 30, Line);
        p.text(16, DesignHeight - 30, hover.empty() ? 1180 : 640, 30, ui.status, 12, Ink, Align::Left);
        std::string right = host.isPlugin() ? "lecture = transport de Live · Ctrl = FUNC · T = TRK · P = PTN"
                                            : "Espace = play · Ctrl = FUNC · T = TRK · P = PTN · 1–8 / Q–I = touches de pas";
        if (hover.empty())
            p.text(1000, DesignHeight - 30, 584, 30, right, 11, Muted, Align::Right);
        else
            p.text(664, DesignHeight - 30, 920, 30, hover, 11, Blue, Align::Right);
    }

    // ----- input -----
    int stepAt(int x, int y) const {
        if (trkHold || ptnHold || muteMode || !gridMode) return -1;
        for (int i = 0; i < 16; ++i)
            if (stepRect(i).in(x, y)) return ui.stepPage * 16 + i;
        return -1;
    }
    int trigKeyAt(int x, int y) const {
        for (int i = 0; i < 16; ++i)
            if (stepRect(i).in(x, y)) return i;
        return -1;
    }
    // A knob A–H or its cell on the screen.
    int knobAt(int x, int y) const {
        for (int i = 0; i < 8; ++i)
            if (knobRect(i).in(x, y) || cellRect(i).in(x, y)) return i;
        return -1;
    }
    bool knobTitleZone(int i, int x, int y) const {
        const auto k = knobRect(i), c = cellRect(i);
        return (k.in(x, y) && y < k.y + 34) || (c.in(x, y) && y < c.y + 24);
    }
    // Trig key pressed in TRK / PTN / MUTE / PADS mode (returns true when handled).
    bool trigKeyFunction(int i, bool right) {
        if (trkHold) {
            selectTrack(i);
            trkHold = false;
            status("Piste " + std::to_string(i + 1) + " · " + trackName(i) + (right ? "" : "."));
            if (right) trackMenu(i);
            return true;
        }
        if (ptnHold) {
            ptnHold = false;
            if (right)
                patternMenu(i);
            else
                selectPattern(i);
            return true;
        }
        if (muteMode) {
            if (right)
                engine.setTrackSolo(i, !snap->sequences[snap->sequence].tracks[size_t(i)].solo);
            else
                engine.setTrackMute(i, !snap->sequences[snap->sequence].tracks[size_t(i)].mute);
            changed();
            refresh();
            return true;
        }
        if (!gridMode) {
            if (right) {
                selectTrack(i);
                return true;
            }
            padDown = i;
            engine.trigPlayLive(i, -1, track(i).defaultVelocity, true, record && snap->playing);
            if (record && snap->playing) changed();
            return true;
        }
        return false;
    }
    void mouseDown(int x, int y, int button, int modifiers) {
        refresh();
        if (KeyKit.in(x, y) || KeySounds.in(x, y) || KeyMidiOut.in(x, y) || KeyClock.in(x, y)) {
            status("Sons, MIDI et bounce : utiliser les commandes de Modular.");
            return;
        }
        mouseX = x;
        mouseY = y;
        const bool right = button == 1;
        const int sel = ui.selectedTrack;
        gestureOpen = !right;
        gesturePushed = false;
        gesture = right ? "" : "mouse";
        if (browserOpen) {
            if (BrowserPanel.in(x, y)) {
                browserClick(x, y, right);
                return;
            }
            if (KeySounds.in(x, y)) {
                closeBrowser();
                return;
            }
        }
        // transport
        if (KeyPlay.in(x, y) || KeyStop.in(x, y) || KeyClock.in(x, y)) {
            if (snap->hostSync) {
                status("Le transport suit Ableton.");
                return;
            }
            if (KeyPlay.in(x, y)) togglePlay();
            if (KeyStop.in(x, y)) stop();
            if (KeyClock.in(x, y)) {
                engine.setMidiClockOut(!snap->midiClockOut);
                refresh();
                status(snap->midiClockOut ? "Horloge MIDI envoyée : dans Ableton, active Sync sur l'entrée loopMIDI."
                                          : "Horloge MIDI coupée.");
            }
            return;
        }
        if (KeyRec.in(x, y)) {
            if (func(modifiers)) {
                record = !record;
                funcLatch = false;
                status(record ? "LIVE REC : ce que tu joues (touches en mode PADS, clavier MIDI) s'enregistre pendant la lecture."
                              : "LIVE REC coupé.");
                return;
            }
            gridMode = !gridMode;
            trkHold = ptnHold = muteMode = false;
            status(gridMode ? "GRID : les touches posent les trigs."
                            : "PADS : les touches jouent les pistes 1–16 (REC pour revenir aux pas).");
            return;
        }
        if (KeyLive.in(x, y)) {
            record = !record;
            status(record ? "LIVE REC : ce que tu joues (touches en mode PADS, clavier MIDI) s'enregistre pendant la lecture."
                          : "LIVE REC coupé.");
            return;
        }
        if (KeyFill.in(x, y)) {
            fillMouse = true;
            engine.setFill(true);
            return;
        }
        // function keys
        if (KeyTrk.in(x, y)) {
            if (right) {
                trackMenu(sel);
                return;
            }
            trkHold = !trkHold;
            ptnHold = muteMode = false;
            status(trkHold ? "TRK : clique une touche de pas pour choisir la piste (clic droit = menu de la piste)." : "");
            return;
        }
        if (KeyPtn.in(x, y)) {
            if (right) {
                patternMenu(snap->sequence);
                return;
            }
            ptnHold = !ptnHold;
            trkHold = muteMode = false;
            status(ptnHold
                       ? "PTN : clique une touche pour changer de pattern (en fin de boucle si ça joue) · clic droit = copier / effacer."
                       : "");
            return;
        }
        if (KeyMute.in(x, y) || (KeyPtn.in(x, y) && func(modifiers))) {
            muteMode = !muteMode;
            trkHold = ptnHold = false;
            status(muteMode ? "MUTE : vert = la piste joue · clic = muet · clic droit = solo." : "");
            return;
        }
        if (KeyFunc.in(x, y)) {
            funcLatch = !funcLatch;
            status(funcLatch ? "FUNC : la prochaine touche fait sa fonction secondaire (FLTR = delay, AMP = réverbe, clic sur un pas = "
                               "lock sans note)."
                             : "");
            return;
        }
        if (KeyPerf.in(x, y)) {
            sceneView = !sceneView;
            status(sceneView ? "PERF : scènes et crossfader à l'écran, les potards A–H deviennent les macros M1–M8." : "");
            return;
        }
        if (KeySounds.in(x, y)) {
            openBrowser();
            return;
        }
        if (KeyFile.in(x, y)) {
            fileMenu();
            return;
        }
        if (KeyKit.in(x, y)) {
            kitMenu();
            return;
        }
        if (KeySong.in(x, y)) {
            songMenu();
            return;
        }
        if (KeySettings.in(x, y)) {
            settingsMenu();
            return;
        }
        if (KeyGenerate.in(x, y)) {
            generateMenu();
            return;
        }
        if (KeyPatternMenu.in(x, y)) {
            patternMenu(snap->sequence);
            return;
        }
        if (KeyMidiOut.in(x, y)) {
            deviceMenu(host.midiOutputs(), host.midiOutput(), "Aucune sortie MIDI", [&](int i) { host.selectMidiOutput(i); });
            return;
        }
        if (PadUp.in(x, y)) {
            arrow(KeyUp);
            return;
        }
        if (PadDown.in(x, y)) {
            arrow(KeyDown);
            return;
        }
        if (PadLeft.in(x, y)) {
            arrow(KeyLeft);
            return;
        }
        if (PadRight.in(x, y)) {
            arrow(KeyRight);
            return;
        }
        // screen header
        if (ScreenTrack.in(x, y)) {
            trackMenu(sel);
            return;
        }
        if (!right) {
            if (HeaderTempo.in(x, y)) {
                if (host.isPlugin()) {
                    status("Dans Ableton, le tempo suit Live.");
                    return;
                }
                dragHeader = 0;
                dragStart = snap->tempo;
                dragStartY = y;
                dragStartX = x;
                dragMoved = false;
                return;
            }
            if (HeaderSwing.in(x, y)) {
                dragHeader = 1;
                dragStart = pattern().swing;
                dragStartY = y;
                dragStartX = x;
                dragMoved = false;
                return;
            }
            if (HeaderMaster.in(x, y)) {
                dragHeader = 2;
                dragStart = pattern().masterLength;
                dragStartY = y;
                dragStartX = x;
                dragMoved = false;
                return;
            }
        }
        // page keys
        for (int i = 0; i < 6; ++i)
            if (pageKey(i).in(x, y)) {
                pressPageKey(i, func(modifiers));
                return;
            }
        // track settings
        if (trackBox(0).in(x, y)) {
            if (right)
                lengthMenu();
            else {
                dragHeader = 3;
                dragStart = current().length;
                dragStartY = y;
                dragStartX = x;
                dragMoved = false;
            }
            return;
        }
        if (trackBox(1).in(x, y)) {
            speedMenu();
            return;
        }
        if (trackBox(2).in(x, y)) {
            setType(sel, x < trackBox(2).x + trackBox(2).w / 2 ? TrigTrackType::Audio : TrigTrackType::Midi);
            return;
        }
        if (trackBox(3).in(x, y)) {
            if (isMidi(sel))
                channelMenu(sel);
            else
                loadSample(sel);
            return;
        }
        if (trackSmall(0).in(x, y)) {
            trackClipboard = std::make_unique<TrigTrack>(current());
            status("Piste copiée.");
            return;
        }
        if (trackSmall(1).in(x, y) && trackClipboard) {
            engine.trigSetTrack(sel, *trackClipboard);
            changed();
            refresh();
            status("Piste collée.");
            return;
        }
        if (trackSmall(2).in(x, y)) {
            engine.trigClearTrack(sel);
            ui.latched.clear();
            focusStep = -1;
            changed();
            refresh();
            status("Pas de la piste effacés.");
            return;
        }
        // page LEDs
        if (KeyPage.in(x, y)) {
            ui.stepPage = pages() > 0 ? (ui.stepPage + 1) % pages() : 0;
            return;
        }
        for (int page = 0; page < 4; ++page)
            if (stepPageRect(page).in(x, y)) {
                if (page < pages())
                    ui.stepPage = page;
                else
                    extendMenu(page);
                return;
            }
        if (FollowRect.in(x, y)) {
            follow = !follow;
            saveSettings();
            return;
        }
        if (PageCopy.in(x, y)) {
            copyPage();
            return;
        }
        if (PagePaste.in(x, y)) {
            pastePage();
            return;
        }
        // trig keys
        const int keyIndex = trigKeyAt(x, y);
        if (keyIndex >= 0 && trigKeyFunction(keyIndex, right)) return;
        const int step = stepAt(x, y);
        if (step >= 0) {
            if (step >= current().length) {
                extendMenu(step / 16);
                return;
            }
            if (right || (modifiers & ModShift) || func(modifiers)) {
                funcLatch = false;
                toggleLatch(step);
                return;
            }
            // Click on an empty step: trig + chosen. Click on another trig: chosen (edited on TRIG page).
            // Click again on the chosen trig: removed on release (unless the wheel locked something meanwhile).
            const bool has = current().steps[size_t(step)].trig;
            pressStep = step;
            if (!has) {
                engine.trigToggle(sel, step);
                focusStep = step;
                paintStep = step;
                paintValue = true;
                pressPending = false;
                changed();
                refresh();
            } else if (focusStep != step && ui.latched.empty()) {
                focusStep = step;
                paintStep = -1;
                pressPending = false;
            } else {
                paintStep = step;
                paintValue = false;
                pressPending = true;
            }
            return;
        }
        if (!ui.latched.empty()) {
            if (LatchClear.in(x, y)) {
                clearLatchedLocks();
                return;
            }
            if (LatchCopy.in(x, y)) {
                copySteps();
                return;
            }
            if (LatchPaste.in(x, y)) {
                pasteSteps();
                return;
            }
            if (LatchRelease.in(x, y)) {
                ui.latched.clear();
                status("Sélection relâchée.");
                return;
            }
        }
        // PERF view: scenes, crossfader, macros
        if (sceneView) {
            for (int i = 0; i < TrigScenes; ++i)
                if (sceneRect(i).in(x, y)) {
                    if (right)
                        sceneMenu(i);
                    else {
                        editScene = editScene == i ? -1 : i;
                        status(editScene >= 0 ? "Scène " + std::to_string(i + 1) +
                                                    " en édition : quitte PERF et tourne les potards de n'importe quelle piste."
                                              : "Édition de scène terminée.");
                    }
                    return;
                }
            const Rect grab{Crossfader.x - 20, Crossfader.y, Crossfader.w + 40, Crossfader.h};
            if (grab.in(x, y)) {
                if (right) {
                    learnFader = true;
                    status("MIDI Learn du crossfader : tourne un potard de ton contrôleur.");
                } else {
                    dragFader = true;
                    setFader(double(x - Crossfader.x) / Crossfader.w);
                }
                return;
            }
            const int m = knobAt(x, y);
            if (m >= 0) {
                if (right)
                    macroMenu(m);
                else {
                    dragMacro = m;
                    dragStart = macros[size_t(m)].value;
                    dragStartY = y;
                    dragStartX = x;
                    dragMoved = false;
                }
            }
            return;
        }
        // screen: effect selection, bypass, ping-pong
        if (fxPage()) {
            const int slot = fxSlot();
            if (ScreenAction.in(x, y) && snap->edits[size_t(sel)].inserts[size_t(slot)].effect != InsertEffect::None) {
                engine.setInsertBypass(sel, slot, !snap->edits[size_t(sel)].inserts[size_t(slot)].bypass);
                changed();
                refresh();
                return;
            }
            if (ScreenSub.in(x, y) || (Graph.in(x, y) && snap->edits[size_t(sel)].inserts[size_t(slot)].effect == InsertEffect::None)) {
                effectMenu(slot);
                return;
            }
        }
        if (ui.page == sharedPage(sel) && ScreenAction.in(x, y)) {
            SendFx fx = snap->sendFx;
            fx.delayPingPong = !fx.delayPingPong;
            engine.setSendFx(fx);
            changed();
            refresh();
            status(fx.delayPingPong ? "Delay en ping-pong (gauche / droite)." : "Delay stéréo normal.");
            return;
        }
        // knobs A–H (or their cells on the screen)
        const int i = knobAt(x, y);
        if (i >= 0) {
            const auto list = knobs();
            const auto& k = list[size_t(i)];
            if (!k.kind || !k.enabled) return;
            if (right) {
                if (k.scene) {
                    engine.trigClearSceneValue(editScene, sel, k.id);
                    changed();
                    refresh();
                    status("Valeur retirée de la scène.");
                } else if (k.locked) {
                    for (int s : ui.latched) engine.trigClearLock(sel, s, k.id);
                    changed();
                    refresh();
                    status("Lock retiré.");
                } else if (k.ccSlot >= 0 && ui.latched.empty()) {
                    engine.trigSetCcBase(sel, k.ccSlot, -1);
                    changed();
                    refresh();
                    status("Ce CC n'est plus envoyé.");
                } else if (k.kind == 1) {
                    lastParam = k.id;
                    lastTrack = sel;
                    status("Potard mémorisé : PERF puis clic droit sur une macro pour l'y assigner.");
                }
                return;
            }
            const auto now = std::chrono::steady_clock::now();
            if (lastKnobClick == i && lastKnobClean && now - lastKnobTime < std::chrono::milliseconds(350)) {
                lastKnobClick = -1;
                resetKnob(k);
                return;
            }
            lastKnobClick = i;
            lastKnobTime = now;
            lastKnobClean = false;
            dragKnob = i;
            dragStart = k.value;
            dragStartY = y;
            dragStartX = x;
            dragMoved = false;
            if (k.kind == 1) {
                lastParam = k.id;
                lastTrack = sel;
            }
            return;
        }
    }
    // Arrow keys: with a step held / chosen → micro-timing (◀ ▶) and retrig (▲ ▼), like holding a trig key.
    void arrow(int code) {
        const auto targets = !ui.latched.empty() ? ui.latched : (pressStep >= 0 ? std::vector<int>{pressStep} : fieldTargets());
        if (!targets.empty() && gridMode && !trkHold && !ptnHold && !muteMode) {
            const TrigStep& st = current().steps[size_t(targets.front())];
            if (code == KeyLeft || code == KeyRight) {
                setField(Field::Micro, st.micro + (code == KeyRight ? 1 : -1));
                status("Micro-timing : " + std::to_string(int(current().steps[size_t(targets.front())].micro)) + "/24 de pas.");
            } else {
                setField(Field::Retrig, st.retrig + (code == KeyUp ? 1 : -1));
                status("Retrig : x" + std::to_string(int(current().steps[size_t(targets.front())].retrig)) + ".");
            }
            pressPending = false;
            return;
        }
        if (code == KeyLeft) ui.stepPage = std::max(0, ui.stepPage - 1);
        if (code == KeyRight) ui.stepPage = std::min(pages() - 1, ui.stepPage + 1);
        if (code == KeyUp) selectTrack(ui.selectedTrack - 1);
        if (code == KeyDown) selectTrack(ui.selectedTrack + 1);
    }
    void mouseMove(int x, int y, int modifiers) {
        mouseX = x;
        mouseY = y;
        // Knobs and values follow the mouse up/down AND left/right.
        const int dy = (dragStartY - y) + (x - dragStartX);
        if (std::abs(dragStartY - y) + std::abs(x - dragStartX) > 3) dragMoved = true;
        const bool fine = (modifiers & ModShift) != 0;
        if ((dragKnob >= 0 || dragMacro >= 0 || dragHeader >= 0) && !dragMoved) return;
        if (dragKnob >= 0) {
            knobAbsolute(dragKnob, dragStart, dy, fine);
            return;
        }
        if (dragMacro >= 0) {
            setMacro(dragMacro, dragStart + dy / (fine ? 800. : 200.));
            return;
        }
        if (dragFader) {
            setFader(double(x - Crossfader.x) / Crossfader.w);
            return;
        }
        if (dragHeader == 0) {
            engine.setTempo(std::round((dragStart + dy * (fine ? .05 : .5)) * 10) / 10);
            changed();
            return;
        }
        if (dragHeader == 1) {
            engine.trigSetSwing(int(std::lround(dragStart + dy / 6.)));
            changed();
            return;
        }
        if (dragHeader == 2) {
            engine.trigSetMasterLength(int(std::lround(dragStart + dy / 5.)));
            changed();
            return;
        }
        if (dragHeader == 3) {
            refresh();
            setTrackLength(int(std::lround(dragStart + dy / 5.)));
            return;
        }
        if (paintStep < 0 && dragHeader < 0) {
            const auto help = helpAt(x, y);
            if (help != hover) {
                hover = help;
                repaintFlag = true;
            }
        }
        if (paintStep >= 0) {
            const int step = stepAt(x, y);
            if (step >= 0 && step != paintStep && step < current().length) {
                refresh();
                if (pressPending) applyPress();
                pressStep = -1;
                if (current().steps[size_t(step)].trig != paintValue) {
                    engine.trigToggle(ui.selectedTrack, step);
                    changed();
                }
                paintStep = step;
            }
        }
    }
    void applyPress() {
        const int step = pressStep;
        pressPending = false;
        if (step < 0 || step >= current().length || !current().steps[size_t(step)].trig) return;
        if (step == focusStep) focusStep = -1;
        engine.trigToggle(ui.selectedTrack, step);
        refresh();
        auto it = std::find(ui.latched.begin(), ui.latched.end(), step);
        if (it != ui.latched.end() && current().steps[size_t(step)].lockCount == 0) ui.latched.erase(it);
        changed();
        refresh();
    }
    void mouseUp() {
        if (padDown >= 0) {
            engine.trigPlayLive(padDown, -1, 0, false, false);
            padDown = -1;
        }
        if (pressPending) {
            refresh();
            applyPress();
        }
        pressStep = -1;
        if (fillMouse) {
            fillMouse = false;
            engine.setFill(fillKey);
        }
        const bool macro = dragMacro >= 0;
        const int clickedKnob = dragKnob, clickedHeader = dragHeader;
        const bool clicked = !dragMoved;
        if (clickedKnob >= 0) lastKnobClean = clicked;
        dragKnob = dragMacro = dragHeader = paintStep = -1;
        if (clicked && clickedHeader >= 0) {
            dragFader = false;
            gestureOpen = false;
            gesture.clear();
            headerMenu(clickedHeader);
            return;
        }
        if (clicked && clickedKnob >= 0 && knobMenu(clickedKnob)) {
            dragFader = false;
            gestureOpen = false;
            gesture.clear();
            return;
        }
        dragFader = false;
        gestureOpen = false;
        gesture.clear();
        if (macro) saveSettings();
    }
    void wheel(int x, int y, int delta, int modifiers) {
        refresh();
        const bool fine = (modifiers & ModShift) != 0;
        if (pressStep >= 0) {
            wheelLock(delta, fine);
            return;
        }
        gestureOpen = false;
        gesture = "wheel " + std::to_string(x / 40) + "," + std::to_string(y / 40);
        if (browserOpen && BrowserPanel.in(x, y)) {
            browserScroll = std::clamp(browserScroll - delta * 3, 0, std::max(0, int(browserFiles.size()) - BrowserRows));
            return;
        }
        if (HeaderTempo.in(x, y)) {
            if (!host.isPlugin()) {
                engine.setTempo(snap->tempo + delta * (fine ? .1 : 1.));
                changed();
            }
            return;
        }
        if (HeaderSwing.in(x, y)) {
            engine.trigSetSwing(pattern().swing + delta);
            changed();
            return;
        }
        if (HeaderMaster.in(x, y)) {
            engine.trigSetMasterLength(pattern().masterLength + delta);
            changed();
            return;
        }
        if (trackBox(0).in(x, y)) {
            setTrackLength(current().length + delta);
            return;
        }
        if (sceneView) {
            if (Rect{Crossfader.x - 20, Crossfader.y, Crossfader.w + 40, Crossfader.h}.in(x, y)) {
                setFader(snap->crossfader + delta * (fine ? .01 : .05));
                return;
            }
            const int m = knobAt(x, y);
            if (m >= 0) {
                setMacro(m, macros[size_t(m)].value + delta / (fine ? 400. : 100.));
                saveSettings();
            }
            return;
        }
        const int i = knobAt(x, y);
        if (i >= 0) {
            const auto list = knobs();
            const auto& k = list[size_t(i)];
            if (k.ccSlot >= 0 && knobTitleZone(i, x, y)) {
                TrigTrack config = current();
                config.ccNumber[size_t(k.ccSlot)] =
                    uint8_t(std::clamp(int(config.ccNumber[size_t(k.ccSlot)]) + delta, 0, int(TrigCcAftertouch)));
                if (config.ccNumber[size_t(k.ccSlot)] >= TrigCcPitchBend)
                    status("Au-delà du CC 127 : PITCH BEND puis AFTERTOUCH (pression de canal).");
                engine.trigSetTrackConfig(ui.selectedTrack, config);
                changed();
                refresh();
                return;
            }
            knobDelta(i, delta * (fine ? .25 : 1.));
            return;
        }
        if (y >= StepY && y < StepY + StepH && gridMode && !trkHold && !ptnHold && !muteMode) {
            ui.stepPage = std::clamp(ui.stepPage - delta, 0, pages() - 1);
            return;
        }
        if (Screen.in(x, y)) selectTrack(ui.selectedTrack - delta);
    }
    // Hold a step and turn the wheel: locks the last touched parameter on that step.
    void wheelLock(int delta, bool fine) {
        const int t = ui.selectedTrack, step = pressStep;
        gestureOpen = true;
        gesture = "lock";
        if (lastParam < 0 || lastTrack != t || lastParam >= TrigParamCount || !paramFits(isMidi(t), lastParam)) {
            status("Touche d'abord un potard de cette piste, puis maintiens un pas et tourne la molette pour le verrouiller.");
            return;
        }
        const auto& st = current().steps[size_t(step)];
        const int at = st.findLock(lastParam);
        const double from =
            at >= 0 ? st.locks[size_t(at)].value / double(TrigLockResolution) : trigTrackBase(snap->edits[size_t(t)], current(), lastParam);
        const double v = std::clamp(from + delta * (fine ? .25 : 1.) / paramResolution(lastParam), 0., 1.);
        if (lastParam >= TrigFxFirst && lastParam < TrigCcFirst) {
            const int slot = (lastParam - TrigFxFirst) / 6;
            if (snap->edits[size_t(t)].inserts[size_t(slot)].bypass) engine.setInsertBypass(t, slot, false);
        }
        pressPending = false;
        paintStep = -1;
        if (!engine.trigSetLock(t, step, lastParam, v)) {
            status("Ce pas a déjà 8 locks.");
            return;
        }
        changed();
        refresh();
        status("LOCK " + trigParamName(lastParam, &snap->edits[size_t(t)]) + " = " + trigParamDisplay(lastParam, v) + " sur le pas " +
               std::to_string(step + 1) + " (le trig reste en place).");
    }
    // Double-click on a knob: removes its lock / scene value, otherwise restores the default.
    void resetKnob(const Knob& k) {
        const int t = ui.selectedTrack;
        if (k.scene) {
            engine.trigClearSceneValue(editScene, t, k.id);
            changed();
            refresh();
            status("Valeur retirée de la scène.");
            return;
        }
        if (k.locked) {
            for (int s : ui.latched) engine.trigClearLock(t, s, k.id);
            changed();
            refresh();
            status("Lock retiré.");
            return;
        }
        if (k.kind == 1) {
            if (trigIsCc(k.id)) {
                engine.trigSetCcBase(t, k.id - TrigCcFirst, -1);
                changed();
                refresh();
                status("Ce CC n'est plus envoyé.");
                return;
            }
            double value = 0;
            if (trigIsSend(k.id))
                value = 0;
            else if (trigIsExtra(k.id)) {
                const TrigTrack defaults;
                value = defaults.extra[size_t(k.id - TrigExtraFirst)] / double(TrigLockResolution);
            } else if (k.id < TrigFxFirst) {
                const PadEdit defaults;
                value = trigParamBase(defaults, k.id);
            } else {
                PadEdit d = snap->edits[size_t(t)];
                const int slot = (k.id - TrigFxFirst) / 6;
                d.inserts[size_t(slot)] = defaultInsertState(d.inserts[size_t(slot)].effect);
                value = trigParamBase(d, k.id);
            }
            setParam(t, k.id, value, false);
        } else if (k.kind == 6) {
            const TrigTrack d;
            const int values[4] = {d.arpMode, d.arpSpeed, d.arpOctaves - 1, (d.arpGate - 5) / 5};
            setArp(k.id, values[k.id]);
        } else if (k.kind == 2) {
            const TrigTrack defaults;
            int value = 0;
            switch (Field(k.id)) {
            case Field::Note: value = defaults.defaultNote; break;
            case Field::Velocity: value = ui.latched.empty() ? defaults.defaultVelocity : 100; break;
            case Field::Length: value = defaults.defaultLength; break;
            case Field::Probability: value = 100; break;
            case Field::Retrig: value = 1; break;
            default: value = 0; break;
            }
            setField(Field(k.id), value);
        } else if (k.kind == 3) {
            const TrigLfo defaults;
            int value = 0;
            switch (k.id) {
            case 0: value = defaults.wave; break;
            case 1: value = defaults.speed; break;
            case 2: value = 0; break;
            case 3: value = 0; break;
            case 4: value = defaults.mode; break;
            default: return;
            }
            if (k.id == 2) value = 0;
            setLfoField(k.id, value);
        } else if (k.kind == 5) {
            const SendFx d;
            const double values[8] = {
                d.reverbDecay,         d.reverbSize, d.reverbTone, d.reverbReturn, d.delayDivision / double(DelayDivisions - 1),
                d.delayFeedback / .95, d.delayTone,  d.delayReturn};
            setShared(k.id, values[k.id]);
        } else
            return;
        status("Valeur par défaut (double-clic).");
    }
    void paintWaveform(Painter& p, const Rect& area) {
        const int sel = ui.selectedTrack;
        const auto& wave = snap->waveforms[size_t(sel)];
        if (wave.empty()) {
            p.text(area.x, area.y, area.w, area.h, "Importer un fichier dans la piste audio de Modular, ou glisser un WAV ici", 13, ScreenDim,
                   Align::Center);
            return;
        }
        double start = snap->edits[size_t(sel)].start, end = snap->edits[size_t(sel)].end;
        if (const TrigStep* st = firstLatched()) {
            const int a = st->findLock(TrigStart), b = st->findLock(TrigEnd);
            if (a >= 0) start = st->locks[size_t(a)].value / double(TrigLockResolution);
            if (b >= 0) end = st->locks[size_t(b)].value / double(TrigLockResolution);
        }
        float top = 1e-6f;
        for (float v : wave) top = std::max(top, v);
        const Rect r{area.x, area.y + 22, area.w, area.h - 22};
        const int mid = r.y + r.h / 2;
        for (int x = 0; x < r.w; ++x) {
            const size_t index = std::min(wave.size() - 1, size_t(x) * wave.size() / size_t(r.w));
            const double pos = double(x) / r.w;
            const int h = std::max(1, int(wave[index] / top * (r.h / 2 - 2)));
            p.fill(r.x + x, mid - h, 1, 2 * h, pos >= std::min(start, end) && pos <= std::max(start, end) ? Blue : ScreenLine);
        }
        const int sx = r.x + int(std::clamp(start, 0., 1.) * r.w), ex = r.x + int(std::clamp(end, 0., 1.) * r.w);
        for (int step = 0; step < current().length; ++step) {
            const auto& st = current().steps[size_t(step)];
            const int at = st.findLock(TrigStart);
            if (at < 0) continue;
            p.fill(r.x + int(st.locks[size_t(at)].value / double(TrigLockResolution) * r.w), r.y, 1, r.h, Orange);
        }
        p.fill(sx - 1, r.y, 2, r.h, Green);
        p.fill(ex - 1, r.y, 2, r.h, Red);
        char text[96];
        std::snprintf(text, sizeof(text), "%s · %.2f s · START %d %% · END %d %%", trackName(sel).c_str(), snap->durations[size_t(sel)],
                      int(std::lround(start * 100)), int(std::lround(end * 100)));
        p.text(area.x, area.y, area.w, 18, text, 12, ScreenInk, Align::Left, true);
    }
    std::string helpAt(int x, int y) const {
        if (browserOpen && BrowserPanel.in(x, y)) return "";
        if (trigKeyAt(x, y) >= 0) {
            if (trkHold) return "Clic = choisir cette piste · clic droit = menu de la piste";
            if (ptnHold) return "Clic = pattern (en fin de boucle) · clic droit = copier / coller / effacer";
            if (muteMode) return "Clic = muet / actif · clic droit = solo";
            if (!gridMode) return "Clic = jouer la piste (enregistré si LIVE REC) · clic droit = la choisir";
            return "Clic = trig · re-clic = retirer · clic droit = HOLD (les potards posent des locks) · maintenir + molette = lock · FUNC "
                   "+ clic = lock sans note";
        }
        if (knobAt(x, y) >= 0)
            return sceneView ? "Macro : glisser ou molette · clic droit = assigner le dernier potard touché / MIDI Learn"
                             : "Glisser (haut / droite) ou molette, Maj = fin · double-clic = défaut / retirer le lock · clic = liste pour "
                               "certains";
        if (KeyTrk.in(x, y)) return "TRK puis une touche de pas = choisir la piste · clic droit = menu de la piste";
        if (KeyPtn.in(x, y)) return "PTN puis une touche de pas = choisir le pattern";
        if (KeyMute.in(x, y)) return "Mode MUTE : les touches de pas montrent quelles pistes jouent";
        if (KeyFunc.in(x, y)) return "FUNC (ou Ctrl) : fonctions secondaires en orange";
        if (KeyPerf.in(x, y)) return "PERF : scènes, crossfader, et les potards A–H deviennent les 8 macros";
        if (KeyRec.in(x, y)) return "REC = GRID (poser les pas) ↔ PADS (jouer les pistes) · FUNC + REC = LIVE REC";
        for (int i = 0; i < 6; ++i)
            if (pageKey(i).in(x, y))
                return "Pages de potards (F1–F6) · FUNC + FLTR = delay, FUNC + AMP = réverbe · re-clic sur FX = emplacement suivant";
        if (HeaderTempo.in(x, y) || HeaderSwing.in(x, y) || HeaderMaster.in(x, y)) return "Clic = liste · glisser ou molette";
        if (ScreenTrack.in(x, y)) return "Menu de la piste : charger, type, canal, sortie, copier…";
        if (KeyFill.in(x, y)) return "Maintenir (ou touche F) : joue les trigs FILL";
        if (KeyPage.in(x, y)) return "Page de pas suivante (une piste peut faire 64 pas)";
        return "";
    }
    void key(int code, bool down, int modifiers) {
        refresh();
        gestureOpen = false;
        gesture.clear();
        if (code == 'F') {
            fillKey = down;
            engine.setFill(down || fillMouse);
            return;
        }
        // T / P held = TRK / PTN held, like on the machine.
        if (code == 'T' || code == 'P') {
            if (!(modifiers & ModControl)) {
                (code == 'T' ? trkHold : ptnHold) = down;
                if (down) (code == 'T' ? ptnHold : trkHold) = false;
                return;
            }
        }
        // 1–8 and Q–I: the 16 trig keys.
        {
            static const char row[] = "12345678QWEYUI";
            const std::string top = "12345678", bottom = "QWERTYUI";
            int index = -1;
            const auto a = top.find(char(code)), b = bottom.find(char(code));
            if (a != std::string::npos) index = int(a);
            if (b != std::string::npos && !(modifiers & ModControl)) index = 8 + int(b);
            (void)row;
            if (index >= 0 && !(modifiers & ModControl)) {
                if (!down) {
                    if (padDown == index) {
                        engine.trigPlayLive(index, -1, 0, false, false);
                        padDown = -1;
                    }
                    return;
                }
                if (trigKeyFunction(index, false)) return;
                const int step = ui.stepPage * 16 + index;
                if (step >= current().length) return;
                if (modifiers & ModShift)
                    toggleLatch(step);
                else {
                    const bool has = current().steps[size_t(step)].trig;
                    if (!has || focusStep == step) {
                        engine.trigToggle(ui.selectedTrack, step);
                        focusStep = has ? -1 : step;
                    } else
                        focusStep = step;
                    changed();
                    refresh();
                }
                return;
            }
        }
        if (!down) return;
        if (modifiers & ModControl) {
            if (code == 'S') {
                saveProject((modifiers & ModShift) != 0);
                return;
            }
            if (code == 'O') {
                openProject("project");
                return;
            }
            if (code == 'N') {
                newProject();
                return;
            }
            if (code == 'Z') {
                undo((modifiers & ModShift) != 0);
                return;
            }
            if (code == 'Y') {
                undo(true);
                return;
            }
            if (code == 'R') {
                record = !record;
                status(record ? "LIVE REC armé." : "LIVE REC coupé.");
                return;
            }
            if (code == 'C') {
                if (!ui.latched.empty())
                    copySteps();
                else {
                    trackClipboard = std::make_unique<TrigTrack>(current());
                    status("Piste copiée.");
                }
                return;
            }
            if (code == 'V') {
                if (!ui.latched.empty() && !stepClipboard.empty())
                    pasteSteps();
                else if (trackClipboard) {
                    engine.trigSetTrack(ui.selectedTrack, *trackClipboard);
                    changed();
                    status("Piste collée.");
                }
                return;
            }
            return;
        }
        switch (code) {
        case KeySpace:
            if (!host.isPlugin()) togglePlay();
            break;
        case KeyEscape:
            if (browserOpen) {
                closeBrowser();
                break;
            }
            ui.latched.clear();
            focusStep = -1;
            trkHold = ptnHold = muteMode = funcLatch = false;
            if (editScene >= 0) {
                editScene = -1;
                status("Édition de scène terminée.");
            } else
                status("Sélection relâchée.");
            break;
        case KeyDelete:
        case KeyBack: clearLatchedLocks(); break;
        case KeyLeft:
        case KeyRight:
        case KeyUp:
        case KeyDown: arrow(code); break;
        case 'M':
            muteMode = !muteMode;
            trkHold = ptnHold = false;
            break;
        default:
            if (code >= KeyF1 && code < KeyF1 + 6) pressPageKey(code - KeyF1, (modifiers & ModShift) != 0);
            break;
        }
    }
    void midiIn(unsigned packed) {
        const int statusByte = packed & 255, type = statusByte & 0xF0, channel = statusByte & 15, data1 = (packed >> 8) & 127,
                  data2 = (packed >> 16) & 127;
        if (type == 0xB0) {
            if (learnFader) {
                faderChannel = channel;
                faderCc = data1;
                learnFader = false;
                saveSettings();
                status("Crossfader appris sur CC " + std::to_string(data1) + ".");
                return;
            }
            if (faderCc == data1 && faderChannel == channel) {
                setFader(data2 / 127.);
                return;
            }
            if (learnMacro >= 0) {
                auto& m = macros[size_t(learnMacro)];
                m.midiChannel = channel;
                m.midiCc = data1;
                status("M" + std::to_string(learnMacro + 1) + " apprise sur CC " + std::to_string(data1) + ".");
                learnMacro = -1;
                saveSettings();
                return;
            }
            for (int i = 0; i < 8; ++i)
                if (macros[size_t(i)].midiCc == data1 && macros[size_t(i)].midiChannel == channel) {
                    refresh();
                    setMacro(i, data2 / 127.);
                }
            return;
        }
        if (type == 0x90 || type == 0x80) {
            refresh();
            const bool pressed = type == 0x90 && data2 > 0;
            const bool rec = record && snap->playing;
            if (padMode && data1 >= 36 && data1 < 36 + TrigTracks) {
                const int t = data1 - 36;
                engine.trigPlayLive(t, -1, pressed ? data2 : 64, pressed, rec);
                if (pressed && rec) changed();
                return;
            }
            engine.trigPlayLive(ui.selectedTrack, data1, pressed ? data2 : 64, pressed, rec);
            if (pressed && rec) changed();
        }
    }
    uint64_t signature() const {
        uint64_t h = 1469598103934665603ull;
        auto mixIn = [&](const void* data, size_t size) {
            const auto* b = static_cast<const unsigned char*>(data);
            for (size_t i = 0; i < size; ++i) {
                h ^= b[i];
                h *= 1099511628211ull;
            }
        };
        auto value = [&](auto v) { mixIn(&v, sizeof(v)); };
        value(snap->playing);
        value(snap->songPlaying);
        value(snap->sequence);
        value(snap->queuedSequence);
        value(snap->tempo);
        value(snap->fill);
        value(snap->crossfader);
        value(ui.stepPage);
        value(ui.page);
        value(ui.dirty);
        mixIn(snap->trigPlayStep.data(), sizeof(snap->trigPlayStep));
        mixIn(snap->trigFlash.data(), sizeof(snap->trigFlash));
        for (float peak : snap->trackPeaks) value(int(peak > 1e-5f ? std::lround((20 * std::log10(peak) + 48) * 4) : 0));
        for (double lfo : snap->trigLfo) value(int(std::lround(lfo * 60)));
        if (snap->queuedSequence >= 0 && snap->queuedSequence != snap->sequence) value((tickCount / 8) % 2);
        mixIn(ui.status.data(), ui.status.size());
        return h;
    }
    bool tick() {
        ++tickCount;
        refresh();
        ui.liveTrack = ui.selectedTrack;
        ui.livePads = padMode;
        ui.liveRecord = record;
        if (ui.liveRecorded.exchange(false)) changed();
        if (follow && snap->playing) {
            const int step = snap->trigPlayStep[ui.selectedTrack];
            if (step >= 0 && paintStep < 0) ui.stepPage = std::clamp(step / 16, 0, pages() - 1);
        }
        const uint64_t now = signature();
        const bool repaint = repaintFlag || now != lastSignature;
        repaintFlag = false;
        lastSignature = now;
        return repaint;
    }
};

TrigUI::TrigUI(Engine& engine, Host& host, std::string baseDirectory)
    : impl(std::make_unique<Impl>(*this, engine, host, std::filesystem::u8path(baseDirectory))) {
    status = "Bienvenue dans KINETAKT : clique sur les pas pour poser des trigs, clic droit pour les sélectionner et poser des locks.";
}
TrigUI::~TrigUI() = default;
void TrigUI::paint(Painter& p) { impl->paint(p); }
void TrigUI::mouseDown(int x, int y, int b, int m) {
    impl->repaintFlag = true;
    impl->mouseDown(x, y, b, m);
}
void TrigUI::mouseMove(int x, int y, int m) {
    const bool dragging = impl->dragKnob >= 0 || impl->dragMacro >= 0 || impl->dragHeader >= 0 || impl->dragFader || impl->paintStep >= 0;
    if (dragging) impl->repaintFlag = true;
    if (impl->knobAt(impl->mouseX, impl->mouseY) != impl->knobAt(x, y)) impl->repaintFlag = true;
    impl->mouseMove(x, y, m);
}
void TrigUI::mouseUp(int, int, int) {
    impl->repaintFlag = true;
    impl->mouseUp();
}
void TrigUI::wheel(int x, int y, int d, int m) {
    impl->repaintFlag = true;
    impl->wheel(x, y, d, m);
}
void TrigUI::key(int c, bool d, int m) {
    impl->repaintFlag = true;
    impl->key(c, d, m);
}
void TrigUI::midiIn(unsigned packed) {
    impl->repaintFlag = true;
    impl->midiIn(packed);
}
bool TrigUI::tick() { return impl->tick(); }
bool TrigUI::wantsClose() { return impl->confirmDiscard(); }
void TrigUI::audioThreadNote(unsigned) {
    // Modular owns live MIDI routing and recording; never mutate UI state on its audio thread.
}

void TrigUI::dropFile(int x, int y, const std::string& path) {
    impl->repaintFlag = true;
    impl->refresh();
    int target = selectedTrack;
    if (impl->trkHold || !impl->gridMode || impl->muteMode) {
        const int key = impl->trigKeyAt(x, y);
        if (key >= 0) target = key;
    }
    const auto extension = std::filesystem::u8path(path).extension().u8string();
    std::string lower = extension;
    for (auto& c : lower) c = char(std::tolower(static_cast<unsigned char>(c)));
    if (false) {
        impl->addToPool(path, true); // dropped on the SAMPLE knob: pool + this track (or the selected steps)
    } else if (lower == ".wav") {
        impl->selectTrack(target);
        impl->loadSampleFile(target, path);
    } else
        status = "Seuls les fichiers WAV peuvent être glissés sur une piste.";
}
void TrigUI::loadDemo() {
    auto& e = impl->engine;
    impl->loadKit();
    e.setTempo(122);
    // Bass: its FILTRE page (low-pass, resonance, a little envelope), closed further by scene B / macro 6.
    {
        lab::TrigTrack bass;
        bass.length = 12;
        bass.extra[size_t(TrigFilterFreq - TrigExtraFirst)] = 560;
        bass.extra[size_t(TrigFilterReso - TrigExtraFirst)] = 450;
        bass.extra[size_t(TrigFilterDepth - TrigExtraFirst)] = 700;
        bass.extra[size_t(TrigFilterDecay - TrigExtraFirst)] = 350;
        e.trigSetTrackConfig(12, bass);
    }
    auto set = [&](int t, std::initializer_list<int> steps) {
        for (int s : steps) e.trigToggle(t, s);
    };
    set(0, {0, 4, 8, 12});
    TrigStep ghost;
    ghost.trig = true;
    ghost.velocity = 90;
    ghost.condition = uint8_t(trigConditionFromCycle(2, 2));
    e.trigSetStep(0, 14, ghost);
    set(1, {4, 12});
    TrigStep fill;
    fill.trig = true;
    fill.condition = TrigCondFill;
    fill.retrig = 3;
    e.trigSetStep(1, 15, fill);
    for (int s = 0; s < 16; s += 2) {
        TrigStep hat;
        hat.trig = true;
        hat.velocity = uint8_t(s % 4 ? 80 : 110);
        if (s % 4) hat.probability = 70;
        e.trigSetStep(2, s, hat);
    }
    e.trigSetLock(2, 6, TrigDecay, .08);
    TrigStep open;
    open.trig = true;
    open.condition = uint8_t(trigConditionFromCycle(4, 4));
    e.trigSetStep(3, 10, open);
    TrigStep clap;
    clap.trig = true;
    clap.condition = TrigCondNotFirst;
    clap.micro = 6;
    e.trigSetStep(4, 12, clap);
    // Bass on a 12-step track: polyrhythm against the 16-step drums, pitch locks.

    const int notes[4] = {0, 3, 7, 10};
    for (int i = 0; i < 4; ++i) {
        e.trigToggle(12, i * 3);
        e.trigSetLock(12, i * 3, TrigPitch, (notes[i] + 24) / 48.);
    }
    e.trigSetLock(12, 9, TrigDecay, .35);
    // Shared effects: a little reverb on the snare, delay on the clap.
    impl->refresh();
    {
        auto snare = impl->track(1);
        snare.sendReverb = 300;
        e.trigSetTrackConfig(1, snare);
        auto clapTrack = impl->track(4);
        clapTrack.sendDelay = 250;
        e.trigSetTrackConfig(4, clapTrack);
    }
    // Scenes: A = the pattern as it is, B = dub version (filtered bass, short kick, wet snare and clap).
    e.trigSetSceneAB(0, 1);
    e.trigSetSceneValue(1, 12, TrigFilterFreq, .2);
    e.trigSetSceneValue(1, 0, TrigDecay, .15);
    e.trigSetSceneValue(1, 1, TrigSendReverb, .9);
    e.trigSetSceneValue(1, 4, TrigSendDelay, .8);
    e.trigSetSceneValue(1, 2, TrigPitch, (24 + 7) / 48.);
    e.setCrossfader(0);
    // LFO: closed hat moves in the stereo field.
    {
        TrigLfo lfo;
        lfo.wave = 0;
        lfo.speed = 4;
        lfo.destination = uint8_t(TrigPan);
        lfo.depth = 60;
        e.trigSetLfo(2, lfo);
    }
    impl->refresh();
    impl->defaultMacros();
    dirty = false;
    impl->updateTitle();
    status = "Démo : " + std::string(impl->host.isPlugin() ? "lance la lecture dans Live" : "Espace pour jouer") +
             ", puis PERF : bouge le CROSSFADER et les macros. Clique une touche de pas pour la régler.";
}
} // namespace trig
