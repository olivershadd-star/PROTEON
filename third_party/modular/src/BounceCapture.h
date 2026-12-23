#pragma once
#include <atomic>
#include <cmath>
#include <cstddef>
#include <vector>
#include <utility>
namespace anks::performance {
// Storage is prepared and reclaimed off the audio thread. The callback only writes
// two floats per frame. Ready publishes the buffer with release/acquire ordering.
class BounceCapture {
public:
    enum State {
        Idle,
        Armed,
        Recording,
        Ready,
        Cancelled,
        Stopped,
        TempoChanged,
        Interrupted,
        Muted
    };
    static size_t frameCount(double rate, double tempo, int bars) {
        if (!std::isfinite(rate) || rate < 8000 || rate > 192000 || !std::isfinite(tempo) || tempo < 20 ||
            tempo > 400 || (bars != 1 && bars != 2 && bars != 4 && bars != 8))
            return 0;
        const double n = std::round(rate * 240 * bars / tempo);
        return n >= 2 && n <= rate * 60 && n * 8 + 44 <= 32 * 1024 * 1024 ? size_t(n) : 0;
    }
    // Caller serializes arm/take/abort against the callback, never allocates here.
    void arm(std::vector<float>&& prepared, double rate, double tempo, int bars, double position,
             bool playing) {
        samples = std::move(prepared);
        written = 0;
        sampleRate = rate;
        bpm = tempo;
        beats = bars * 4.;
        start = playing ? (std::floor((position + 1e-8) / 4) + 1) * 4 : 0;
        expected = position;
        wasPlaying = playing;
        phase.store(Armed, std::memory_order_release);
    }
    State state() const { return phase.load(std::memory_order_acquire); }
    bool busy() const {
        auto s = state();
        return s == Armed || s == Recording;
    }
    void abort(State why = Cancelled) {
        if (busy() || state() == Ready)
            phase.store(why, std::memory_order_release);
    }
    void block(bool play, double tempo, double position, double rate, bool muted) {
        beat = position;
        delta = tempo / (60 * rate);
        if (!busy())
            return;
        if (muted) {
            abort(Muted);
            return;
        }
        if (rate != sampleRate) {
            abort(Interrupted);
            return;
        }
        if (std::abs(tempo - bpm) > .0001) {
            abort(TempoChanged);
            return;
        }
        if (!play) {
            if (wasPlaying)
                abort(Stopped);
            return;
        }
        if (wasPlaying && std::abs(position - expected) > 2 * delta) {
            abort(Interrupted);
            return;
        }
        wasPlaying = true;
    }
    void push(float left, float right, bool play) {
        auto s = phase.load(std::memory_order_relaxed);
        if (play && s == Armed && beat + delta * 1e-5 >= start) {
            phase.store(Recording, std::memory_order_release);
            s = Recording;
        }
        if (play && s == Recording) {
            samples[written++] = std::isfinite(left) ? left : 0;
            samples[written++] = std::isfinite(right) ? right : 0;
            if (written == samples.size())
                phase.store(Ready, std::memory_order_release);
        }
        if (play) {
            beat += delta;
            expected = beat;
        }
    }
    std::vector<float> take() {
        phase.store(Idle, std::memory_order_release);
        return std::move(samples);
    }
    double startBeat() const { return start; }
    double rate() const { return sampleRate; }
    double lengthBeats() const { return beats; }

private:
    std::atomic<State> phase{Idle};
    std::vector<float> samples;
    size_t written = 0;
    double sampleRate = 48000, bpm = 120, beats = 4, start = 0, beat = 0, delta = 0, expected = 0;
    bool wasPlaying = false;
};
} // namespace anks::performance
