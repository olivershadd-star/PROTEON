#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <vector>
#include "RackTypes.h"
#include "FmSource.h"
#include "VoiceSource.h"
#include "MorphSource.h"
#include "ModulationTargets.h"
#include "DriftDsp.h"
#include "ChassisSchema.h"
#include "ChassisSource.h"
#include "OscillatorSlot.h"
namespace anks {
constexpr double pi = 3.14159265358979323846;
inline double midiHz(double n) {
    return 440 * std::exp2((n - 69) / 12);
}
inline double dbGain(double d) {
    return std::pow(10.0, d / 20);
}
// Keep the historical downmix for existing projects. Stereo files also retain
// their original channels; mono excitations need no duplicate channel storage.
struct Sample {
    std::vector<float> mono;
    double rate = 48000;
    std::vector<float> left, right;
};
struct BodyParameters {
    double decay = 1.5, brightness = 0.8, position = 0.2, detune = 0, levelDb = 0;
    bool enabled = true, odd = false;
    bool operator==(const BodyParameters& p) const {
        return decay == p.decay && brightness == p.brightness && position == p.position &&
               detune == p.detune && levelDb == p.levelDb && enabled == p.enabled && odd == p.odd;
    }
};
struct Parameters {
    std::array<BodyParameters, 2> body{};
    double inputDb = 0, outputDb = 0, bodyMix = 0.8, balance = 0.5, cutoff = 6000, driveDb = 6;
    double attack = 0, release = 0.3, root = 60;
    bool toneSource = false, morphSource = false;
    int tonePreset = 0;
    double oscMorph = 0, oscTune = 0, oscPhase = 0;
    int polyphony = 16;
    uint64_t spectralClock = 0;
    double preparedTail = -1; // Derived by Engine::snapshot, never a saved parameter.
    bool filterOn = false, driveOn = false, bodiesOn = true, useSample = false, loop = false,
         stereoSource = false;
    int route = 0;
    int waveform = 0;
    RackConfig rack;
    FmParameters fm;
    bool noSource = false;
    // 1.16.2 : la wave jouee en meme temps que les oscillateurs (gain ; 0 = la wave se tait).
    double waveMix = 0;
    // 1.16.2 : la source est la wave (choix WAV), meme vide.
    bool waveChosen = false;
    // 1.14.0 : sources du chassis (oscillateur B, bruit, sous-oscillateur, wave, enveloppe complete).
    std::array<double, chassisFieldCount> chassis = chassisDefaults();
    // 1.16.0 : les 16 reglages du type choisi pour A (0) et B (1), et la table de l'utilisateur (Ma table).
    std::array<OscValues, 2> oscKnobs{};
    const osc::WaveBank* userTable = nullptr;
    // Choisit le type d'un emplacement (0 = A, 1 = B) avec les reglages de depart de ce type.
    void setOscType(int slot, OscType t) {
        chassis[size_t(slot == 0 ? oa_type : ob_type)] = double(int(t));
        oscKnobs[size_t(slot)] = oscDefaults(t);
    }
};
// Orders refer to real signal flow: filter, saturation, double resonator.
inline constexpr std::array<std::array<int, 3>, 6> routes{
    {{{0, 1, 2}}, {{0, 2, 1}}, {{1, 0, 2}}, {{1, 2, 0}}, {{2, 0, 1}}, {{2, 1, 0}}}};
class Resonator {
public:
    static constexpr int capacity = 16384;
    void prepare(double sr) {
        (void)rackOrders();
        rate = sr;
        slew = 1 - std::exp(-1 / (rate * 0.015));
        reset();
    }
    void reset() {
        valid = 0;
        write = 0;
        low = 0;
        first = true;
    }
    void tune(double hz, const BodyParameters& p) {
        hz = std::clamp(hz, 20.0, rate / 8);
        targetBright = std::clamp(p.brightness, 0.05, 1.0);
        const double w = 2 * pi * hz / rate, q = 1 - targetBright;
        const double phase = std::atan2(q * std::sin(w), 1 - q * std::cos(w));
        // Solve the fractional-delay phase directly. The previous 36-step search
        // repeatedly evaluated atan2 while a knob was moving, for every voice.
        const double cycles = p.odd ? pi : 2 * pi;
        const double integer = std::floor((cycles - phase) / w);
        const double residual = std::clamp(cycles - phase - integer * w, 0.0, w);
        const double numerator = std::sin(residual);
        const double fraction = numerator / (numerator + std::sin(w - residual));
        targetDelay = std::clamp(integer + fraction, 1.0, std::min(double(capacity - 2), rate / hz + 2));
        targetFeedback = std::pow(0.001, (p.odd ? 0.5 : 1) / (hz * std::clamp(p.decay, 0.05, 8.0)));
        targetPosition = std::clamp(p.position, 0.02, 0.48);
        polarity = p.odd ? -1 : 1;
        if (first) {
            delay = targetDelay;
            bright = targetBright;
            feedback = targetFeedback;
            position = targetPosition;
            first = false;
        }
    }
    void adoptTuning(const Resonator& source) {
        targetBright = source.targetBright;
        targetDelay = source.targetDelay;
        targetFeedback = source.targetFeedback;
        targetPosition = source.targetPosition;
        polarity = source.polarity;
        if (first) {
            delay = targetDelay;
            bright = targetBright;
            feedback = targetFeedback;
            position = targetPosition;
            first = false;
        }
    }
    double next(double x) {
        delay += slew * (targetDelay - delay);
        bright += slew * (targetBright - bright);
        feedback += slew * (targetFeedback - feedback);
        position += slew * (targetPosition - position);
        double y = read(delay);
        low = (1 - bright) * low + bright * y;
        data[write] = x + polarity * feedback * low;
        if (valid < capacity)
            ++valid;
        double out = y - read(std::max(1.0, position * delay));
        write = (write + 1) % capacity;
        return out;
    }
    double delaySamples() const { return targetDelay; }

private:
    double read(double d) const {
        double p = double(write) - d;
        if (p < 0)
            p += capacity;
        int a = int(p), b = (a + 1) % capacity;
        if (valid == capacity)
            return data[a] + (data[b] - data[a]) * (p - a);
        double av = a < valid ? data[a] : 0, bv = b < valid ? data[b] : 0;
        return av + (bv - av) * (p - a);
    }
    std::array<double, capacity> data{};
    int write = 0, valid = 0;
    bool first = true;
    double rate = 48000, slew = 0.001, low = 0, polarity = 1, delay = 100, targetDelay = 100, bright = 0.8,
           targetBright = 0.8, feedback = 0.9, targetFeedback = 0.9, position = 0.2, targetPosition = 0.2;
};
} // namespace anks
#include "RackDsp.h"
namespace anks {
struct Voice {
    VoiceSource* external = nullptr;
    bool active = false, held = false;
    double glideFrom = -1; // 1.14.0 : note precedente, pour le glisse (posee par Engine::noteOn).
    int note = -1, channel = 1, origin = 0;
    uint64_t serial = 0;
    double envelope = 0;
    bool paramsTone() const { return params.toneSource && external; }
    void prepareFx(size_t id) { rackModules[id].prepareFx(rate); }
    void prepare(double sr, int phase = 0) {
        spectralPhase = phase;
        rate = sr;
        fm.prepare(sr);
        morphSource.prepare(sr);
        oscB.prepare(sr);
        slotA.prepare(sr);
        slotB.prepare(sr);
        slew = 1 - std::exp(-1 / (rate * 0.01));
        for (auto& r : bodies)
            r.prepare(sr);
        for (auto& r : rackModules)
            r.prepare(sr);
        active = false;
    }
    void start(int n, int ch, double vel, uint64_t order, const Parameters& p, const Sample* s,
               double pitch) {
        note = n;
        channel = ch;
        velocity = vel;
        serial = order;
        sample = s;
        held = active = true;
        envelope = 0;
        peaked = false;
        age = 0;
        cursor = 0;
        filterState = 0;
        random = uint32_t(n + 1) * 747796405u + uint32_t(ch);
        for (auto& r : bodies)
            r.reset();
        bend = pitch;
        params = p;
        findDrift(p);
        drift = driftSeed(order, n, ch, p.spectralClock);
        startLife(p);
        driftSemis = driftPitch();
        refreshDrift(true);
        legacyPending = p.rack.enabled;
        legacyInitial = p.body;
        legacyNote = note + bend + shift;
        input = dbGain(p.inputDb);
        mix = p.bodyMix;
        balance = p.balance;
        filterWet = p.filterOn ? 1 : 0;
        driveWet = p.driveOn ? 1 : 0;
        bodyWet = p.bodiesOn ? 1 : 0;
        drive = dbGain(p.driveDb);
        for (size_t i = 0; i < 2; ++i) {
            level[i] = dbGain(p.body[i].levelDb);
            enabled[i] = p.body[i].enabled ? 1 : 0;
        }
        if (external) {
            external->reset();
            if (p.toneSource)
                external->start(note, velocity, bend + shift, p.tonePreset, p.rack.bpm);
        }
        startGlide(p);
        newPath = oscNewPath(p);
        const double hz = midiHz(pitchNow());
        const double startPhase = driftActive ? driftStartPhase(life, drift) : 0;
        const double phaseA = startPhase + randomPhase(p, 1), phaseB = startPhase + randomPhase(p, 2);
        morphSource.reset(p.oscMorph, p.oscPhase + phaseA);
        morphSource.configure(hz * std::exp2((p.oscTune + oscillatorOffsetA(p)) / 12), p.oscMorph);
        startChassis(p, phaseA, phaseB);
        fm.reset();
        fm.configure(hz, p.fm, p.attack, p.release, velocity, true);
        tailAge = 0;
        quietAge = 0;
        choking = false;
        chokeGain = 1;
        targets();
        filterCoefficient = filterTarget;
        refresh();
        oscPhase = phaseA;
        for (size_t i = 0; i < rackSlotCount; ++i) {
            rackModules[i].setSpectralPhase(int((p.spectralClock + uint64_t(spectralPhase) + i * 37) & 255));
            rackModules[i].reset();
            configureRack(p, i, hz, true);
        }
    }
    void apply(const Parameters& p) {
        const bool sourceChanged = params.morphSource != p.morphSource || params.toneSource != p.toneSource ||
                                   (p.toneSource && params.tonePreset != p.tonePreset);
        if (sourceChanged)
            cursor = 0;
        if (external) {
            if (sourceChanged) {
                external->reset();
                cursor = 0;
                if (p.toneSource) {
                    external->start(note, velocity, bend + shift, p.tonePreset, p.rack.bpm);
                    if (!held)
                        external->release();
                }
            } else if (p.toneSource)
                external->update(p.tonePreset, p.rack.bpm);
        }
        findDrift(p);
        if (!driftActive)
            driftSemis = 0;
        if (!sourceLive(p))
            sourceCents.fill(0);
        const bool shifted = transposeOf(p) + sourceCents[0] / 100 != shift;
        shift = transposeOf(p) + sourceCents[0] / 100;
        if (p.morphSource)
            switchPath(p);
        if (p.morphSource)
            configureOscillators(p);
        bool dirty = !(params.body[0] == p.body[0]) || !(params.body[1] == p.body[1]) ||
                     params.rack.enabled != p.rack.enabled;
        params = p;
        refreshDrift(false);
        targets();
        if (dirty || shifted)
            refresh();
        const double hz = (p.fm.enabled || p.rack.enabled) ? midiHz(pitchNow()) : 0;
        if (p.fm.enabled)
            fm.configure(hz, p.fm, p.attack, p.release, velocity);
        step = (sample ? sample->rate / rate : 1) *
               std::exp2(
                   (pitchNow() - params.root + params.chassis[wv_tune] + params.chassis[wv_fine] / 100) / 12);
        if (p.rack.enabled)
            for (size_t i = 0; i < rackSlotCount; ++i) {
                rackModules[i].setSpectralPhase(
                    int((p.spectralClock + uint64_t(spectralPhase) + i * 37) & 255));
                configureRack(p, i, hz);
            }
        if (shifted && p.toneSource && external)
            external->pitch(bend + driftSemis + shift);
    }
    void pitch(double semitones) {
        if (params.toneSource && external)
            external->pitch(semitones + driftSemis + shift);
        bend = semitones;
        if (params.morphSource)
            configureOscillators(params);
        refresh();
        const double hz = (params.fm.enabled || params.rack.enabled) ? midiHz(pitchNow()) : 0;
        if (params.fm.enabled)
            fm.configure(hz, params.fm, params.attack, params.release, velocity);
        if (params.rack.enabled)
            for (size_t i = 0; i < rackSlotCount; ++i)
                configureRack(params, i, hz, false, false);
    }
    void release() {
        held = false;
        if (params.toneSource && external)
            external->release();
    }
    // 1.12.2, mode Coupe : la source s'eteint en 5 ms, les queues des modules continuent.
    void choke() {
        if (choking)
            return;
        release();
        choking = true;
    }
    Stereo nextStereo() {
        if (!active)
            return {};
        const bool native = params.toneSource && external;
        if (native)
            envelope = external->silent() ? 0 : 1;
        else if (held && !peaked) {
            envelope = std::min(1.0, envelope + attackStep);
            peaked = envelope >= 1;
        } else if (held)
            envelope = sustainLevel + (envelope - sustainLevel) * decayFactor; // 1.14.0 : decay vers sustain.
        else
            envelope *= releaseFactor;
        if (envelope < 0.00001 && (!held || native)) {
            if (!params.rack.enabled || ++tailAge > uint64_t(rate * tailSeconds)) {
                active = false;
                return {};
            }
        }
        if (glideSemis != 0 && (age & 31) == 0)
            stepGlide();
        double x = 0;
        Stereo source;
        bool stereoSample = false;
        if (native) {
            source = external->next();
            stereoSample = true;
        } else if (params.morphSource) {
            x = chassisOscillators();
            if (params.waveMix > 0 && sample && !sample->mono.empty())
                x += params.waveMix * waveAlongside();
        } else if (params.noSource && !params.fm.enabled)
            x = 0;
        else if (params.fm.enabled)
            x = fm.next(held);
        else if (params.useSample && sample && !sample->mono.empty())
            stereoSample = readWave(x, source);
        else if (params.waveChosen)
            x = 0; // 1.16.2 : la wave est choisie mais vide (Clear) : silence, jamais l'ancien clic.
        else if (params.waveform > 0) {
            x = .25 * (params.waveform == 1   ? std::sin(2 * pi * oscPhase)
                       : params.waveform == 2 ? 4 * std::abs(oscPhase - .5) - 1
                       : params.waveform == 3 ? 2 * oscPhase - 1
                                              : (oscPhase < .5 ? 1 : -1));
            oscPhase += oscIncrement;
            oscPhase -= std::floor(oscPhase);
        } else {
            random ^= random << 13;
            random ^= random >> 17;
            random ^= random << 5;
            if (age < uint64_t(rate * 0.008))
                x = (double(random) / 4294967295.0 * 2 - 1) * std::exp(-double(age) / (rate * 0.002)) * 0.5;
        }
        ++age;
        // La hauteur suit la vie tous les 128 echantillons (1.12 : DERIVE ; 1.15.0 : vie de la source).
        if (lifeMoves && (age & 127) == 1)
            updateDriftPitch();
        input += slew * (inputTarget - input);
        mix += slew * (params.bodyMix - mix);
        balance += slew * (params.balance - balance);
        drive += slew * (driveTarget - drive);
        filterWet += slew * ((params.filterOn ? 1.0 : 0.0) - filterWet);
        driveWet += slew * ((params.driveOn ? 1.0 : 0.0) - driveWet);
        bodyWet += slew * ((params.bodiesOn ? 1.0 : 0.0) - bodyWet);
        filterCoefficient += slew * (filterTarget - filterCoefficient);
        if (choking) {
            chokeGain = std::max(0., chokeGain - 1 / (rate * .005));
            if (chokeGain == 0)
                envelope = 0;
            x *= chokeGain;
            source.left *= chokeGain;
            source.right *= chokeGain;
        }
        x *= input * velocity;
        if (params.rack.enabled) {
            double exciterEnvelope = (native || params.fm.enabled) ? 1. : (envelope >= .00001 ? envelope : 0);
            Stereo signal{x * exciterEnvelope, x * exciterEnvelope};
            if (stereoSample) {
                double sourceGain = input * (native ? 1 : velocity);
                signal = {source.left * sourceGain * exciterEnvelope,
                          source.right * sourceGain * exciterEnvelope};
            }
            for (int id : rackSequence(params.rack)) {
                // 1.12.1 : un emplacement vide laisse passer le son tel quel, inutile de le visiter.
                if (params.rack.modules[size_t(id)].type == Module::Empty ||
                    isControl(params.rack.modules[size_t(id)].type))
                    continue;
                if ((age & 63) == 1 && upstreamFollower[size_t(id)] >= 0)
                    configureRack(params, size_t(id), midiHz(pitchNow()), false, false);
                rackModules[size_t(id)].setGate(held);
                rackModules[size_t(id)].setSourceEnvelope(envelope * chokeGain * velocity * input);
                rackModules[size_t(id)].setStrike(chokeGain * velocity * input);
                signal = rackModules[size_t(id)].next(signal);
            }
            if (tailAge) {
                double remaining = rate * tailSeconds - double(tailAge);
                double fade = std::clamp(remaining / (rate * .02), 0., 1.);
                signal.left *= fade;
                signal.right *= fade;
                stopWhenSilent(signal);
            }
            return signal;
        } else if (native)
            return {source.left * input, source.right * input};
        else
            for (int module : routes[size_t(std::clamp(params.route, 0, 5))]) {
                if (module == 0) {
                    filterState += filterCoefficient * (x - filterState);
                    x += filterWet * (filterState - x);
                } else if (module == 1) {
                    double y = std::tanh(x * drive);
                    x += driveWet * (y - x);
                } else {
                    double a = bodies[0].next(x), b = bodies[1].next(x);
                    for (size_t i = 0; i < 2; ++i) {
                        level[i] += slew * (levelTarget[i] - level[i]);
                        enabled[i] += slew * ((params.body[i].enabled ? 1.0 : 0.0) - enabled[i]);
                    }
                    double wa = enabled[0] * (1 - balance * enabled[1]);
                    double wb = enabled[1] * (1 - (1 - balance) * enabled[0]);
                    double activeWeight = enabled[0] + enabled[1] - enabled[0] * enabled[1];
                    double y = wa * a * level[0] + wb * b * level[1] + (1 - activeWeight) * x;
                    x += bodyWet * mix * (y - x);
                }
            }
        return {x * (params.fm.enabled ? 1. : envelope), x * (params.fm.enabled ? 1. : envelope)};
    }

private:
    RackParameters routed(const Parameters& p, size_t id) const {
        auto m = p.rack.modules[id];
        m.inputConnected =
            generatorHasInput(p.rack, int(id), p.morphSource || p.toneSource || !p.noSource || p.fm.enabled);
        return m;
    }
    void configureRack(const Parameters& p, size_t id, double hz, bool first = false, bool clock = true) {
        auto m = routed(p, id);
        int previous = upstreamFollower[id];
        if (previous >= 0)
            applyFollower(m, p.rack.modules[size_t(previous)], rackModules[size_t(previous)].modulation());
        if (driftActive && int(id) != driftSlot)
            applyDrift(m, driftCache[id]);
        const bool modernGrain = m.type == Module::Granular && m.grainMode > 0;
        // A stopped host still supplies the tempo for Sync grains, but its fixed
        // PPQ is not a running clock. Legacy modules keep their historical inputs.
        const double bpm = (p.rack.clockRunning || modernGrain) ? p.rack.bpm : 0;
        const double ppq =
            modernGrain && !p.rack.clockRunning ? std::numeric_limits<double>::quiet_NaN() : p.rack.ppq;
        rackModules[id].configure(m, hz, bpm, ppq, first, clock);
    }
    std::array<int, rackSlotCount> upstreamFollower{};
    void targets() {
        upstreamFollower.fill(-1);
        int previous = -1;
        for (int id : rackSequence(params.rack)) {
            if (previous >= 0 && params.rack.modules[size_t(previous)].type == Module::EnvelopeFollower &&
                params.rack.modules[size_t(previous)].on)
                upstreamFollower[size_t(id)] = previous;
            previous = id;
        }
        const bool changedRate = targetRate != rate;
        tailSeconds = params.preparedTail >= 0 ? params.preparedTail : rackTailSeconds(params.rack);
        silenceSeconds = std::min(tailSeconds, rackSilenceGap(params.rack));
        if (params.inputDb != cachedInput)
            inputTarget = dbGain(params.inputDb);
        if (params.driveDb != cachedDrive)
            driveTarget = dbGain(params.driveDb);
        for (size_t i = 0; i < 2; ++i)
            if (params.body[i].levelDb != cachedLevel[i]) {
                levelTarget[i] = dbGain(params.body[i].levelDb);
                cachedLevel[i] = params.body[i].levelDb;
            }
        if (changedRate || params.attack != cachedAttack)
            attackStep = params.attack <= 0 ? 1 : 1 / (rate * params.attack * envScale[0]);
        if (changedRate || params.release != cachedRelease)
            releaseFactor =
                std::exp(std::log(0.00001) / (rate * std::max(0.01, params.release) * envScale[2]));
        const auto& c = params.chassis;
        gainA = levelOf(c[oa_level]);
        gainB = levelOf(c[ob_level]);
        gainSub = levelOf(c[sub_level]);
        gainNoise = levelOf(c[noise_level]);
        mixTargets(c, changedRate);
        sustainLevel = std::clamp(c[env_sustain], 0., 1.);
        decayFactor = std::exp(std::log(0.001) / (rate * std::max(0.001, c[env_decay]) * envScale[1]));
        if (changedRate || params.cutoff != cachedCutoff)
            filterTarget = 1 - std::exp(-2 * pi * std::clamp(params.cutoff, 30.0, rate * 0.45) / rate);
        targetRate = rate;
        cachedInput = params.inputDb;
        cachedDrive = params.driveDb;
        cachedAttack = params.attack;
        cachedRelease = params.release;
        cachedCutoff = params.cutoff;
    }

