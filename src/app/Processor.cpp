#include "Processor.h"
#include "French.h"

ProteonProcessor::ProteonProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Sortie", juce::AudioChannelSet::stereo(), true))
{
    installFrench();
}

void ProteonProcessor::getStateInformation (juce::MemoryBlock& m)
{
    juce::MemoryOutputStream o (m, false);
    o.writeText (juce::JSON::toString (lab.project.toVar(), true), false, false, nullptr);
}

void ProteonProcessor::setStateInformation (const void* data, int size)
{
    if (juce::Time::getMillisecondCounter() - born < 4000)
        return;
    const auto tmp = juce::File::createTempFile (".proteon");
    if (size > 0 && tmp.replaceWithData (data, (size_t) size))
    {
        if (const auto r = lab.open (tmp); r.failed())
            lab.say (r.getErrorMessage());
        lab.file = juce::File();
    }
    tmp.deleteFile();
}

void ProteonProcessor::processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    for (const auto m : midi)
    {
        const auto msg = m.getMessage();
        if (msg.isNoteOnOrOff())
        {
            lab.midiSeen = true;
            lab.core.keyboard (msg.getNoteNumber(), msg.getFloatVelocity(), msg.isNoteOn());
        }
        else if (msg.isController())
            lab.core.controller (msg.getControllerNumber(), msg.getChannel(), (float) msg.getControllerValue() / 127);
    }
    midi.clear();
    if (b.getNumChannels() < 2)
    {
        b.clear();
        return;
    }
    lab.core.process (b.getWritePointer (0), b.getWritePointer (1), b.getNumSamples());
    for (int c = 2; c < b.getNumChannels(); ++c)
        b.clear (c, 0, b.getNumSamples());
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ProteonProcessor();
}
