#pragma once

#include "core/Destructor.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <vector>

class PhylypsAudioProcessor final : public juce::AudioProcessor {
public:
    PhylypsAudioProcessor();
    ~PhylypsAudioProcessor() override = default;

    void prepareToPlay(double sampleRate, int maximumBlockSize) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 6.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    juce::AudioParameterChoice* mode{nullptr};
    juce::AudioParameterFloat* amount{nullptr};
    juce::AudioParameterFloat* character{nullptr};
    juce::AudioParameterFloat* tone{nullptr};
    juce::AudioParameterFloat* mix{nullptr};
    juce::AudioParameterFloat* output{nullptr};

private:
    std::vector<juce::RangedAudioParameter*> parameters_;
    phylyps::Destructor destructor_;
    double hostSampleRate_{44100.0};
    double fallbackPpq_{0.0};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PhylypsAudioProcessor)
};
