#pragma once
#include "RackTypes.h"
namespace anks {
// External source state belongs to one existing Modular voice, never a nested synth.
struct VoiceSource {
    virtual ~VoiceSource() = default;
    virtual void start(int note, double velocity, double bend, int preset, double bpm) = 0;
    virtual void update(int preset, double bpm) = 0;
    virtual void release() = 0;
    virtual void reset() = 0;
    virtual void pitch(double semitones) = 0;
    virtual void control(int cc, int value) = 0;
    virtual bool silent() const = 0;
    virtual Stereo next() = 0;
};
} // namespace anks
