#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"

class GainReductionMeter final : public juce::Component, private juce::Timer
{
public:
    explicit GainReductionMeter (OptoOneAudioProcessor&);
    void paint (juce::Graphics&) override;

private:
    void timerCallback() override { repaint(); }
    OptoOneAudioProcessor& processor;
};

class OptoOneAudioProcessorEditor final : public juce::AudioProcessorEditor
{
public:
    explicit OptoOneAudioProcessorEditor (OptoOneAudioProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboAttachment = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

    void configureKnob (juce::Slider&, juce::Label&, const juce::String&);

    OptoOneAudioProcessor& processor;
    GainReductionMeter meter;
    juce::Slider peakReduction, gain, mix, drive, stereoLink;
    juce::ComboBox mode, oversampling;
    juce::Label title, subtitle, peakLabel, gainLabel, mixLabel, driveLabel, linkLabel, modeLabel, oversamplingLabel;
    std::unique_ptr<SliderAttachment> peakAttachment, gainAttachment, mixAttachment, driveAttachment, linkAttachment;
    std::unique_ptr<ComboAttachment> modeAttachment, oversamplingAttachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OptoOneAudioProcessorEditor)
};
