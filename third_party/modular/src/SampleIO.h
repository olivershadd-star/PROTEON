#pragma once
#include <juce_audio_formats/juce_audio_formats.h>
#include "Engine.h"
namespace anks {
inline juce::String decodeSample(const juce::MemoryBlock& bytes, std::unique_ptr<anks::Sample>& result,
                                 double maxSeconds = 10, size_t maxBytes = 16 * 1024 * 1024) {
    if (bytes.getSize() == 0 || bytes.getSize() > maxBytes)
        return "Fichier vide ou superieur a 16 Mo.";
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader(
        formats.createReaderFor(std::make_unique<juce::MemoryInputStream>(bytes, false)));
    if (!reader)
        return "Format audio illisible. Utiliser WAV ou AIFF.";
    if (reader->sampleRate < 8000 || reader->sampleRate > 192000 || reader->lengthInSamples < 2 ||
        reader->lengthInSamples > reader->sampleRate * maxSeconds || reader->numChannels < 1 ||
        reader->numChannels > 2)
        return "Audio : duree depassee, mono/stereo requis, 8 a 192 kHz.";
    const int n = int(reader->lengthInSamples);
    juce::AudioBuffer<float> buffer(int(reader->numChannels), n);
    if (!reader->read(&buffer, 0, n, 0, true, true))
        return "Lecture audio incomplete.";
    auto s = std::make_unique<anks::Sample>();
    s->rate = reader->sampleRate;
    s->mono.resize(size_t(n));
    const bool stereo = buffer.getNumChannels() == 2;
    if (stereo) {
        s->left.resize(size_t(n));
        s->right.resize(size_t(n));
    }
    for (int i = 0; i < n; ++i) {
        double x = buffer.getSample(0, i);
        if (!std::isfinite(x))
            return "Le fichier contient des valeurs audio invalides.";
        if (stereo) {
            double right = buffer.getSample(1, i);
            if (!std::isfinite(right))
                return "Le fichier contient des valeurs audio invalides.";
            s->left[size_t(i)] = float(std::clamp(x, -1.0, 1.0));
            s->right[size_t(i)] = float(std::clamp(right, -1.0, 1.0));
            x = (x + right) * 0.5;
        }
        s->mono[size_t(i)] = float(std::clamp(x, -1.0, 1.0));
    }
    result = std::move(s);
    return {};
}
// 1.16.0 : note d'origine ecrite dans un WAV (bloc smpl, MidiUnityNote), -1 si absente.
inline int waveRootNote(const juce::MemoryBlock& bytes) {
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatReader> reader(
        wav.createReaderFor(new juce::MemoryInputStream(bytes, false), true));
    if (!reader || !reader->metadataValues.containsKey("MidiUnityNote"))
        return -1;
    const int note = reader->metadataValues.getValue("MidiUnityNote", "-1").getIntValue();
    return note >= 0 && note <= 127 ? note : -1;
}
} // namespace anks
