#pragma once

#include <JuceHeader.h>
#include "DSP/StereoOptoEngine.h"
#include "DSP/AnalogOutputStage.h"
#include "DSP/RecordingAnalysis.h"

#include <atomic>

class OptoOneAudioProcessor final : public juce::AudioProcessor
{
public:
    OptoOneAudioProcessor();
    ~OptoOneAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 1.5; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;
    bool isBusesLayoutSupported (const BusesLayout&) const override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    juce::AudioProcessorValueTreeState parameters;
    float getGainReductionMeterDb() const noexcept { return gainReductionMeterDb.load (std::memory_order_relaxed); }
    float getInputPeakDb() const noexcept { return inputPeakDb.load (std::memory_order_relaxed); }
    float getOutputPeakDb() const noexcept { return outputPeakDb.load (std::memory_order_relaxed); }
    float getInputRmsDb() const noexcept { return inputRmsDb.load (std::memory_order_relaxed); }
    float getOutputRmsDb() const noexcept { return outputRmsDb.load (std::memory_order_relaxed); }
    void startRecordingAnalysis() noexcept { recordingAnalysis.start(); }
    void stopRecordingAnalysis() noexcept { recordingAnalysis.stop(); }
    opto::RecordingAnalysis::Snapshot getRecordingAnalysis() const noexcept { return recordingAnalysis.getSnapshot(); }

private:
    juce::AudioBuffer<float> inputBuffer, dryInputBuffer, wetOutputBuffer, dryOutputBuffer;
    juce::dsp::Oversampling<float> wetOversampling2x { 2, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true };
    juce::dsp::Oversampling<float> dryOversampling2x { 2, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true };
    juce::dsp::Oversampling<float> wetOversampling4x { 2, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true };
    juce::dsp::Oversampling<float> dryOversampling4x { 2, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true };
    opto::StereoOptoEngine stereoEngine2x, stereoEngine4x;
    opto::TubeOutputStage output2xLeft, output2xRight, output4xLeft, output4xRight;
    juce::AudioBuffer<float> latencyCompensationBuffer;
    int latencyCompensationWriteIndex = 0;
    int latencyCompensationSamples2x = 0;
    int latencyCompensationSamples4x = 0;
    bool previousOversamplingMode4x = false;
    int modeTransitionFadeRemaining = 0;
    int modeTransitionFadeLength = 441;
    float lastOutputLeft = 0.0f, lastOutputRight = 0.0f;
    std::atomic<float> gainReductionMeterDb { 0.0f };
    std::atomic<float> inputPeakDb { -100.0f }, outputPeakDb { -100.0f };
    std::atomic<float> inputRmsDb { -100.0f }, outputRmsDb { -100.0f };
    opto::RecordingAnalysis recordingAnalysis;
    float smoothedMeterDb = 0.0f;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OptoOneAudioProcessor)
};
