#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <algorithm>
#include <cmath>

namespace
{
constexpr auto peakReductionId = "peakReduction";
constexpr auto gainId = "gain";
constexpr auto mixId = "mix";
constexpr auto driveId = "drive";
constexpr auto modeId = "mode";
constexpr auto stereoLinkId = "stereoLink";
constexpr auto harmonic2Id = "harmonic2";
constexpr auto harmonic3Id = "harmonic3";
constexpr auto tubeAsymmetryId = "tubeAsymmetry";
constexpr auto analogNoiseId = "analogNoise";
constexpr auto noiseLevelId = "noiseLevel";
constexpr auto oversamplingId = "oversampling";

float dbToGain (float db) noexcept { return std::pow (10.0f, db / 20.0f); }
float levelToDb (float value) noexcept { return value > 1.0e-8f ? 20.0f * std::log10 (value) : -160.0f; }
}

OptoOneAudioProcessor::OptoOneAudioProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                      .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "OPTO_ONE_STATE", createParameterLayout())
{}

juce::AudioProcessorValueTreeState::ParameterLayout OptoOneAudioProcessor::createParameterLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> params;
    params.push_back (std::make_unique<AudioParameterFloat> (ParameterID { peakReductionId, 1 },
        "Peak Reduction", NormalisableRange<float> (0.0f, 100.0f, 0.01f), 35.0f));
    params.push_back (std::make_unique<AudioParameterFloat> (ParameterID { gainId, 1 },
        "Gain", NormalisableRange<float> (0.0f, 100.0f, 0.01f), 50.0f));
    params.push_back (std::make_unique<AudioParameterFloat> (ParameterID { mixId, 1 },
        "Mix", NormalisableRange<float> (0.0f, 100.0f, 0.01f), 100.0f));
    params.push_back (std::make_unique<AudioParameterFloat> (ParameterID { driveId, 1 },
        "Analog Drive", NormalisableRange<float> (0.0f, 100.0f, 0.01f), 20.0f));
    params.push_back (std::make_unique<AudioParameterFloat> (ParameterID { stereoLinkId, 1 },
        "Stereo Link", NormalisableRange<float> (0.0f, 100.0f, 0.01f), 100.0f));
    params.push_back (std::make_unique<AudioParameterFloat> (ParameterID { harmonic2Id, 1 }, "Second Harmonic", NormalisableRange<float> (0.0f, 0.5f, 0.001f), 0.08f));
    params.push_back (std::make_unique<AudioParameterFloat> (ParameterID { harmonic3Id, 1 }, "Third Harmonic", NormalisableRange<float> (0.0f, 0.25f, 0.001f), 0.025f));
    params.push_back (std::make_unique<AudioParameterFloat> (ParameterID { tubeAsymmetryId, 1 }, "Tube Asymmetry", NormalisableRange<float> (0.0f, 0.5f, 0.001f), 0.12f));
    params.push_back (std::make_unique<AudioParameterBool> (ParameterID { analogNoiseId, 1 }, "Analog Noise", false));
    params.push_back (std::make_unique<AudioParameterFloat> (ParameterID { noiseLevelId, 1 }, "Noise Level", NormalisableRange<float> (-120.0f, -60.0f, 0.1f), -90.0f));
    params.push_back (std::make_unique<AudioParameterChoice> (ParameterID { oversamplingId, 1 }, "Oversampling", StringArray { "2x", "4x" }, 0));
    params.push_back (std::make_unique<AudioParameterChoice> (ParameterID { modeId, 1 },
        "Mode", StringArray { "Compress", "Limit" }, 0));
    return { params.begin(), params.end() };
}

void OptoOneAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    inputBuffer.setSize (2, samplesPerBlock, false, false, true);
    dryInputBuffer.setSize (2, samplesPerBlock, false, false, true);
    wetOutputBuffer.setSize (2, samplesPerBlock, false, false, true);
    dryOutputBuffer.setSize (2, samplesPerBlock, false, false, true);

    const auto maximumBlock = static_cast<size_t> (juce::jmax (1, samplesPerBlock));
    wetOversampling2x.initProcessing (maximumBlock);
    dryOversampling2x.initProcessing (maximumBlock);
    wetOversampling4x.initProcessing (maximumBlock);
    dryOversampling4x.initProcessing (maximumBlock);
    wetOversampling2x.reset(); dryOversampling2x.reset();
    wetOversampling4x.reset(); dryOversampling4x.reset();

    const auto latency2x = static_cast<int> (std::round (wetOversampling2x.getLatencyInSamples()));
    const auto latency4x = static_cast<int> (std::round (wetOversampling4x.getLatencyInSamples()));
    const auto maximumLatency = juce::jmax (latency2x, latency4x);
    latencyCompensationSamples2x = maximumLatency - latency2x;
    latencyCompensationSamples4x = maximumLatency - latency4x;
    latencyCompensationBuffer.setSize (4, juce::jmax (1, maximumLatency + 1), false, true, true);
    latencyCompensationBuffer.clear();
    latencyCompensationWriteIndex = 0;
    modeTransitionFadeLength = juce::jmax (1, static_cast<int> (std::round (sampleRate * 0.010)));
    modeTransitionFadeRemaining = 0;
    lastOutputLeft = lastOutputRight = 0.0f;
    previousOversamplingMode4x = parameters.getRawParameterValue (oversamplingId)->load() >= 0.5f;
    setLatencySamples (maximumLatency);

    stereoEngine2x.prepare (sampleRate * 2.0);
    stereoEngine4x.prepare (sampleRate * 4.0);
    output2xLeft.prepare (sampleRate * 2.0, 0x13579bdu);
    output2xRight.prepare (sampleRate * 2.0, 0x2468aceu);
    output4xLeft.prepare (sampleRate * 4.0, 0x13579bdu);
    output4xRight.prepare (sampleRate * 4.0, 0x2468aceu);
    smoothedMeterDb = 0.0f;
    gainReductionMeterDb.store (0.0f, std::memory_order_relaxed);
    inputPeakDb.store (-100.0f, std::memory_order_relaxed);
    outputPeakDb.store (-100.0f, std::memory_order_relaxed);
    inputRmsDb.store (-100.0f, std::memory_order_relaxed);
    outputRmsDb.store (-100.0f, std::memory_order_relaxed);
}

void OptoOneAudioProcessor::releaseResources()
{
    recordingAnalysis.stop();
}

bool OptoOneAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto output = layouts.getMainOutputChannelSet();
    return output == juce::AudioChannelSet::mono() || output == juce::AudioChannelSet::stereo();
}

void OptoOneAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const auto channels = juce::jmin (buffer.getNumChannels(), 2);
    const auto samples = buffer.getNumSamples();
    if (channels == 0 || inputBuffer.getNumSamples() < samples)
    {
        gainReductionMeterDb.store (0.0f, std::memory_order_relaxed);
        return;
    }

    inputBuffer.clear();
    dryInputBuffer.clear();
    for (int channel = 0; channel < channels; ++channel)
    {
        inputBuffer.copyFrom (channel, 0, buffer, channel, 0, samples);
        dryInputBuffer.copyFrom (channel, 0, buffer, channel, 0, samples);
    }
    recordingAnalysis.process (inputBuffer, channels, samples, getSampleRate());

    float inputPeak = 0.0f, inputSquareSum = 0.0f;
    for (int channel = 0; channel < channels; ++channel)
        for (int sample = 0; sample < samples; ++sample)
        {
            const auto value = inputBuffer.getReadPointer (channel)[sample];
            inputPeak = std::max (inputPeak, std::abs (value));
            inputSquareSum += value * value;
        }
    const auto peakReduction = parameters.getRawParameterValue (peakReductionId)->load() / 100.0f;
    const auto gainControl = parameters.getRawParameterValue (gainId)->load() / 100.0f;
    const auto mix = parameters.getRawParameterValue (mixId)->load() / 100.0f;
    const auto drive = parameters.getRawParameterValue (driveId)->load() / 100.0f;
    const auto stereoLink = parameters.getRawParameterValue (stereoLinkId)->load() / 100.0f;
    const auto modeValue = parameters.getRawParameterValue (modeId)->load();
    const auto oversamplingChoice = parameters.getRawParameterValue (oversamplingId)->load();
    const auto use4x = oversamplingChoice >= 0.5f;
    if (use4x != previousOversamplingMode4x)
    {
        if (use4x)
        {
            wetOversampling4x.reset(); dryOversampling4x.reset();
            stereoEngine4x.reset(); output4xLeft.reset(); output4xRight.reset();
        }
        else
        {
            wetOversampling2x.reset(); dryOversampling2x.reset();
            stereoEngine2x.reset(); output2xLeft.reset(); output2xRight.reset();
        }
        previousOversamplingMode4x = use4x;
        modeTransitionFadeRemaining = modeTransitionFadeLength;
    }
    const auto compressorMode = modeValue >= 0.5f ? opto::OptoEnvelope::Mode::limit
                                                   : opto::OptoEnvelope::Mode::compress;
    const auto thresholdDb = -24.0f + peakReduction * 18.0f;
    const auto ratio = 3.0f + peakReduction * 3.0f;
    const auto makeup = dbToGain ((gainControl - 0.5f) * 24.0f);

    opto::TubeOutputStage::Settings outputSettings;
    outputSettings.drive = 1.0f + drive * 3.0f;
    outputSettings.asymmetry = parameters.getRawParameterValue (tubeAsymmetryId)->load();
    outputSettings.secondHarmonic = parameters.getRawParameterValue (harmonic2Id)->load();
    outputSettings.thirdHarmonic = parameters.getRawParameterValue (harmonic3Id)->load();
    outputSettings.noiseEnabled = parameters.getRawParameterValue (analogNoiseId)->load() >= 0.5f;
    outputSettings.noiseDb = parameters.getRawParameterValue (noiseLevelId)->load();

    auto& wetOversampler = use4x ? wetOversampling4x : wetOversampling2x;
    auto& dryOversampler = use4x ? dryOversampling4x : dryOversampling2x;
    auto& detector = use4x ? stereoEngine4x : stereoEngine2x;
    auto& tubeL = use4x ? output4xLeft : output2xLeft;
    auto& tubeR = use4x ? output4xRight : output2xRight;
    const auto factor = use4x ? 4.0 : 2.0;
    auto inputBlock = juce::dsp::AudioBlock<const float> (inputBuffer).getSubBlock (0, static_cast<size_t> (samples));
    auto dryInputBlock = juce::dsp::AudioBlock<const float> (dryInputBuffer).getSubBlock (0, static_cast<size_t> (samples));
    auto wetUp = wetOversampler.processSamplesUp (inputBlock);
    auto dryUp = dryOversampler.processSamplesUp (dryInputBlock);
    auto* wetL = wetUp.getChannelPointer (0);
    auto* wetR = wetUp.getChannelPointer (1);
    const auto upsampledSamples = static_cast<int> (wetUp.getNumSamples());
    const auto internalRate = getSampleRate() * factor;
    const auto meterAttack = std::exp (-1.0f / (0.008f * static_cast<float> (internalRate)));
    const auto meterRelease = std::exp (-1.0f / (0.280f * static_cast<float> (internalRate)));

    for (int sample = 0; sample < upsampledSamples; ++sample)
    {
        const auto inputL = wetL[sample];
        const auto inputR = wetR[sample];
        const auto gr = detector.process (inputL, inputR, stereoLink, thresholdDb, ratio, 6.0f, compressorMode);
        const auto targetMeterDb = std::max (gr.leftDb, gr.rightDb);
        const auto meterCoefficient = targetMeterDb > smoothedMeterDb ? meterAttack : meterRelease;
        smoothedMeterDb = targetMeterDb + meterCoefficient * (smoothedMeterDb - targetMeterDb);

        auto processedL = inputL * dbToGain (-gr.leftDb) * makeup;
        auto processedR = inputR * dbToGain (-gr.rightDb) * makeup;
        wetL[sample] = tubeL.process (processedL, outputSettings);
        wetR[sample] = tubeR.process (processedR, outputSettings);
    }

    auto wetOutputBlock = juce::dsp::AudioBlock<float> (wetOutputBuffer).getSubBlock (0, static_cast<size_t> (samples));
    auto dryOutputBlock = juce::dsp::AudioBlock<float> (dryOutputBuffer).getSubBlock (0, static_cast<size_t> (samples));
    wetOversampler.processSamplesDown (wetOutputBlock);
    dryOversampler.processSamplesDown (dryOutputBlock);

    const auto compensationDelay = use4x ? latencyCompensationSamples4x : latencyCompensationSamples2x;
    const auto compensationSize = latencyCompensationBuffer.getNumSamples();
    auto* delayedWetL = latencyCompensationBuffer.getWritePointer (0);
    auto* delayedWetR = latencyCompensationBuffer.getWritePointer (1);
    auto* delayedDryL = latencyCompensationBuffer.getWritePointer (2);
    auto* delayedDryR = latencyCompensationBuffer.getWritePointer (3);
    auto* destinationL = buffer.getWritePointer (0);
    auto* destinationR = channels > 1 ? buffer.getWritePointer (1) : nullptr;
    const auto* wetLDown = wetOutputBuffer.getReadPointer (0);
    const auto* wetRDown = wetOutputBuffer.getReadPointer (1);
    const auto* dryLDown = dryOutputBuffer.getReadPointer (0);
    const auto* dryRDown = dryOutputBuffer.getReadPointer (1);

    for (int sample = 0; sample < samples; ++sample)
    {
        const auto write = latencyCompensationWriteIndex;
        delayedWetL[write] = wetLDown[sample];
        delayedWetR[write] = wetRDown[sample];
        delayedDryL[write] = dryLDown[sample];
        delayedDryR[write] = dryRDown[sample];
        auto read = write - compensationDelay;
        while (read < 0)
            read += compensationSize;

        const auto wetLeft = compensationDelay > 0 ? delayedWetL[read] : wetLDown[sample];
        const auto dryLeft = compensationDelay > 0 ? delayedDryL[read] : dryLDown[sample];
        auto outputLeft = dryLeft * (1.0f - mix) + wetLeft * mix;
        auto outputRight = 0.0f;
        if (destinationR != nullptr)
        {
            const auto wetRight = compensationDelay > 0 ? delayedWetR[read] : wetRDown[sample];
            const auto dryRight = compensationDelay > 0 ? delayedDryR[read] : dryRDown[sample];
            outputRight = dryRight * (1.0f - mix) + wetRight * mix;
        }

        if (modeTransitionFadeRemaining > 0)
        {
            const auto fade = 1.0f - static_cast<float> (modeTransitionFadeRemaining)
                                      / static_cast<float> (modeTransitionFadeLength);
            outputLeft = lastOutputLeft + fade * (outputLeft - lastOutputLeft);
            outputRight = lastOutputRight + fade * (outputRight - lastOutputRight);
            --modeTransitionFadeRemaining;
        }
        destinationL[sample] = outputLeft;
        if (destinationR != nullptr)
            destinationR[sample] = outputRight;
        lastOutputLeft = outputLeft;
        lastOutputRight = outputRight;
        latencyCompensationWriteIndex = (write + 1) % compensationSize;
    }

    float outputPeak = 0.0f, outputSquareSum = 0.0f;
    for (int channel = 0; channel < channels; ++channel)
        for (int sample = 0; sample < samples; ++sample)
        {
            const auto value = buffer.getReadPointer (channel)[sample];
            outputPeak = std::max (outputPeak, std::abs (value));
            outputSquareSum += value * value;
        }
    const auto sampleCount = static_cast<float> (juce::jmax (1, channels * samples));
    inputPeakDb.store (levelToDb (inputPeak), std::memory_order_relaxed);
    outputPeakDb.store (levelToDb (outputPeak), std::memory_order_relaxed);
    inputRmsDb.store (levelToDb (std::sqrt (inputSquareSum / sampleCount)), std::memory_order_relaxed);
    outputRmsDb.store (levelToDb (std::sqrt (outputSquareSum / sampleCount)), std::memory_order_relaxed);
    gainReductionMeterDb.store (smoothedMeterDb, std::memory_order_relaxed);
}

juce::AudioProcessorEditor* OptoOneAudioProcessor::createEditor()
{
    return new OptoOneAudioProcessorEditor (*this);
}

void OptoOneAudioProcessor::getStateInformation (juce::MemoryBlock& destination)
{
    auto state = parameters.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destination);
}

void OptoOneAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml != nullptr && xml->hasTagName (parameters.state.getType()))
        parameters.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new OptoOneAudioProcessor();
}
