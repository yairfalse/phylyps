#pragma once

#include "plugin/PhylypsProcessor.h"

#include <juce_gui_extra/juce_gui_extra.h>

#include <array>
#include <memory>
#include <vector>

class PhylypsAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                          private juce::Timer {
public:
    explicit PhylypsAudioProcessorEditor(PhylypsAudioProcessor&);
    ~PhylypsAudioProcessorEditor() override = default;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    struct Control {
        juce::Slider slider;
        std::unique_ptr<juce::SliderParameterAttachment> attachment;
        juce::String label;
        juce::Rectangle<int> bounds;
    };

    void timerCallback() override;
    void addKnob(juce::RangedAudioParameter& parameter, const char* label,
                 juce::Rectangle<int> bounds, juce::Colour accent);

    PhylypsAudioProcessor& processor_;
    std::array<juce::TextButton, 4> modeButtons_;
    std::vector<std::unique_ptr<Control>> knobs_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PhylypsAudioProcessorEditor)
};
