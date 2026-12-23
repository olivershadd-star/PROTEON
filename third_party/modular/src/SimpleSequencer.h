#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
namespace anks::simple {
constexpr int stepCount = 16;
struct Step {
    bool on = false;
    int transpose = 0, velocity = 127;
};
struct Pattern {
    std::array<Step, stepCount> steps{};
    Pattern() { steps[0].on = true; }
};
struct Event {
    int offset = 0, note = 60, velocity = 0, origin = 1;
};
// One fixed 16-step line. No chords, retrigs, condition engine or generator.
class Player {
    struct Held {
        double until = 0;
        int note = 60, origin = 0;
        bool active = false;
    };
    std::array<Held, 16> held{};
    double seconds = 0, beat = 0, nextBeat = 0, beatError = 0;
    uint64_t stepNumber = 0, frames = 0;
    int token = 0, cursor = -1;
    bool running = false;

public:
    void reset() {
        held = {};
        seconds = beat = nextBeat = beatError = 0;
        stepNumber = frames = 0;
        cursor = -1;
        running = false;
    }
    int currentStep() const { return cursor; }
    double playPosition() const { return beat; }
    template <class Sink> void stop(Sink&& sink) {
        for (auto& h : held)
            if (h.active) {
                sink(Event{0, h.note, 0, h.origin});
                h.active = false;
            }
        running = false;
        cursor = -1;
        seconds = beat = nextBeat = beatError = 0;
        stepNumber = frames = 0;
    }
    // sourceSeconds > 0: a one-shot WAV finishes before Note Off, even past a step.
    // Other sources receive a single sixteenth-note gate. All memory is fixed.
    template <class Sink>
    void process(const Pattern& p, int samples, double sr, double bpm, bool play, int root,
                 double sourceSeconds, Sink&& sink) {
        if (samples <= 0)
            return;
        if (!play) {
            if (running)
                stop(sink);
            return;
        }
        if (!std::isfinite(sr) || sr < 8000)
            sr = 48000;
        if (!std::isfinite(bpm))
            bpm = 120;
        bpm = std::clamp(bpm, 20., 400.);
        root = std::clamp(root, 0, 127);
        if (!running) {
            seconds = beat = nextBeat = beatError = 0;
            stepNumber = frames = 0;
            cursor = -1;
            running = true;
        }
        const double delta = bpm / (60 * sr);
        for (;;) {
            int offset = std::max(0, int(std::ceil((nextBeat - beat) / delta - 1e-6)));
            for (auto& h : held)
                if (h.active)
                    offset = std::min(offset, std::max(0, int(std::ceil((h.until - seconds) * sr - 1e-6))));
            if (offset >= samples)
                break;
            const double now = seconds + offset / sr;
            for (auto& h : held)
                if (h.active && h.until <= now + 1e-8) {
                    sink(Event{offset, h.note, 0, h.origin});
                    h.active = false;
                }
            if (nextBeat <= beat + offset * delta + 1e-8) {
                cursor = int(stepNumber % 16);
                const auto& s = p.steps[size_t(cursor)];
                if (s.on) {
                    auto* slot = &held[0];
                    for (auto& h : held)
                        if (!h.active) {
                            slot = &h;
                            break;
                        } else if (h.until < slot->until)
                            slot = &h;
                    if (slot->active)
                        sink(Event{offset, slot->note, 0, slot->origin});
                    const int note = std::clamp(root + std::clamp(s.transpose, -12, 12), 0, 127);
                    token = token >= 1000000000 ? 1 : token + 1;
                    const double duration = std::isfinite(sourceSeconds) && sourceSeconds > 0
                                                ? sourceSeconds / std::exp2((note - root) / 12.)
                                                : 15. / bpm;
                    *slot = {now + std::max(1. / sr, duration), note, token, true};
                    sink(Event{offset, note, std::clamp(s.velocity, 1, 127), token});
                }
                ++stepNumber;
                nextBeat = double(stepNumber) * .25;
            }
        }
        frames += uint64_t(samples);
        seconds = double(frames) / sr;
        const double advance = samples * delta - beatError;
        const double sum = beat + advance;
        beatError = (sum - beat) - advance;
        beat = sum;
    }
};
} // namespace anks::simple
