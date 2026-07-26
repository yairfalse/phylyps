#include "plugin/PhylypsEditor.h"

namespace {

constexpr int headerHeight = 48;

const auto background = juce::Colour::fromRGB(22, 24, 27);
const auto panel = juce::Colour::fromRGB(35, 38, 43);
const auto text = juce::Colour::fromRGB(225, 228, 232);
const auto blue = juce::Colour::fromRGB(76, 145, 210);
const auto violet = juce::Colour::fromRGB(156, 110, 220);
const auto amber = juce::Colour::fromRGB(222, 170, 92);
const auto red = juce::Colour::fromRGB(214, 106, 96);

void configureKnob(juce::Slider& slider, juce::Colour accent) {
    slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    slider.setColour(juce::Slider::rotarySliderFillColourId, accent);
    slider.setColour(juce::Slider::rotarySliderOutlineColourId,
                     text.withAlpha(0.2F));
    slider.setColour(juce::Slider::thumbColourId, text);
    slider.setPopupDisplayEnabled(true, true, nullptr);
}

} // namespace

PhylypsAudioProcessorEditor::PhylypsAudioProcessorEditor(
    PhylypsAudioProcessor& audioProcessor)
    : AudioProcessorEditor(audioProcessor), processor_(audioProcessor) {
    const std::array<const char*, 4> names{"CRUSH", "FOLD", "METAL", "STUTTER"};
    for (std::size_t index = 0; index < modeButtons_.size(); ++index) {
        auto& button = modeButtons_[index];
        button.setButtonText(names[index]);
        button.setColour(juce::TextButton::buttonColourId,
                         panel.brighter(0.08F));
        button.setColour(juce::TextButton::textColourOffId,
                         text.withAlpha(0.85F));
        button.onClick = [this, index] {
            *processor_.mode = static_cast<int>(index);
        };
        addAndMakeVisible(button);
    }

    addKnob(*processor_.amount, "AMOUNT", {320, 66, 92, 92}, red);
    addKnob(*processor_.character, "CHARACTER", {430, 82, 62, 62}, amber);
    addKnob(*processor_.tone, "TONE", {508, 82, 62, 62}, blue);
    addKnob(*processor_.mix, "MIX", {586, 82, 62, 62}, violet);
    addKnob(*processor_.output, "OUTPUT", {664, 82, 62, 62}, text);

    setSize(760, 200);
    startTimerHz(15);
}

void PhylypsAudioProcessorEditor::addKnob(juce::RangedAudioParameter& parameter,
                                          const char* label,
                                          juce::Rectangle<int> bounds,
                                          juce::Colour accent) {
    auto control = std::make_unique<Control>();
    configureKnob(control->slider, accent);
    control->attachment = std::make_unique<juce::SliderParameterAttachment>(
        parameter, control->slider);
    control->label = label;
    control->bounds = bounds;
    addAndMakeVisible(control->slider);
    knobs_.push_back(std::move(control));
}

void PhylypsAudioProcessorEditor::resized() {
    for (std::size_t index = 0; index < modeButtons_.size(); ++index)
        modeButtons_[index].setBounds(24,
                                      64 + static_cast<int>(index) * 30, 110,
                                      26);
    for (auto& control : knobs_)
        control->slider.setBounds(control->bounds);
}

void PhylypsAudioProcessorEditor::timerCallback() {
    const auto active = processor_.mode->getIndex();
    for (std::size_t index = 0; index < modeButtons_.size(); ++index) {
        const auto on = static_cast<int>(index) == active;
        modeButtons_[index].setColour(juce::TextButton::buttonColourId,
                                      on ? red : panel.brighter(0.08F));
        modeButtons_[index].setColour(juce::TextButton::textColourOffId,
                                      on ? background : text.withAlpha(0.85F));
    }
}

void PhylypsAudioProcessorEditor::paint(juce::Graphics& graphics) {
    graphics.fillAll(background);
    graphics.setColour(text);
    graphics.setFont(juce::FontOptions(20.0F, juce::Font::bold));
    graphics.drawText("PHYLYPS", 14, 10, 200, 30,
                      juce::Justification::centredLeft);
    graphics.setColour(violet);
    graphics.setFont(juce::FontOptions(11.0F));
    graphics.drawText("RUIN, TUNED.", getWidth() - 200, 12, 186, 26,
                      juce::Justification::centredRight);

    graphics.setColour(panel);
    graphics.fillRoundedRectangle(8.0F, static_cast<float>(headerHeight),
                                  static_cast<float>(getWidth() - 16),
                                  static_cast<float>(getHeight() - headerHeight
                                                     - 8),
                                  6.0F);
    graphics.setColour(text.withAlpha(0.5F));
    graphics.setFont(juce::FontOptions(11.0F, juce::Font::bold));
    graphics.drawText("MODE", 24, headerHeight + 2, 110, 14,
                      juce::Justification::centredLeft);

    graphics.setColour(text.withAlpha(0.65F));
    graphics.setFont(juce::FontOptions(10.0F));
    for (const auto& control : knobs_)
        graphics.drawText(control->label, control->bounds.getX() - 10,
                          control->bounds.getBottom() + 2,
                          control->bounds.getWidth() + 20, 12,
                          juce::Justification::centred);
}
