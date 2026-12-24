// PROTEON - ANKS Labs
#pragma once
#include "../lab/Lab.h"
#include <juce_audio_processors/juce_audio_processors.h>

class ProteonProcessor final : public juce::AudioProcessor
{
public:
    ProteonProcessor ();
    proteon::Lab lab;

    void prepareToPlay (double sr, int) override { lab.prepare (sr); }

    void releaseResources () override {}

    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    bool isBusesLayoutSupported (const BusesLayout& l) const override
    {
        return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
    }

    juce::AudioProcessorEditor* createEditor () override;

    bool hasEditor () const override { return true; }

    const juce::String getName () const override { return "PROTEON"; }

    bool acceptsMidi () const override { return true; }

    bool producesMidi () const override { return false; }

    double getTailLengthSeconds () const override { return 4; }

    int getNumPrograms () override { return 1; }

    int getCurrentProgram () override { return 0; }

    void setCurrentProgram (int) override {}

    const juce::String getProgramName (int) override { return {}; }

    void changeProgramName (int, const juce::String&) override {}

    // Le programme demarre toujours sur un projet vide : l'etat garde par la fenetre n'est relu que sur demande du menu.
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

private:
    const juce::uint32 born = juce::Time::getMillisecondCounter();
};
