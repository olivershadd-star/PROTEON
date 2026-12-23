#pragma once
#include <stddef.h>
#include <memory>
#include "VoiceSource.h"
#include "../third_party/rmc/Engine/ToneEngine.h"
#include "../third_party/rmc/TonePresets.h"
#include "../third_party/rmc/ZcrPresets.h"
class ToneBank {
    std::array<mcr7::Track, 6> tones;
    class Source final : public anks::VoiceSource {
        ToneBank* bank = nullptr;
        mcr7::ToneEngine synth;
        int preset = -1, note = 60, seed = 1;
        double tempo = -1;

    public:
        void prepare(ToneBank& b, int index, double sr) {
            bank = &b;
            seed = 9157 + index * 97;
            synth.prepare(sr, 8);
            reset();
            preset = -1;
            tempo = -1;
        }
        void start(int n, double velocity, double bend, int p, double bpm) override {
            reset();
            update(p, bpm);
            note = n;
            synth.pitchBend(float(bend / 2));
            synth.noteOn(n, juce::jlimit(1, 127, int(velocity * 127)));
        }
        void update(int p, double bpm) override {
            p = juce::jlimit(0, 5 + mcr7::zcrPresetCount, p);
            if (p != preset || bpm != tempo) {
                preset = p;
                tempo = bpm;
                synth.update(p < 6 ? bank->tones[size_t(p)] : bank->zcrTones()[size_t(p - 6)], bpm);
            }
        }
        void release() override { synth.noteOff(note); }
        void reset() override {
            synth.kill();
            synth.seedRandom(seed);
            synth.modWheel(0);
            synth.aftertouch(0);
            synth.cc74(0);
        }
        void pitch(double semitones) override { synth.pitchBend(float(semitones / 2)); }
        void control(int cc, int value) override {
            if (cc == 1)
                synth.modWheel(value / 127.f);
            if (cc == 74)
                synth.cc74(value / 127.f);
        }
        bool silent() const override { return synth.isSilent(); }
        anks::Stereo next() override {
            float l = 0, r = 0;
            synth.render(&l, &r, 0, 1);
            return {l, r};
        }
    };
    std::array<Source, 16> sources;

    static const std::array<mcr7::Track, mcr7::zcrPresetCount>& zcrTones() {
        static const auto bank = [] {
            auto values = std::make_unique<std::array<mcr7::Track, mcr7::zcrPresetCount>>();
            for (int i = 0; i < mcr7::zcrPresetCount; ++i)
                mcr7::loadZcrTone((*values)[size_t(i)].tone, i);
            return values;
        }();
        return *bank;
    }
public:
    ToneBank() {
        for (int p = 0; p < 6; ++p)
            mcr7::loadTone(tones[p].tone, p);
    }
    void prepare(double sr) {
        zcrTones();
        mcr7::dsp::WavetableBank::get();
        for (int i = 0; i < 16; ++i)
            sources[i].prepare(*this, i, sr);
    }
    std::array<anks::VoiceSource*, 16> pointers() {
        std::array<anks::VoiceSource*, 16> p{};
        for (int i = 0; i < 16; ++i)
            p[i] = &sources[i];
        return p;
    }
    static const char* name(int p) { return mcr7::toneName(p); }
};
