#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"
class AirLookAndFeel : public juce::LookAndFeel_V4
{
public:
    AirLookAndFeel();
    void setAnimationPhase(float phase) noexcept { animationPhase = phase; }
    void drawRotarySlider(juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    void drawToggleButton(juce::Graphics&, juce::ToggleButton&, bool, bool) override;
private:
    float animationPhase = 0.0f; // independent visual animation clock
};
class EC_AIRAudioProcessorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit EC_AIRAudioProcessorEditor(EC_AIRAudioProcessor&);
    ~EC_AIRAudioProcessorEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    void timerCallback() override;
private:
    EC_AIRAudioProcessor& audioProcessor;
    AirLookAndFeel airLNF;
    juce::Slider midAirSlider, highAirSlider, mixSlider, outputSlider;
    juce::ToggleButton powerButton;
    juce::TextButton bypassButton;
    juce::ComboBox presetBox;
    juce::Label brandLabel, titleLabel, subtitleLabel, presetLabel, powerLabel;
    juce::Label midAirLabel, midAirValue, highAirLabel, highAirValue;
    juce::Label mixLabel, mixValue, outputLabel, outputValue, footerLabel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> midAirAttachment, highAirAttachment, mixAttachment, outputAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> powerAttachment, bypassAttachment;
    float inputLevel = 0.0f, outputLevel = 0.0f, phase = 0.0f;
    bool audioActive = true;
    void setupKnob(juce::Slider&, juce::Label&, juce::Label&, const juce::String&);
    void applyPreset(int);
    void drawWaveform(juce::Graphics&, juce::Rectangle<float>);
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EC_AIRAudioProcessorEditor)
};
