// SPDX-License-Identifier: AGPL-3.0-or-later
// Adapter for the original KINETAKT UI. No sample readers, filters or effects.
#include "../../src/KinetaktSequence.h"
namespace lab {
InsertState defaultInsertState(InsertEffect effect) {
    InsertState result;
    result.effect = effect;
    result.bypass = true;
    return result;
}
const std::array<InsertEffectInfo, 31>& insertEffectCatalog() {
    static const std::array<InsertEffectInfo, 31> empty{};
    return empty;
}
const char* insertEffectName(InsertEffect) { return "Modules de Modular"; }
int insertParameterCount(InsertEffect) { return 0; }
const char* insertParameterName(InsertEffect, int) { return ""; }
struct Engine::Impl {
    std::unique_ptr<Snapshot> state = std::make_unique<Snapshot>();
    std::unique_ptr<anks::kinetakt::Project> project = std::make_unique<anks::kinetakt::Project>();
};
Engine::Engine() : impl(std::make_unique<Impl>()) {
    resetProject();
}
Engine::~Engine() = default;
anks::kinetakt::Project& Engine::modularProject() { return *impl->project; }
const anks::kinetakt::Project& Engine::modularProject() const { return *impl->project; }
void Engine::modularPublish() {
    auto& p = *impl->project;
    ++p.revision;
    auto& s = *impl->state;
    for (int i = 0; i < Sequences; ++i)
        s.sequences[size_t(i)].trig = p.patterns[size_t(i)];
    s.edits = p.edits;
    s.sequence = p.sequence;
    s.queuedSequence = p.queued;
    s.song = p.song;
    s.songLength = p.songLength;
    s.songPlaying = p.songPlaying;
    s.crossfader = p.crossfader;
    s.fill = p.fill;
    if (changed)
        changed();
}
void Engine::modularRestore(const anks::kinetakt::Project& p) {
    *impl->project = p;
    modularPublish();
}
void Engine::resetProject() {
    const bool enabled = impl->project->enabled;
    *impl->project = anks::kinetakt::Project{};
    impl->project->enabled = enabled;
    impl->state->trigPlayStep.fill(-1);
    for (int i = 0; i < Pads; ++i) {
        impl->state->names[size_t(i)] = i == 15 ? "SYNTHE MODULAR" : "AUDIO " + std::to_string(i + 1);
        impl->state->edits[size_t(i)] = {};
    }
    for (int i = 0; i < Sequences; ++i)
        impl->state->sequences[size_t(i)].name = std::string("Pattern ") + char('A' + i);
    modularPublish();
}
void Engine::snapshotTo(Snapshot& target, bool light) {
    auto& s = *impl->state;
    if (feedback)
        feedback(s);
    if (!light) {
        target = s;
        return;
    }
    const int sequence = std::clamp(s.sequence, 0, 15);
    target.sequences[size_t(sequence)].trig = s.sequences[size_t(sequence)].trig;
    target.sequences[size_t(sequence)].tracks = s.sequences[size_t(sequence)].tracks;
    target.sequence = sequence;
    target.queuedSequence = s.queuedSequence;
    target.selectedTrack = s.selectedTrack;
    target.tempo = s.tempo;
    target.playing = s.playing;
    target.song = s.song;
    target.songLength = s.songLength;
    target.songPlaying = s.songPlaying;
    target.songPosition = s.songPosition;
    target.songRepeat = s.songRepeat;
    target.edits = s.edits;
    target.trigPlayStep = s.trigPlayStep;
    target.trigFlash = s.trigFlash;
    target.trigLfo = s.trigLfo;
    target.fill = s.fill;
    target.crossfader = s.crossfader;
    target.names = s.names;
    target.paths = s.paths;
    target.durations = s.durations;
    target.waveforms = s.waveforms;
    target.patternUsed = s.patternUsed;
}
Snapshot Engine::snapshot() {
    Snapshot s;
    snapshotTo(s);
    return s;
}
void Engine::setPlaying(bool on) {
    impl->state->playing = on;
    if (command)
        command(0, 0, on ? 1 : 0);
}
void Engine::stop() { setPlaying(false); }
void Engine::setTempo(double bpm) {
    impl->state->tempo = std::clamp(bpm, 20., 400.);
    if (command)
        command(1, 0, impl->state->tempo);
}
void Engine::selectTrack(int t) { impl->state->selectedTrack = std::clamp(t, 0, 15); }
void Engine::selectSequence(int s) {
    auto& p = *impl->project;
    p.sequence = std::clamp(s, 0, 15);
    p.queued = -1;
    ++p.selection;
    modularPublish();
}
void Engine::queueSequence(int s) {
    if (!impl->state->playing) {
        selectSequence(s);
        return;
    }
    impl->project->queued = std::clamp(s, 0, 15);
    modularPublish();
}
void Engine::trigSetPattern(int s, const TrigPattern& pat) {
    if (s < 0 || s >= Sequences)
        return;
    impl->project->patterns[size_t(s)] = pat;
    for (int t = 0; t < 16; ++t)
        impl->project->patterns[size_t(s)].tracks[size_t(t)].type =
            t == 15 ? TrigTrackType::Midi : TrigTrackType::Audio;
    modularPublish();
}
void Engine::trigSetStep(int t, int step, const TrigStep& value) {
    if (t < 0 || t >= 16 || step < 0 || step >= 64)
        return;
    auto& p = *impl->project;
    auto& st = p.patterns[size_t(p.sequence)].tracks[size_t(t)].steps[size_t(step)];
    st = value;
    st.lockCount = std::min(uint8_t(TrigLocksPerStep), st.lockCount);
    st.length = std::clamp(int(st.length), 1, 64);
    st.retrig = std::clamp(int(st.retrig), 1, 8);
    st.probability = std::min(uint8_t(100), st.probability);
    st.micro = std::clamp(int(st.micro), -23, 23);
    modularPublish();
}
void Engine::trigToggle(int t, int step) {
    if (t < 0 || t >= 16 || step < 0 || step >= 64)
        return;
    const auto& p = *impl->project;
    auto st = p.patterns[size_t(p.sequence)].tracks[size_t(t)].steps[size_t(step)];
    st.trig = !st.trig;
    if (st.trig) {
        const auto& tr = p.patterns[size_t(p.sequence)].tracks[size_t(t)];
        st.velocity = tr.defaultVelocity;
        st.length = tr.defaultLength;
    }
    trigSetStep(t, step, st);
}
bool Engine::trigSetLock(int t, int step, int param, double v) {
    if (t < 0 || t >= 16 || step < 0 || step >= 64 || param < 0 || param >= TrigParamCount)
        return false;
    const auto& p = *impl->project;
    auto st = p.patterns[size_t(p.sequence)].tracks[size_t(t)].steps[size_t(step)];
    int at = st.findLock(param);
    if (at < 0) {
        if (st.lockCount >= TrigLocksPerStep)
            return false;
        at = st.lockCount++;
    }
    st.locks[size_t(at)] = {uint8_t(param), int16_t(std::lround(std::clamp(v, 0., 1.) * 1000))};
    trigSetStep(t, step, st);
    return true;
}
void Engine::trigClearLock(int t, int step, int param) {
    auto& p = *impl->project;
    auto st = p.patterns[size_t(p.sequence)].tracks.at(size_t(t)).steps.at(size_t(step));
    const int at = st.findLock(param);
    if (at < 0)
        return;
    for (int i = at + 1; i < st.lockCount; ++i)
        st.locks[size_t(i - 1)] = st.locks[size_t(i)];
    --st.lockCount;
    trigSetStep(t, step, st);
}
void Engine::trigClearLocks(int t, int step) {
    auto& p = *impl->project;
    auto st = p.patterns[size_t(p.sequence)].tracks.at(size_t(t)).steps.at(size_t(step));
    st.lockCount = 0;
    trigSetStep(t, step, st);
}
void Engine::trigSetTrack(int t, const TrigTrack& track) {
    if (t < 0 || t >= 16)
        return;
    auto& p = *impl->project;
    auto& target = p.patterns[size_t(p.sequence)].tracks[size_t(t)];
    target = track;
    target.length = std::clamp(int(track.length), 1, 64);
    target.speed = std::min(uint8_t(TrigSpeeds - 1), track.speed);
    target.type = t == 15 ? TrigTrackType::Midi : TrigTrackType::Audio;
    modularPublish();
}
void Engine::trigSetTrackConfig(int t, const TrigTrack& track) {
    if (t < 0 || t >= 16)
        return;
    auto value = track;
    const auto& p = *impl->project;
    value.steps = p.patterns[size_t(p.sequence)].tracks[size_t(t)].steps;
    trigSetTrack(t, value);
}
void Engine::trigClearTrack(int t) {
    if (t < 0 || t >= 16)
        return;
    auto& p = *impl->project;
    p.patterns[size_t(p.sequence)].tracks[size_t(t)].steps = {};
    modularPublish();
}
void Engine::setEdit(int t, const PadEdit& edit) {
    if (t < 0 || t >= 16)
        return;
    impl->project->edits[size_t(t)] = edit;
    modularPublish();
}
void Engine::trigSetMasterLength(int length) {
    auto& p = *impl->project;
    p.patterns[size_t(p.sequence)].masterLength = std::clamp(length, 0, 1024);
    modularPublish();
}
void Engine::trigSetSwing(int swing) {
    auto& p = *impl->project;
    p.patterns[size_t(p.sequence)].swing = std::clamp(swing, 50, 80);
    modularPublish();
}
void Engine::trigSetCcBase(int t, int cc, int value) {
    if (t < 0 || t >= 16 || cc < 0 || cc >= 8)
        return;
    auto& p = *impl->project;
    p.patterns[size_t(p.sequence)].tracks[size_t(t)].ccValue[size_t(cc)] = std::clamp(value, -1, 127);
    if (value >= 0 && command && t == 15)
        command(5, cc, std::clamp(value, 0, 127) / 127.);
    modularPublish();
}
void Engine::trigSetLfo(int t, const TrigLfo& lfo) {
    if (t < 0 || t >= 16)
        return;
    auto& p = *impl->project;
    p.patterns[size_t(p.sequence)].tracks[size_t(t)].lfo = lfo;
    modularPublish();
}
void Engine::setFill(bool fill) {
    impl->project->fill = fill;
    modularPublish();
}
void Engine::setCrossfader(double v) {
    impl->project->crossfader = std::clamp(v, 0., 1.);
    modularPublish();
}
void Engine::trigSetSceneAB(int a, int b) {
    auto& p = *impl->project;
    auto& pat = p.patterns[size_t(p.sequence)];
    pat.sceneA = std::clamp(a, 0, 15);
    pat.sceneB = std::clamp(b, 0, 15);
    modularPublish();
}
bool Engine::trigSetSceneValue(int scene, int t, int param, double v) {
    if (scene < 0 || scene >= 16 || t < 0 || t >= 16 || param < 0 || param >= TrigParamCount)
        return false;
    auto& p = *impl->project;
    auto& sc = p.patterns[size_t(p.sequence)].scenes[size_t(scene)];
    int at = sc.find(t, param);
    if (at < 0) {
        if (sc.count >= TrigSceneLocks)
            return false;
        at = sc.count++;
    }
    sc.locks[size_t(at)] = {uint8_t(t), uint8_t(param), int16_t(std::lround(std::clamp(v, 0., 1.) * 1000))};
    modularPublish();
    return true;
}
void Engine::trigClearSceneValue(int scene, int t, int param) {
    auto& p = *impl->project;
    auto& sc = p.patterns[size_t(p.sequence)].scenes.at(size_t(scene));
    const int at = sc.find(t, param);
    if (at < 0)
        return;
    for (int i = at + 1; i < sc.count; ++i)
        sc.locks[size_t(i - 1)] = sc.locks[size_t(i)];
    --sc.count;
    modularPublish();
}
void Engine::trigClearScene(int scene) {
    auto& p = *impl->project;
    p.patterns[size_t(p.sequence)].scenes.at(size_t(scene)) = {};
    modularPublish();
}
void Engine::setTrackMute(int t, bool on) {
    if (t < 0 || t >= 16)
        return;
    impl->project->mute[size_t(t)] = on;
    for (auto& seq : impl->state->sequences)
        seq.tracks[size_t(t)].mute = on;
    modularPublish();
}
void Engine::setTrackSolo(int t, bool on) {
    if (t < 0 || t >= 16)
        return;
    impl->project->solo[size_t(t)] = on;
    for (auto& seq : impl->state->sequences)
        seq.tracks[size_t(t)].solo = on;
    modularPublish();
}
void Engine::addSongStep(int s, int repeats) {
    auto& p = *impl->project;
    if (p.songLength >= MaxSongSteps)
        return;
    p.song[size_t(p.songLength++)] = {std::clamp(s, 0, 15), std::clamp(repeats, 1, 64)};
    modularPublish();
}
void Engine::editSongStep(int at, int s, int repeats) {
    auto& p = *impl->project;
    if (at < 0 || at >= p.songLength)
        return;
    p.song[size_t(at)] = {std::clamp(s, 0, 15), std::clamp(repeats, 1, 64)};
    modularPublish();
}
void Engine::deleteSongStep(int at) {
    auto& p = *impl->project;
    if (at < 0 || at >= p.songLength)
        return;
    for (int i = at + 1; i < p.songLength; ++i)
        p.song[size_t(i - 1)] = p.song[size_t(i)];
    --p.songLength;
    modularPublish();
}
void Engine::clearSong() {
    impl->project->songLength = 0;
    impl->project->songPlaying = false;
    modularPublish();
}
void Engine::playSong() {
    if (!impl->project->songLength)
        return;
    impl->project->songPlaying = true;
    ++impl->project->selection;
    modularPublish();
    setPlaying(true);
}
void Engine::trigPlayLive(int t, int note, int velocity, bool pressed, bool record) {
    if (t < 0 || t >= 16)
        return;
    auto& p = *impl->project;
    auto& tr = p.patterns[size_t(p.sequence)].tracks[size_t(t)];
    if (command)
        command(pressed ? 2 : 3, t, (note < 0 ? 128 : note) * 128 + std::clamp(velocity, 1, 127));
    if (record && pressed && impl->state->playing) {
        const int at = std::max(0, impl->state->trigPlayStep[size_t(t)]);
        auto st = tr.steps[size_t(at)];
        st.trig = true;
        st.note = note;
        st.velocity = std::clamp(velocity, 1, 127);
        st.length = tr.defaultLength;
        trigSetStep(t, at, st);
    }
}
bool Engine::load(int t, const std::string& path, std::string& error, bool) {
    return file && file(t, path, error);
}
bool Engine::save(const std::string& path, std::string& error) {
    return file && file(-1, path, error);
}
bool Engine::open(const std::string& path, std::string& error) {
    return file && file(-2, path, error);
}
bool Engine::preview(const std::string& path, std::string& error) {
    return file && file(-3, path, error);
}
void Engine::stopPreview() {
    if (command)
        command(4, 0, 0);
}
// Disabled UI paths deliberately have no audio implementations.
void Engine::setInsertEffect(int, int, InsertEffect) {}
void Engine::setInsertBypass(int, int, bool) {}
void Engine::setInsertParameter(int, int, int, double) {}
void Engine::setSendFx(const SendFx&) {}
void Engine::setMidiClockOut(bool) {}
void Engine::setTrackOutput(int, int) {}
int Engine::duplicateProgram(int, const std::string&) { return -1; }
bool Engine::assignProgramToSequence(int, int) { return false; }
int Engine::poolAdd(const std::string&, std::string& error) {
    error = "Importer le son dans la piste audio de Modular.";
    return 0;
}
void Engine::poolRemove(int) {}
bool Engine::openKit(const std::string&, const std::string&, std::string& error) {
    error = "Les sons appartiennent au projet Modular.";
    return false;
}
bool Engine::saveKit(const std::string&, const std::string&, std::string& error) {
    error = "Enregistrer le projet Modular.";
    return false;
}
bool Engine::exportCurrentPatternWav(const std::string&, std::string& error, int) {
    error = "Utiliser le bounce de Modular.";
    return false;
}
} // namespace lab
