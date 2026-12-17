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

class SmartAssistPanel final : public juce::Component, private juce::Timer
{
public:
    explicit SmartAssistPanel (OptoOneAudioProcessor&);
    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;
    OptoOneAudioProcessor& processor;
    juce::String headline { "Oczekiwanie na sygnał audio..." };
    juce::String detail { "Odtwórz materiał, aby otrzymać wskazówki dotyczące miksu." };
    juce::Colour statusColour;
    int candidateRule = -1;
    int stableTicks = 0;
};

class RecordingAnalysisPanel final : public juce::Component, private juce::Timer
{
public:
    explicit RecordingAnalysisPanel (OptoOneAudioProcessor&);
    void resized() override;
    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;
    void applyRecommendations();
    void togglePreview();
    void setParameters (float peak, float gain, float drive, float link);
    OptoOneAudioProcessor& processor;
    juce::TextButton analyseButton { "Rozpocznij analizę" };
    juce::TextButton applyButton { "Zastosuj propozycje" };
    juce::TextButton previewButton { "Podgląd A/B" };
    juce::Label titleLabel, metricsLabel, recommendationLabel, hintLabel;
    juce::String recommendationText { "Odtwórz nagranie i rozpocznij analizę, aby otrzymać propozycje." };
    juce::String metricsText { "Brak zebranych danych" };
    float suggestedPeak = 35.0f, suggestedGain = 50.0f, suggestedDrive = 20.0f, suggestedLink = 100.0f;
    bool recommendationsReady = false;
    bool previewing = false;
    float savedPeak = 35.0f, savedGain = 50.0f, savedDrive = 20.0f, savedLink = 100.0f;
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
    SmartAssistPanel smartAssist;\n    RecordingAnalysisPanel analysisPanel;\n    juce::ComboBox presetBox;\n    juce::TextButton savePresetButton { "Zapisz preset" };\n    void applyPreset (int presetId);
    juce::Slider peakReduction, gain, mix, drive, stereoLink;
    juce::ComboBox mode, oversampling;
    juce::Label title, subtitle, peakLabel, gainLabel, mixLabel, driveLabel, linkLabel, modeLabel, oversamplingLabel;
    std::unique_ptr<SliderAttachment> peakAttachment, gainAttachment, mixAttachment, driveAttachment, linkAttachment;
    std::unique_ptr<ComboAttachment> modeAttachment, oversamplingAttachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OptoOneAudioProcessorEditor)
};