    void refresh() {
        oscIncrement = std::min(.45, midiHz(pitchNow()) / rate);
        if (!params.rack.enabled) {
            if (legacyPending) {
                for (size_t i = 0; i < 2; ++i)
                    bodies[i].tune(midiHz(legacyNote + legacyInitial[i].detune / 100), legacyInitial[i]);
                legacyPending = false;
            }
            for (size_t i = 0; i < 2; ++i)
                bodies[i].tune(midiHz(note + bend + shift + params.body[i].detune / 100), params.body[i]);
        }
        step = (sample ? sample->rate / rate : 1) *
               std::exp2(
                   (pitchNow() - params.root + params.chassis[wv_tune] + params.chassis[wv_fine] / 100) / 12);
    }
    // Lecture du WAV (1.14.0 : debut, fin, envers, fondus, gain). Avec les reglages de depart
    // (debut 0, fin 100 %, endroit, sans fondu, 0 dB), le calcul est exactement celui d'avant.
    // 1.16.2 : la wave a cote des oscillateurs, en mono (meme debut, fin, boucle, envers, fondus).
    double waveAlongside() {
        double w = 0;
        Stereo unused;
        readWave(w, unused);
        return w;
    }
    bool readWave(double& x, Stereo& source) {
        const auto& c = params.chassis;
        const size_t len = sample->mono.size();
        const size_t first = std::min(len - 1, size_t(std::clamp(c[wv_start], 0., 1.) * double(len)));
        const size_t last =
            std::max(first + 1, std::min(len, size_t(std::clamp(c[wv_end], 0., 1.) * double(len))));
        const double span = double(last - first);
        if (cursor >= span)
            return false;
        const bool reverse = c[wv_reverse] > .5;
        const double position = reverse ? double(last - 1) - cursor : double(first) + cursor;
        if (position < double(first))
            return false;
        size_t i = size_t(position), j = i + 1 < last ? i + 1 : (params.loop ? first : i);
        const double fraction = position - double(i);
        x = sample->mono[i] + (sample->mono[j] - sample->mono[i]) * fraction;
        bool stereo = false;
        if (params.stereoSource && params.rack.enabled && sample->left.size() == len &&
            sample->right.size() == len) {
            source.left = sample->left[i] + (sample->left[j] - sample->left[i]) * fraction;
            source.right = sample->right[i] + (sample->right[j] - sample->right[i]) * fraction;
            stereo = true;
        }
        const double shape = waveShape(c, span);
        if (shape != 1) {
            x *= shape;
            source.left *= shape;
            source.right *= shape;
        }
        cursor += step;
        if (params.loop && cursor >= span)
            cursor = std::fmod(cursor, span);
        return stereo;
    }
    // Fondus d'entree et de sortie (en temps du fichier) et gain du WAV.
    double waveShape(const std::array<double, chassisFieldCount>& c, double span) const {
        double g = c[wv_gain] == 0 ? 1. : dbGain(c[wv_gain]);
        const double ms = sample->rate / 1000;
        if (c[wv_fade_in] > 0)
            g *= std::min(1., cursor / (c[wv_fade_in] * ms));
        if (c[wv_fade_out] > 0)
            g *= std::clamp((span - cursor) / (c[wv_fade_out] * ms), 0., 1.);
        return g;
    }
    // 1.14.0 : decalage de l'oscillateur A (octave, accord fin, moitie de l'epaisseur). 0 par defaut.
    static double oscillatorOffsetA(const Parameters& p) {
        const auto& c = p.chassis;
        return 12 * c[oa_octave] + c[oa_fine] / 100 - c[osc_thick] / 200;
    }
    static double levelOf(double db) { return db <= offDb ? 0. : dbGain(db); }
    // La note part de la hauteur de la note precedente et glisse vers la sienne.
    void startGlide(const Parameters& p) {
        const double time = p.chassis[glide];
        glideSemis = time > 0 && glideFrom >= 0 ? glideFrom - double(note) : 0;
        glideFactor = time > 0 ? std::exp(-32 / (rate * time / 4)) : 0;
    }
    void stepGlide() {
        glideSemis *= glideFactor;
        if (std::abs(glideSemis) < .001)
            glideSemis = 0;
        repitch();
    }
    void startChassis(const Parameters& p, double phaseA, double phaseB) {
        const auto& c = p.chassis;
        oscB.reset(c[ob_morph], c[ob_phase] + phaseB);
        sub.reset(p.oscPhase + phaseA);
        noise.reset(uint32_t(note + 1) * 2654435761u + uint32_t(serial));
        configureOscillators(p, false);
        if (newPath)
            startSlots(p, p.oscPhase + phaseA, c[ob_phase] + phaseB);
    }
    // Oscillateur A (reglages historiques + 1.14.0), oscillateur B, sous-oscillateur.
    void configureOscillators(const Parameters& p, bool withA = true) {
        if (newPath) {
            configureSlots(p);
            return;
        }
        const auto& c = p.chassis;
        const double base = pitchNow();
        if (withA)
            morphSource.configure(midiHz(base + p.oscTune + oscillatorOffsetA(p)), p.oscMorph);
        morphSource.setWidth(c[oa_width] / 100);
        const double ownB = (sourceCents[1] - sourceCents[0]) / 100;
        oscB.configure(
            midiHz(base + 12 * c[ob_octave] + c[ob_tune] + c[ob_fine] / 100 + c[osc_thick] / 200 + ownB),
            c[ob_morph]);
        oscB.setWidth(c[ob_width] / 100);
        const double ownSub =
            sourceCents[2] == sourceCents[0] ? 1. : std::exp2((sourceCents[2] - sourceCents[0]) / 1200);
        sub.setIncrement(morphSource.frequency() * ownSub / 2 / rate);
    }
    // Melange des sources du chassis. Avec les reglages de depart, seul l'oscillateur A sonne, comme avant.
    double chassisOscillators() {
        if (newPath)
            return slotOscillators();
        const auto& c = params.chassis;
        double y = morphSource.next();
        if (gainA != 1)
            y *= gainA;
        if (gainB > 0) {
            if (c[osc_sync] > .5 && morphSource.cycled())
                oscB.resetPhase();
            y += gainB * oscB.next();
        }
        if (gainSub > 0)
            y += gainSub * sub.next();
        if (gainNoise > 0)
            y += gainNoise * .25 * noise.next(c[noise_color]);
        return y;
    }
    // 1.16.0 : le melange des oscillateurs d'avant (1.14 / 1.15) est garde tel quel tant qu'un ancien projet
    // n'utilise aucun reglage nouveau ; sinon les emplacements a types prennent le relais.
    static bool oscNewPath(const Parameters& p) {
        if (!p.morphSource)
            return false;
        const auto& c = p.chassis;
        const double oldSync = c[osc_sync] > .5 ? 1. : 0.;
        const bool legacy = c[osc_layout] < .5 && c[oa_type] < .5 && c[ob_type] < .5 &&
                            (c[sync_amount] == oldSync || c[sync_amount] == 0) && c[fm_amount] <= 0 &&
                            c[ring_level] <= offDb && c[pm_amount] == 0 && c[b_lfo] < .5 &&
                            c[glide_target] < .5 && c[sub_shape] > .5 && c[sub_shape] < 1.5 &&
                            c[sub_octave] < .5 && c[sub_follow] < .5 && c[oa_start] < .5 &&
                            c[ob_start] < .5 && c[oa_track] > .5 && c[ob_track] > .5;
        return !legacy;
    }
    // Passage d'un melange a l'autre pendant une note : les emplacements repartent de la phase courante.
    void switchPath(const Parameters& p) {
        const bool next = oscNewPath(p);
        if (next == newPath)
            return;
        newPath = next;
        if (newPath)
            startSlots(p, morphSource.currentPhase(), oscB.currentPhase());
    }
    // Depart de la note pour un emplacement : fixe (phase reglee), libre (phase gardee), au hasard.
    osc::OscStart slotStart(double mode, double phase, int key) const {
        osc::OscStart s;
        const int m = int(mode + .5);
        s.keepPhase = m == 1;
        s.phase =
            m == 2 ? osc::wrap(double(serial) * .6180339887 + double(note) * .1234 + key * .377) : phase;
        s.seed = uint32_t(note + 1) * 747796405u + uint32_t(serial) * 2891336453u + uint32_t(key);
        s.velocity = velocity;
        s.note = double(note);
        return s;
    }
    void startSlots(const Parameters& p, double phaseA, double phaseB) {
        const auto& c = p.chassis;
        configureSlots(p);
        slotA.start(slotStart(c[oa_start], phaseA, 1));
        slotB.start(slotStart(c[ob_start], phaseB, 2));
        menvLevel = 0;
        menvRising = true;
        lastB = 0;
    }
    // Hauteur, type et reglages des deux emplacements ; sous-oscillateur sur A ou B, une ou deux octaves dessous.
    void configureSlots(const Parameters& p) {
        const auto& c = p.chassis;
        const double base = pitchNow();
        const int glideOn = int(c[glide_target] + .5);
        const double pitchA = glideOn == 2 ? base - glideSemis : base;
        const double pitchB = glideOn == 1 ? base - glideSemis : base;
        const double noteA = c[oa_track] > .5 ? pitchA : 60 + shift;
        const double noteB = c[ob_track] > .5 ? pitchB : 60 + shift;
        const bool thick = c[osc_layout] < .5 || (levelOf(c[ob_level]) > 0 && c[b_lfo] < .5);
        const double half = thick ? c[osc_thick] / 200 : 0;
        const double semisA = noteA + p.oscTune + 12 * c[oa_octave] + c[oa_fine] / 100 - half;
        const double ownB = (sourceCents[1] - sourceCents[0]) / 100;
        const double semisB = noteB + 12 * c[ob_octave] + c[ob_tune] + c[ob_fine] / 100 + half + ownB;
        const double hzA = midiHz(semisA);
        const double hzB = c[b_lfo] > .5 ? c[b_lfo_rate] : midiHz(semisB);
        slotA.setUserTable(p.userTable);
        slotB.setUserTable(p.userTable);
        slotA.configure(oscTypeOf(c[oa_type]), p.oscKnobs[0], hzA, p.oscMorph, c[oa_width] / 100);
        slotB.configure(oscTypeOf(c[ob_type]), p.oscKnobs[1], hzB, c[ob_morph], c[ob_width] / 100);
        const double ownSub =
            sourceCents[2] == sourceCents[0] ? 1. : std::exp2((sourceCents[2] - sourceCents[0]) / 1200);
        const double subHz = (c[sub_follow] > .5 && c[b_lfo] < .5 ? hzB : hzA) * ownSub;
        sub.setShape(int(c[sub_shape] + .5));
        sub.setIncrement(subHz / (c[sub_octave] > .5 ? 4 : 2) / rate);
    }
    // Reglages de la page Melange qui ne changent pas a chaque echantillon.
    void mixTargets(const std::array<double, chassisFieldCount>& c, bool changedRate) {
        gainRing = levelOf(c[ring_level]);
        bLfo = c[b_lfo] > .5;
        polyDest = int(c[pm_dest] + .5);
        polyFromB = c[pm_source] > .5;
        bAudible = gainB > 0 && !bLfo;
        bNeeded = bAudible || c[fm_amount] > 0 || gainRing > 0 || (polyFromB && c[pm_amount] != 0) ||
                  c[sync_amount] > 0;
        if (changedRate || c[menv_attack] != cachedMenvAttack || c[menv_decay] != cachedMenvDecay) {
            menvAttackStep = c[menv_attack] <= 0 ? 1 : 1 / (rate * c[menv_attack]);
            menvDecayFactor = std::exp(std::log(.001) / (rate * std::max(.005, c[menv_decay])));
            cachedMenvAttack = c[menv_attack];
            cachedMenvDecay = c[menv_decay];
        }
    }
    double stepModEnvelope() {
        if (menvRising) {
            menvLevel = std::min(1., menvLevel + menvAttackStep);
            menvRising = menvLevel < 1;
        } else
            menvLevel *= menvDecayFactor;
        return menvLevel;
    }
    // Melange des emplacements (1.16.0) : FM de B vers A, sync dosable, anneau, Poly Mod, B en mode lent.
    double slotOscillators() {
        const auto& c = params.chassis;
        osc::OscIn inA, inB;
        inA.env = inB.env = stepModEnvelope();
        if (c[pm_amount] != 0) {
            const double v = c[pm_amount] * (polyFromB ? std::clamp(lastB * 4, -1., 1.) : inA.env);
            if (polyDest == 0)
                inA.pitchRatio = std::exp2(2 * v);
            else if (polyDest == 1)
                inA.shapeMod = v;
            else
                inA.widthMod = v;
        }
        if (c[fm_amount] > 0)
            inA.pm = c[fm_amount] * 8 * std::clamp(lastB * 4, -1.5, 1.5) / osc::tau;
        const double a = slotA.next(inA);
        double b = 0;
        if (bNeeded)
            b = slotB.nextSynced(inB, slotA.wrapped(), slotA.wrapTime(), c[sync_amount]);
        lastB = b;
        double y = gainA * a;
        if (bAudible)
            y += gainB * b;
        if (gainRing > 0)
            y += gainRing * a * b * 4;
        if (gainSub > 0)
            y += gainSub * sub.next();
        if (gainNoise > 0)
            y += gainNoise * .25 * noise.next(c[noise_color]);
        return y;
    }
    // Vie du rack : la page Vie du chassis (1.15.0) quand son interrupteur est allume ; sinon, pour les
    // anciens reglages, le premier module Derive actif dans l'ordre du rack (driftSlot, -1 = aucun).
    // Les reglages des modules suivent la vie a chaque bloc audio (apply) ; la hauteur, plus sensible,
    // est remise a jour tous les 128 echantillons.
    void findDrift(const Parameters& p) {
        driftSlot = -1;
        driftActive = lifeSwitch(p.chassis);
        if (driftActive)
            life = chassisLife(p.chassis);
        else if (p.rack.enabled)
            for (int id : rackSequence(p.rack)) {
                const auto& m = p.rack.modules[size_t(id)];
                if (m.on && m.type == Module::Drift) {
                    driftSlot = id;
                    driftActive = true;
                    life = m.life;
                    break;
                }
            }
        lifeMoves = driftActive || sourceLive(p);
    }
    static bool sourceLive(const Parameters& p) { return lifeSwitch(p.chassis) && p.chassis[ls_drift] > 0; }
    static double transposeOf(const Parameters& p) { return std::round(p.chassis[transpose]); }
    double pitchNow() const { return note + bend + driftSemis + glideSemis + shift; }
    // 1.15.0, vie de la source au debut de la note : variations d'enveloppe et de niveau.
    void startLife(const Parameters& p) {
        const auto& c = p.chassis;
        const bool on = lifeSwitch(c);
        envScale = {1, 1, 1};
        if (on && c[ls_env] > 0)
            for (size_t k = 0; k < 3; ++k)
                envScale[k] = 1 + c[ls_env] * sourceLifeSpread * noteChance(drift, int(k));
        if (on && c[ls_level] > 0)
            velocity *= 1 + c[ls_level] * sourceLifeSpread * noteChance(drift, 3);
        cachedAttack = cachedRelease = -1000;
        sourceCents.fill(0);
        if (sourceLive(p))
            for (size_t k = 0; k < 3; ++k)
                sourceCents[k] = sourceDriftCents(c, drift, int(k), driftVoiceTime());
        shift = transposeOf(p) + sourceCents[0] / 100;
    }
    // Phase de depart au hasard de l'oscillateur A (1) ou B (2) : 0 tant que la vie de la source dort.
    double randomPhase(const Parameters& p, int osc) const {
        const auto& c = p.chassis;
        if (!lifeSwitch(c) || c[ls_phase] <= 0)
            return 0;
        return c[ls_phase] * (noteChance(drift, 3 + osc) + 1) * .5;
    }
    double driftVoiceTime() const { return drift.voiceOffset + double(age) / rate; }
    double driftGlobalTime() const { return double(drift.startClock + age) / rate; }
    double driftPitch() const {
        if (!driftActive)
            return 0;
        return driftSemitones(life, drift, driftVoiceTime(), driftGlobalTime());
    }
    // Ecarts des modules recalcules toutes les 20 ms : le mouvement dure des secondes.
    void refreshDrift(bool now) {
        if (!driftActive || (!now && age < driftStamp + uint64_t(rate * .02)))
            return;
        driftStamp = age;
        for (size_t i = 0; i < rackSlotCount; ++i)
            driftOffsets(driftCache[i], int(i), life, drift, driftVoiceTime(), driftGlobalTime());
    }
    void updateDriftPitch() {
        const double semis = driftPitch();
        auto cents = sourceCents;
        if (sourceLive(params))
            for (size_t k = 0; k < 3; ++k)
                cents[k] = sourceDriftCents(params.chassis, drift, int(k), driftVoiceTime());
        if (semis == driftSemis && cents == sourceCents)
            return;
        driftSemis = semis;
        sourceCents = cents;
        shift = transposeOf(params) + sourceCents[0] / 100;
        repitch();
    }
    // Hauteur de toutes les sources apres un changement de derive ou de glisse.
    void repitch() {
        refresh();
        if (params.morphSource)
            configureOscillators(params);
        if (params.fm.enabled)
            fm.configure(midiHz(pitchNow()), params.fm, params.attack, params.release, velocity);
        if (params.toneSource && external)
            external->pitch(bend + driftSemis + shift);
    }
    // 1.12.1 : une note relachee dont la sortie reste sous -90 dB plus longtemps que le plus long
    // silence possible du rack (retour d'echo...) n'est plus calculee. Le son ne change pas.
    static constexpr double silenceLevel = 3.1622776601683795e-5;
    void stopWhenSilent(Stereo s) {
        if (std::max(std::abs(s.left), std::abs(s.right)) >= silenceLevel)
            quietAge = 0;
        else if (++quietAge > uint64_t(rate * silenceSeconds))
            active = false;
    }
    uint64_t quietAge = 0;
    double silenceSeconds = 30, chokeGain = 1;
    bool choking = false;
    int driftSlot = -1;
    bool driftActive = false, lifeMoves = false;
    LifeParameters life;
    // 1.15.0 : transposition + derive de l'oscillateur A (demi-tons), derive propre de A, B et du sous-osc.
    double shift = 0;
    std::array<double, 3> sourceCents{}, envScale{{1, 1, 1}};
    DriftState drift;
    double driftSemis = 0;
    uint64_t driftStamp = 0;
    std::array<DriftOffsets, rackSlotCount> driftCache{};
    int spectralPhase = 0;
    std::array<BodyParameters, 2> legacyInitial{};
    bool legacyPending = false;
    double legacyNote = 60, oscIncrement = 0;
    MorphSource morphSource, oscB;
    // 1.16.0 : emplacements a types et page Melange.
    OscillatorSlot slotA, slotB;
    bool newPath = false, bLfo = false, polyFromB = false, bAudible = false, bNeeded = false,
         menvRising = false;
    int polyDest = 0;
    double gainRing = 0, lastB = 0, menvLevel = 0, menvAttackStep = 1, menvDecayFactor = .999;
    double cachedMenvAttack = -1, cachedMenvDecay = -1;
    SubOscillator sub;
    ChassisNoise noise;
    double glideSemis = 0, glideFactor = 0, gainA = 1, gainB = 0, gainSub = 0, gainNoise = 0,
           sustainLevel = 1, decayFactor = 1;
    bool peaked = false;
    std::array<StereoRackModule, rackSlotCount> rackModules;
    double oscPhase = 0, tailSeconds = 0;
    uint64_t tailAge = 0;
    double targetRate = -1, cachedInput = -1000, cachedDrive = -1000, cachedAttack = -1000,
           cachedRelease = -1000, cachedCutoff = -1000;
    std::array<double, 2> cachedLevel{{-1000, -1000}};
    FmSource fm;
    Parameters params;
    const Sample* sample = nullptr;
    std::array<Resonator, 2> bodies;
    double rate = 48000, slew = 0.001, velocity = 0, step = 1, cursor = 0, bend = 0, filterState = 0;
    double input = 1, mix = 0.8, balance = 0.5, drive = 1, filterWet = 0, driveWet = 0, bodyWet = 1;
    double inputTarget = 1, driveTarget = 1, filterCoefficient = 0.5, filterTarget = 0.5, attackStep = 1,
           releaseFactor = 0.99;
    std::array<double, 2> level{{1, 1}}, levelTarget{{1, 1}}, enabled{{1, 1}};
    uint64_t age = 0;
    uint32_t random = 1;
};
class Engine {
public:
    void setVoiceSources(const std::array<VoiceSource*, 16>& sources) {
        for (size_t i = 0; i < 16; ++i)
            voices[i].external = sources[i];
    }
    Parameters parameters;
    const Sample* sample = nullptr;
    bool clipped = false;
    double peak = 0;
    void prepareFx(size_t id) {
        for (auto& v : voices)
            v.prepareFx(id);
    }
    void prepare(double sr) {
        (void)rackOrders();
        rate = sr;
        slew = 1 - std::exp(-1 / (rate * 0.01));
        for (size_t i = 0; i < voices.size(); ++i) {
            unsigned k = unsigned(i), phase = 0;
            for (int b = 0; b < 4; ++b) {
                phase = (phase << 1) | (k & 1);
                k >>= 1;
            }
            voices[i].prepare(sr, int(phase * 16));
        }
        for (size_t id = 0; id < rackSlotCount; ++id)
            if (parameters.rack.modules[id].type == Module::FxRack)
                prepareFx(id);
        fadeSamples = std::max(1, int(sr * .003));
        panic();
        gain = dbGain(parameters.outputDb);
        outputTarget = gain;
        currentRoute = std::clamp(parameters.route, 0, 5);
        pendingRoute = currentRoute;
        currentRack = pendingRack = parameters.rack;
        currentNoSource = pendingNoSource = parameters.noSource;
        currentMorph = parameters.morphSource;
        currentTone = parameters.toneSource;
        currentTonePreset = parameters.tonePreset;
        routeFade = 1;
        routeStage = 0;
        updateOutputCeiling();
    }
    void beginBlock() {
        if (currentMorph != parameters.morphSource || currentTone != parameters.toneSource ||
            (parameters.toneSource && currentTonePreset != parameters.tonePreset)) {
            for (size_t i = 0; i < voices.size(); ++i)
                if (voices[i].active) {
                    beginReplacement(i);
                    if (!voices[i].held)
                        voices[i].active = false;
                }
            currentMorph = parameters.morphSource;
            currentTone = parameters.toneSource;
            currentTonePreset = parameters.tonePreset;
        }
        blockOffset = 0;
        peak = 0;
        clipped = false;
        updateOutputCeiling();
        outputTarget = dbGain(parameters.outputDb);
        int requested = parameters.rack.enabled ? currentRoute : std::clamp(parameters.route, 0, 5);
        if (requested != pendingRoute || parameters.noSource != pendingNoSource ||
            topologyDiff(parameters.rack, pendingRack)) {
            pendingRoute = requested;
            pendingRack = parameters.rack;
            pendingNoSource = parameters.noSource;
            routeStage = 1;
        }
        reconcilePolyphony();
        auto p = snapshot();
        for (auto& v : voices)
            if (v.active)
                v.apply(p);
    }
    void panic() {
        spectralClock = 0;
        fadeRemaining.fill(0);
        fadeFrom.fill({});
        lastContribution.fill({});
        for (auto& v : voices) {
            v.active = false;
            if (v.external)
                v.external->reset();
        }
        sustain.fill(false);
        keyUp.fill(false);
        bend.fill(0);
        expression.fill(1);
        volume.fill(1);
    }
    void noteOn(int note, int channel, double vel, int origin = 0) {
        channel = std::clamp(channel, 1, 16);
        reconcilePolyphony();
        size_t id = 0;
        if (activeVoices() < voiceLimit()) {
            for (size_t i = 0; i < voices.size(); ++i)
                if (!voices[i].active) {
                    id = i;
                    break;
                }
        } else {
            id = stealCandidate();
            beginReplacement(id);
        }
        if (fadeRemaining[id] > 0) {
            fadeFrom[id] = lastContribution[id];
            fadeRemaining[id] = fadeSamples;
        }
        keyUp[id] = false;
        voices[id].origin = origin;
        voices[id].glideFrom = lastNote;
        lastNote = note;
        auto p = snapshot();
        voices[id].start(note, channel, vel, ++counter, p, sample, bend[size_t(channel - 1)]);
    }

