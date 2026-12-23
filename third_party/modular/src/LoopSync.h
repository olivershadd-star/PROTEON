#pragma once
#include "Engine.h"
namespace anks::performance {
// 1.15.2 : 16 pistes de boucles (6 avant).
inline constexpr int loopLanes = 16;
// Fixed-memory, stereo-linked WSOLA. Only the global accompaniment readers use it.
// Grain read speed always follows the source sample rate, preserving pitch.
class SyncLoop {
    const Sample* source = nullptr;
    double rate = 48000, step = 1, beats = 4, startA = 0, startB = 0, nativeBlend = 1;
    int hop = 960, age = 0, search = 576;
    double regionStart = 0, regionEnd = 1, pitch = 1, transpose = 0;
    bool ready = false, prepared = false;
    double preparedStart = 0, preparedBpm = 0;
    int preparationPhase = 0;
    const double* window = nullptr;
    std::array<double, 64> reference{};
    double refEnergy = 0;
    static double wrap(double p, double length) {
        double x = p - std::floor(p / length) * length;
        return x < 0 || x >= length ? 0 : x;
    }
    static double read(const std::vector<float>& v, double pos) {
        double p = wrap(pos, double(v.size()));
        size_t i = size_t(p), j = i + 1 == v.size() ? 0 : i + 1;
        return v[i] + (v[j] - v[i]) * (p - double(i));
    }
    double regionRead(const std::vector<float>& values, double pos) const {
        const double count = double(values.size());
        const double span = std::max(1., count * (regionEnd - regionStart));
        return read(values, count * regionStart + wrap(pos, span));
    }
    Stereo at(double p) const {
        if (source->left.size() == source->mono.size() && source->right.size() == source->mono.size())
            return {regionRead(source->left, p), regionRead(source->right, p)};
        double x = regionRead(source->mono, p);
        return {x, x};
    }
    double align(double expected, double old) {
        const auto& mono = source->left.size() == source->mono.size() ? source->left : source->mono;
        double mean = 0;
        for (int n = 0; n < 64; ++n) {
            reference[size_t(n)] = regionRead(mono, old + (double(n) * hop / 64) * step);
            mean += reference[size_t(n)] / 64;
        }
        refEnergy = 0;
        for (auto& v : reference) {
            v -= mean;
            refEnergy += v * v;
        }
        if (refEnergy < 1e-10)
            return expected;
        auto score = [&](int offset) {
            double sum = 0, squares = 0, dot = 0;
            for (int n = 0; n < 64; ++n) {
                double v = regionRead(mono, expected + (offset + double(n) * hop / 64) * step);
                sum += v;
                squares += v * v;
                dot += reference[size_t(n)] * v;
            }
            double variance = std::max(0., squares - sum * sum / 64);
            return dot / std::sqrt(refEnergy * variance + 1e-24) -
                   .002 * std::abs(offset) / std::max(1, search);
        };
        int stride = std::max(4, int(rate * .0005)), best = 0;
        double bestScore = score(0);
        for (int offset = -search; offset <= search; offset += stride) {
            double s = score(offset);
            if (s > bestScore) {
                bestScore = s;
                best = offset;
            }
        }
        const int coarse = best;
        for (int offset = std::max(-search, coarse - stride); offset <= std::min(search, coarse + stride);
             ++offset) {
            double s = score(offset);
            if (s > bestScore) {
                bestScore = s;
                best = offset;
            }
        }
        return expected + best * step;
    }

public:
    void prepare(double sr, const double* shape = nullptr, int phase = 0) {
        window = shape;
        rate = sr;
        hop = std::max(64, int(sr * .02));
        search = std::max(16, int(sr * .012));
        preparationPhase = std::clamp(phase, 0, hop - 1);
        reset();
    }
    void reset() {
        ready = prepared = false;
        age = 0;
        nativeBlend = 1;
        startA = startB = 0;
    }
    void set(const Sample* s, double musicalBeats) {
        if (s != source || beats != musicalBeats) {
            source = s;
            beats = musicalBeats;
            reset();
        }
        step = source ? source->rate / rate * pitch : 1;
    }
    void region(double start, double end, double semitones) {
        start = std::clamp(start, 0., .999);
        end = std::clamp(end, start + .001, 1.);
        semitones = std::clamp(semitones, -48., 48.);
        if (start == regionStart && end == regionEnd && semitones == transpose)
            return;
        if (start != regionStart || end != regionEnd)
            reset();
        regionStart = start;
        regionEnd = end;
        transpose = semitones;
        pitch = std::exp2(semitones / 12.);
        step = source ? source->rate / rate * pitch : 1;
    }
    Stereo next(double beat, double bpm) {
        if (!source || source->mono.empty())
            return {};
        const double count = double(source->mono.size()) * (regionEnd - regionStart);
        const double expected = wrap(beat / std::max(.0001, beats), 1.) * count;
        const double speed =
            bpm * count /
            (60 * std::max(.0001, beats) *
             source->rate); // Allow the half-frame rounding of a musical bounce without invoking WSOLA.
        bool native = pitch == 1 && std::abs(speed - 1) <= std::max(1e-8, std::min(1e-5, .51 / count));
        if (native && nativeBlend >= 1 - 1e-7) {
            nativeBlend = 1;
            ready = false;
            return at(expected);
        }
        if (!ready) {
            startA = expected - hop * step;
            startB = expected;
            age = 0;
            prepared = false;
            ready = true;
        }
        if (age >= hop) {
            startA = startB;
            age = 0;
            startB = prepared && std::abs(preparedBpm - bpm) < 1e-10 ? preparedStart : expected;
            prepared = false;
        }
        // Calculate the next alignment ahead of time; six lanes use different work phases,
        // while their audio grain boundaries and musical positions stay identical.
        if (age == preparationPhase) {
            double nextBeat = beat + (hop - age) * bpm / (60 * rate);
            double future = wrap(nextBeat / std::max(.0001, beats), 1.) * count;
            preparedStart = align(future, startB + hop * step);
            preparedBpm = bpm;
            prepared = true;
        }
        double w = window ? window[age] : .5 - .5 * std::cos(3.14159265358979323846 * age / hop);
        auto a = at(startA + (hop + age) * step), b = at(startB + age * step);
        Stereo wet{a.left * (1 - w) + b.left * w, a.right * (1 - w) + b.right * w};
        ++age;
        double move = 1 / std::max(1., rate * .01);
        nativeBlend = std::clamp(nativeBlend + (native ? move : -move), 0., 1.);
        if (nativeBlend == 0)
            return wet;
        auto dry = at(expected);
        return {wet.left + (dry.left - wet.left) * nativeBlend,
                wet.right + (dry.right - wet.right) * nativeBlend};
    }
};
inline double inferLoopBeats(const Sample& s, double bpm) {
    if (!std::isfinite(bpm))
        bpm = 120;
    double estimate = s.mono.size() / s.rate * std::clamp(bpm, 20., 400.) / 60;
    double value = 1;
    while (value < 128 && estimate > value * 1.5)
        value *= 2;
    return value;
}
struct Loop {
    const Sample* sample = nullptr;
    bool mute = false, solo = false, wasAudible = false;
    // 1.15.2 : Play / Stop. armed = le bouton ; live = la piste joue. Un Play attend le debut du cycle
    // suivant de la boucle (son « 1 ») ; un Stop coupe tout de suite (avec le fondu habituel).
    bool armed = true, live = true;
    // 1.16.2 : volume de la piste (gain, 1 = 0 dB).
    double level = 1, pan = 0, panNow = 0, peak = 0;
    double cycle = 0;
    double gain = 0, beats = 0, offset = 0;
    SyncLoop sync;
    bool sequenced = false, synchronized = true, triggered = false, gate = false, gated = true;
    bool audition = false;
    double launch = 0, shot = 0, start = 0, end = 1, pitch = 0, velocity = 1;
    double sequenceGain = 1, sequencePan = 0, envelope = 0, attack = 0, release = 0;
    double decay = 0, sustain = 1, age = 0, notePitch = 0;
    int origin = 0;

};
class Loops {
    std::array<Loop, loopLanes> lanes{};
    std::vector<double> window;
    double rate = 48000, beat = 0, bpm = 120, pendingBeat = 0, fade = .002;
    bool running = false, previousPlay = false, hasSamples = false, pending = false;

