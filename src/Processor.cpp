#include "Processor.h"
ProteonProcessor::ProteonProcessor() : AudioProcessor (BusesProperties().withOutput ("Sortie", juce::AudioChannelSet::stereo(), true)) {}
void ProteonProcessor::processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    for (const auto m : midi)
    {
        const auto msg = m.getMessage();
        if (msg.isNoteOnOrOff()) { lab.midiSeen = true; lab.core.keyboard (msg.getNoteNumber(), msg.getFloatVelocity(), msg.isNoteOn()); }
    }
    midi.clear();
    if (b.getNumChannels() < 2) { b.clear(); return; }
    lab.core.process (b.getWritePointer (0), b.getWritePointer (1), b.getNumSamples());
    for (int c = 2; c < b.getNumChannels(); ++c) b.clear (c, 0, b.getNumSamples());
}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ProteonProcessor(); }