    // 1.12.2, mode Coupe du sequenceur : les notes du sequenceur encore jouees sur ce canal
    // perdent leur source (fondu 5 ms) ; leurs queues d'effets finissent de sonner.
    void chokeLine(int channel) {
        for (auto& v : voices)
            if (v.active && v.channel == channel && v.origin != 0)
                v.choke();
    }
    void noteOff(int note, int channel, int origin = 0) {
        for (size_t i = 0; i < voices.size(); ++i) {
            auto& v = voices[i];
            if (v.active && v.note == note && v.channel == channel && v.origin == origin) {
                keyUp[i] = true;
                if (origin != 0 || !sustain[size_t(channel - 1)])
                    v.release();
            }
        }
    }
    void pitchBend(int channel, double s) {
        bend[size_t(channel - 1)] = s;
        for (auto& v : voices)
            if (v.active && v.channel == channel)
                v.pitch(s);
    }
    void setSustain(int channel, bool on) {
        sustain[size_t(channel - 1)] = on;
        if (!on)
            for (size_t i = 0; i < voices.size(); ++i)
                if (voices[i].channel == channel && keyUp[i])
                    voices[i].release();
    }
    void control(int ch, int cc, int val) {
        if (ch < 1 || ch > 16)
            return;
        for (auto& v : voices)
            if (v.active && v.channel == ch && v.paramsTone())
                v.external->control(cc, val);
        size_t c = size_t(ch - 1);
        if (cc == 64)
            setSustain(ch, val >= 64);
        else if (cc == 7)
            volume[c] = val / 127.0;
        else if (cc == 11)
            expression[c] = val / 127.0;
        else if (cc == 120) {
            for (size_t i = 0; i < voices.size(); ++i)
                if (voices[i].channel == ch) {
                    voices[i].active = false;
                    fadeRemaining[i] = 0;
                    lastContribution[i] = {};
                }
        } else if (cc == 123) {
            for (size_t i = 0; i < voices.size(); ++i)
                if (voices[i].channel == ch) {
                    keyUp[i] = true;
                    if (!sustain[c])
                        voices[i].release();
                }
        } else if (cc == 121) {
            setSustain(ch, false);
            pitchBend(ch, 0);
            expression[c] = volume[c] = 1;
        }
    }
    Stereo nextStereo() {
        ++blockOffset;
        ++spectralClock;
        if (routeStage == 1) {
            routeFade = std::max(0.0, routeFade - 1 / (rate * 0.004));
            if (routeFade == 0) {
                currentRoute = pendingRoute;
                currentRack = pendingRack;
                currentNoSource = pendingNoSource;
                auto p = snapshot();
                for (auto& v : voices)
                    if (v.active)
                        v.apply(p);
                routeStage = 2;
            }
        } else if (routeStage == 2) {
            routeFade = std::min(1.0, routeFade + 1 / (rate * 0.004));
            if (routeFade == 1)
                routeStage = 0;
        }
        Stereo out;
        for (size_t i = 0; i < voices.size(); ++i) {
            auto& v = voices[i];
            if (!v.active && fadeRemaining[i] == 0)
                continue;
            Stereo s;
            if (v.active) {
                s = v.nextStereo();
                double scale = expression[size_t(v.channel - 1)] * volume[size_t(v.channel - 1)];
                s.left *= scale;
                s.right *= scale;
            }
            if (fadeRemaining[i] > 0) {
                double old = double(fadeRemaining[i]) / fadeSamples;
                s.left = old * fadeFrom[i].left + (1 - old) * s.left;
                s.right = old * fadeFrom[i].right + (1 - old) * s.right;
                --fadeRemaining[i];
            }
            lastContribution[i] = s;
            out.left += s.left;
            out.right += s.right;
        }
        synthBus(out);
        gain += slew * (outputTarget - gain);
        out.left *= gain * routeFade;
        out.right *= gain * routeFade;
        double pk = std::max(std::abs(out.left), std::abs(out.right));
        peak = std::max(peak, pk);
        if (pk > outputCeiling)
            clipped = true;
        out.left = std::clamp(out.left, -outputCeiling, outputCeiling);
        out.right = std::clamp(out.right, -outputCeiling, outputCeiling);
        return out;
    }
    double next() { return nextStereo().mono(); }

