#pragma once
#include "KinetaktSequence.h"
#include <cstring>
#include <type_traits>
#include <vector>
namespace anks::kinetakt {
template <class A> void fields(A& a, lab::TrigLock& v) { a(v.param, v.value); }
template <class A> void fields(A& a, lab::TrigSceneLock& v) { a(v.track, v.param, v.value); }
template <class A> void fields(A& a, lab::TrigLfo& v) {
    a(v.wave, v.speed, v.mode, v.destination, v.depth);
}
template <class A> void fields(A& a, lab::TrigStep& v) {
    a(v.trig, v.note, v.velocity, v.length, v.probability, v.condition, v.micro, v.retrig,
      v.slide, v.lockCount, v.locks);
}
template <class A> void fields(A& a, lab::TrigTrack& v) {
    a(v.lfo, v.sendReverb, v.sendDelay, v.extra, v.arpMode, v.arpSpeed, v.arpOctaves, v.arpGate,
      v.type, v.length, v.speed, v.midiChannel, v.defaultNote, v.defaultVelocity, v.defaultLength,
      v.ccNumber, v.ccValue, v.steps);
}
template <class A> void fields(A& a, lab::TrigScene& v) { a(v.count, v.locks); }
template <class A> void fields(A& a, lab::TrigPattern& v) {
    a(v.sceneA, v.sceneB, v.scenes, v.masterLength, v.swing, v.tracks);
}
template <class A> void fields(A& a, lab::PadEdit& v) {
    a(v.start, v.end, v.gain, v.semitones, v.fadeMs, v.pan, v.mute, v.attack, v.decay,
      v.sustain, v.release, v.loopSync, v.sourceBpm, v.samplePlay);
}
template <class A> void fields(A& a, lab::SongStep& v) { a(v.sequence, v.repeats); }
template <class A> void fields(A& a, Project& v) {
    a(v.patterns, v.edits, v.mute, v.solo, v.song, v.sequence, v.queued, v.songLength,
      v.songPlaying, v.fill, v.enabled, v.crossfader, v.selection, v.revision);
}
template <class T, size_t N, class A> void fields(A& a, std::array<T, N>& v) {
    for (auto& x : v)
        a(x);
}
class Writer {
    std::vector<uint8_t> bytes{'K', 'I', 'N', 1};
    template <class T> void scalar(T& value) {
        uint64_t bits = 0;
        if constexpr (std::is_floating_point_v<T>)
            std::memcpy(&bits, &value, sizeof(T));
        else
            bits = uint64_t(value);
        for (size_t n = 0; n < sizeof(T); ++n)
            bytes.push_back(uint8_t(bits >> (8 * n)));
    }
public:
    template <class T> void one(T& value) {
        if constexpr (std::is_arithmetic_v<T> || std::is_enum_v<T>)
            scalar(value);
        else
            fields(*this, value);
    }
    template <class... T> void operator()(T&... v) { (one(v), ...); }
    std::vector<uint8_t> take() { return std::move(bytes); }
};
class Reader {
    const uint8_t* bytes;
    size_t size, offset = 4;
    template <class T> void scalar(T& value) {
        if (offset > size || sizeof(T) > size - offset) {
            valid = false;
            return;
        }
        uint64_t bits = 0;
        for (size_t n = 0; n < sizeof(T); ++n)
            bits |= uint64_t(bytes[offset++]) << (8 * n);
        if constexpr (std::is_floating_point_v<T>) {
            std::memcpy(&value, &bits, sizeof(T));
            valid &= std::isfinite(value);
        } else
            value = T(bits);
    }
public:
    bool valid;
    Reader(const void* data, size_t count) : bytes(static_cast<const uint8_t*>(data)), size(count),
        valid(count >= 4 && count < 4000000 && data != nullptr) {
        if (valid)
            valid = bytes[0] == 'K' && bytes[1] == 'I' && bytes[2] == 'N' && bytes[3] == 1;
    }
    template <class T> void one(T& value) {
        if (!valid)
            return;
        if constexpr (std::is_arithmetic_v<T> || std::is_enum_v<T>)
            scalar(value);
        else
            fields(*this, value);
    }
    template <class... T> void operator()(T&... v) { (one(v), ...); }
    bool finished() const { return valid && offset == size; }
};
inline bool validateTrack(lab::TrigTrack& t, int index) {
    if (t.length < 1 || t.length > 64 || t.speed >= lab::TrigSpeeds || t.defaultNote > 127
        || t.defaultVelocity < 1 || t.defaultVelocity > 127 || t.defaultLength < 1
        || t.defaultLength > 64 || t.arpMode >= lab::ArpModes || t.arpSpeed >= lab::ArpSpeeds
        || t.arpOctaves < 1 || t.arpOctaves > 4 || t.arpGate < 5 || t.arpGate > 100)
        return false;
    if (t.lfo.wave >= lab::LfoWaves || t.lfo.speed >= lab::TrigLfoSpeeds || t.lfo.mode >= lab::LfoModes
        || (t.lfo.destination != lab::TrigLfoNone && t.lfo.destination >= lab::TrigParamCount))
        return false;
    t.type = index == synthTrack ? lab::TrigTrackType::Midi : lab::TrigTrackType::Audio;
    for (const auto& st : t.steps) {
        if (st.lockCount > 8 || st.micro < -23 || st.micro > 23 || st.retrig < 1 || st.retrig > 8
            || st.length < 1 || st.length > 64 || st.probability > 100 || st.velocity > 127
            || st.note < -1 || st.condition >= lab::trigConditionCount())
            return false;
        for (int i = 0; i < st.lockCount; ++i)
            if (st.locks[size_t(i)].param >= lab::TrigParamCount
                || st.locks[size_t(i)].value < 0 || st.locks[size_t(i)].value > 1000)
                return false;
    }
    return true;
}
inline bool validate(Project& p) {
    if (p.sequence < 0 || p.sequence >= 16 || p.queued < -1 || p.queued >= 16 || p.songLength < 0
        || p.songLength > 32 || p.crossfader < 0 || p.crossfader > 1)
        return false;
    for (auto& pattern : p.patterns) {
        if (pattern.masterLength < 0 || pattern.masterLength > 1024 || pattern.swing < 50
            || pattern.swing > 80 || pattern.sceneA < 0 || pattern.sceneA >= 16
            || pattern.sceneB < 0 || pattern.sceneB >= 16)
            return false;
        for (int t = 0; t < 16; ++t)
            if (!validateTrack(pattern.tracks[size_t(t)], t))
                return false;
        for (const auto& scene : pattern.scenes) {
            if (scene.count > 64)
                return false;
            for (int i = 0; i < scene.count; ++i) {
                const auto& lock = scene.locks[size_t(i)];
                if (lock.track >= 16 || lock.param >= lab::TrigParamCount
                    || lock.value < 0 || lock.value > 1000)
                    return false;
            }
        }
    }
    for (const auto& s : p.song)
        if (s.sequence < 0 || s.sequence > 15 || s.repeats < 1 || s.repeats > 64)
            return false;
    return true;
}
inline std::vector<uint8_t> encode(Project& project) {
    Writer writer;
    writer(project);
    return writer.take();
}
inline bool decode(const void* bytes, size_t size, Project& project) {
    auto candidate = std::make_unique<Project>();
    Reader reader(bytes, size);
    reader(*candidate);
    if (!reader.finished() || !validate(*candidate))
        return false;
    project = *candidate;
    return true;
}
} // namespace anks::kinetakt
