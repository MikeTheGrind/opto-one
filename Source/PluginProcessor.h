#pragma once

#include <JuceHeader.h>
#include "DSP/StereoOptoEngine.h"
#include "DSP/AnalogOutputStage.h"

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

private:
    juce::AudioBuffer<float> dryBuffer;
    opto::StereoOptoEngine stereoEngine;
    opto::TubeOutputStage outputStageLeft, outputStageRight;
    std::atomic<float> gainReductionMeterDb { 0.0f };
    float smoothedMeterDb = 0.0f;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OptoOneAudioProcessor)
};