    int activeVoices() const {
        int n = 0;
        for (auto& v : voices)
            if (v.active)
                ++n;
        return n;
    }

private:
    // 1.15.0 : bus synthe, apres le melange des notes et avant la Sortie synthe. Vide pour l'instant :
    // il recevra BANDE en 1.16.0.
    static void synthBus(Stereo&) {}
    // A genuinely dry imported WAV may reach full scale. Keep the historic
    // protection for processed signals; do not flatten the top 2% of a dry file.
    double outputCeiling = .98;
    void updateOutputCeiling() {
        const auto& p = parameters;
        bool dry = p.rack.enabled && p.useSample && sample && !p.morphSource && !p.toneSource &&
                   !p.fm.enabled && !p.noSource;
        for (const auto& m : p.rack.modules)
            if (m.on && m.type != Module::Empty)
                dry = false;
        outputCeiling = dry ? 1. : .98;
    }
    int voiceLimit() const { return std::clamp(parameters.polyphony, 1, 16); }
    size_t stealCandidate() const {
        size_t best = voices.size();
        for (size_t i = 0; i < voices.size(); ++i)
            if (voices[i].active) {
                if (best == voices.size() || (!voices[i].held && voices[best].held) ||
                    (voices[i].held == voices[best].held && voices[i].serial < voices[best].serial))
                    best = i;
            }
        return best == voices.size() ? 0 : best;
    }
    void beginReplacement(size_t i) {
        fadeFrom[i] = lastContribution[i];
        fadeRemaining[i] = fadeSamples;
    }
    void reconcilePolyphony() {
        int excess = activeVoices() - voiceLimit();
        while (excess-- > 0) {
            size_t i = stealCandidate();
            beginReplacement(i);
            voices[i].active = false;
            keyUp[i] = false;
        }
    }
    static bool topologyDiff(const RackConfig& a, const RackConfig& b) {
        if (!a.enabled && !b.enabled)
            return false;
        if (a.enabled != b.enabled || rackSequence(a) != rackSequence(b))
            return true;
        for (size_t i = 0; i < rackSlotCount; ++i)
            if (a.modules[i].type != b.modules[i].type || a.modules[i].modernDsp != b.modules[i].modernDsp ||
                a.modules[i].grainMode != b.modules[i].grainMode ||
                (makesSound(a.modules[i].type) && a.modules[i].on != b.modules[i].on))
                return true;
        return false;
    }
    Parameters snapshot() const {
        auto p = parameters;
        p.spectralClock = spectralClock;
        if (p.rack.clockRunning)
            p.rack.ppq += double(blockOffset) * p.rack.bpm / (60 * rate);
        p.noSource = currentNoSource;
        p.route = currentRoute;
        p.rack.enabled = currentRack.enabled;
        p.rack.order = currentRack.order;
        p.rack.customChain = currentRack.customChain;
        p.rack.chain = currentRack.chain;
        for (size_t i = 0; i < rackSlotCount; ++i) {
            p.rack.modules[i].type = currentRack.modules[i].type;
            p.rack.modules[i].modernDsp = currentRack.modules[i].modernDsp;
            p.rack.modules[i].grainMode = currentRack.modules[i].grainMode;
            if (makesSound(p.rack.modules[i].type))
                p.rack.modules[i].on = currentRack.modules[i].on;
        }
        p.preparedTail = rackTailSeconds(p.rack);
        return p;
    }
    bool currentMorph = false, currentTone = false;
    int currentTonePreset = 0;
    bool currentNoSource = false, pendingNoSource = false;
    RackConfig currentRack, pendingRack;
    std::array<Voice, 16> voices;
    std::array<bool, 16> sustain{}, keyUp{};
    std::array<double, 16> bend{}, expression{}, volume{};
    int lastNote = -1; // 1.14.0 : derniere note jouee, point de depart du glisse.
    std::array<Stereo, 16> fadeFrom{}, lastContribution{};
    std::array<int, 16> fadeRemaining{};
    int fadeSamples = 144;
    uint64_t spectralClock = 0, counter = 0, blockOffset = 0;
    double rate = 48000, slew = 0.001, gain = 1, outputTarget = 1, routeFade = 1;
    int currentRoute = 0, pendingRoute = 0, routeStage = 0;
};
} // namespace anks