    // Une piste remise sur Play repart au debut du cycle suivant de sa boucle.
    void waitForCycle(Loop& l) const {
        const double cycle = std::floor((beat - l.offset) / std::max(.0001, l.beats));
        if (l.armed && !l.live && cycle != l.cycle)
            l.live = true;
        l.cycle = cycle;
    }

public:
    void prepare(double sr) {
        rate = sr;
        fade = 1 - std::exp(-1 / (sr * .01));
        int hop = std::max(64, int(sr * .02));
        window.resize(size_t(hop));
        for (int n = 0; n < hop; ++n)
            window[size_t(n)] = .5 - .5 * std::cos(3.14159265358979323846 * n / hop);
        for (size_t i = 0; i < lanes.size(); ++i)
            lanes[i].sync.prepare(sr, window.data(), int(i) * hop / loopLanes);
        reset();
    }
    void reset() {
        beat = pendingBeat = 0;
        running = previousPlay = pending = false;
        for (auto& l : lanes) {
            l.gain = 0;
            l.panNow = l.pan;
            l.peak = 0;
            l.wasAudible = false;
            l.sync.reset();
            l.triggered = l.gate = false;
            l.envelope = 0;
        }
    }
    double peak(int id) const { return lanes[size_t(id)].peak; }
    void clock(double tempo, double position) {
        for (auto& lane : lanes)
            lane.peak = 0;
        if (std::isfinite(tempo))
            bpm = std::clamp(tempo, 20., 400.);
        if (std::isfinite(position)) {
            pendingBeat = std::max(0., position);
            pending = true;
        }
    }
    void set(int id, const Sample* s, bool mute, bool solo, double beats = 0, double offset = 0,
             bool play = true, double level = 1, double pan = 0) {
        auto& l = lanes[size_t(id)];
        l.level = std::max(0., level);
        l.pan = std::clamp(pan, -1., 1.);
        if (!play)
            l.live = false;
        else if (!l.armed && !running)
            l.live = true;
        l.armed = play;
        double count = beats > 0 ? beats : s ? double(s->mono.size()) / s->rate * 2 : 4;
        if (l.sample != s || l.beats != count || l.offset != offset) {
            l.gain = 0;
            l.wasAudible = false;
        }
        l.sample = s;
        l.mute = mute;
        l.solo = solo;
        l.beats = count;
        l.offset = offset;
        l.sync.set(s, l.beats);
        hasSamples = false;
        for (auto& v : lanes)
            hasSamples |= v.sample != nullptr;
    }
    void sequence(int id, bool managed, bool synchronized, bool gated = true) {
        auto& l = lanes[size_t(id)];
        if (l.sequenced && !managed && !(l.audition && l.triggered)) {
            l.start = l.pitch = l.notePitch = l.sequencePan = 0;
            l.end = l.sequenceGain = 1;
            l.sync.region(0, 1, 0);
        }
        l.sequenced = managed || (l.audition && l.triggered);
        l.synchronized = synchronized;
        l.gated = gated;
    }
    void sequenceParameter(int id, int param, double value) {
        auto& l = lanes[size_t(id)];
        switch (param) {
        case 0: l.pitch = value * 48 - 24; break;
        case 1: l.start = std::min(value, .999); break;
        case 2: l.end = std::max(value, l.start + .001); break;
        case 3: l.attack = value * value * 2; break;
        case 4: l.decay = value * value * 2; break;
        case 5: l.sustain = value; break;
        case 6: l.release = value * value * 4; break;
        case 7: l.sequenceGain = value * 2; break;
        case 8: l.sequencePan = value * 2 - 1; break;
        default: break;
        }
        l.sync.region(l.start, std::min(1., l.end), l.pitch + l.notePitch);
    }
    void trigger(int id, int velocity, int token, int note = 60, bool audition = false) {
        auto& l = lanes[size_t(id)];
        l.launch = pending ? pendingBeat : beat;
        l.shot = l.sample ? l.start * l.sample->mono.size() : 0;
        l.velocity = std::clamp(velocity, 1, 127) / 127.;
        l.audition = audition;
        l.triggered = l.gate = true;
        l.origin = token;
        l.age = 0;
        l.notePitch = note - 60;
        l.sync.region(l.start, std::min(1., l.end), l.pitch + l.notePitch);
        l.envelope = l.attack > 0 ? 0 : 1;
        l.sync.reset();
    }
    void release(int id, int token) {
        auto& l = lanes[size_t(id)];
        if (l.origin == token && l.gated)
            l.gate = false;
    }
    void stopSequence() {
        for (auto& l : lanes) {
            l.triggered = l.gate = false;
            l.sequenceGain = 1;
            l.sequencePan = 0;
            l.sync.region(0, 1, 0);
        }
    }
    Stereo sequenceSample(Loop& l) {
        if (!l.sample)
            return {};
        l.age += 1 / rate;
        if (l.gate) {
            if (l.age < l.attack)
                l.envelope = l.age / std::max(1 / rate, l.attack);
            else if (l.decay > 0)
                l.envelope = 1 + (l.sustain - 1) * std::clamp((l.age - l.attack) / l.decay, 0., 1.);
            else
                l.envelope = 1;
        } else
            l.envelope = std::max(0., l.envelope - 1 / std::max(32., l.release * rate));
        if (l.envelope <= 0 && !l.gate) {
            l.triggered = false;
            return {};
        }
        Stereo out;
        if (l.synchronized)
            out = l.sync.next(beat - l.launch, bpm);
        else {
            out = shotSample(l);
            l.shot += l.sample->rate / rate * std::exp2((l.pitch + l.notePitch) / 12.);
            if (l.shot >= l.end * l.sample->mono.size())
                l.triggered = false;
        }
        const double gain = l.envelope * l.velocity * l.sequenceGain;
        return {out.left * gain, out.right * gain};
    }
    static Stereo shotSample(const Loop& l) {
        const auto& s = *l.sample;
        if (s.mono.empty() || l.shot < 0 || l.shot >= s.mono.size() || l.shot >= l.end * s.mono.size())
            return {};
        const size_t i = size_t(l.shot), j = std::min(i + 1, s.mono.size() - 1);
        const double f = l.shot - i;
        const double edge = std::clamp(std::min(l.shot - l.start * s.mono.size() + 1,
                                               l.end * s.mono.size() - l.shot)
                                       / std::max(1., s.rate * .002), 0., 1.);
        if (s.left.size() == s.mono.size() && s.right.size() == s.mono.size())
            return {(s.left[i] + (s.left[j] - s.left[i]) * f) * edge,
                    (s.right[i] + (s.right[j] - s.right[i]) * f) * edge};
        const double x = (s.mono[i] + (s.mono[j] - s.mono[i]) * f) * edge;
        return {x, x};
    }
    Stereo next(bool play) {
        if (play && !previousPlay) {
            beat = pending ? pendingBeat : 0;
            running = true;
            for (auto& l : lanes) {
                l.sync.reset();
                l.live = l.armed;
            }
        }
        if (pending) {
            if (play)
                beat = pendingBeat;
            pending = false;
        }
        previousPlay = play;
        if (!hasSamples) {
            if (play)
                beat += bpm / (60 * rate);
            else {
                beat = 0;
                running = false;
            }
            return {};
        }
        bool auditioning = false;
        for (const auto& l : lanes)
            auditioning |= l.audition && l.triggered;
        if (!play && !running && !auditioning)
            return {};
        running |= auditioning;
        bool any = false;
        for (auto& l : lanes)
            any |= l.solo && l.sample;
        Stereo out;
        for (auto& l : lanes) {
            waitForCycle(l);
            bool audible = (play || (l.audition && l.triggered)) && l.live && l.sample && !l.mute && (!any || l.solo)
                           && (!l.sequenced || l.triggered);
            if (audible && !l.wasAudible && l.gain < 1e-5)
                l.sync.reset();
            l.wasAudible = audible;
            l.gain += fade * ((audible ? l.level : 0.) - l.gain);
            if (l.sample && l.gain > 1e-8) {
                auto y = l.sequenced ? sequenceSample(l) : l.sync.next(beat - l.offset, bpm);
                if (!l.sequenced) {
                    y.left *= l.sequenceGain;
                    y.right *= l.sequenceGain;
                }
                l.panNow += fade * (std::clamp(l.pan + l.sequencePan, -1., 1.) - l.panNow);
                const double left = y.left * l.gain * (l.panNow > 0 ? 1 - l.panNow : 1);
                const double right = y.right * l.gain * (l.panNow < 0 ? 1 + l.panNow : 1);
                l.peak = std::max({l.peak, std::abs(left), std::abs(right)});
                out.left += left;
                out.right += right;
            }
        }
        beat += bpm / (60 * rate);
        if (!play) {
            bool silent = true;
            for (auto& l : lanes)
                silent &= l.gain < 1e-7;
            if (silent) {
                running = false;
                beat = 0;
            }
        }
        return out;
    }
};
} // namespace anks::performance
