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

float dbToGain (float db) noexcept { return std::pow (10.0f, db / 20.0f); }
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
    params.push_back (std::make_unique<AudioParameterChoice> (ParameterID { modeId, 1 },
        "Mode", StringArray { "Compress", "Limit" }, 0));
    return { params.begin(), params.end() };
}

void OptoOneAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    dryBuffer.setSize (getTotalNumOutputChannels(), samplesPerBlock, false, false, true);
    stereoEngine.prepare (sampleRate);
    outputStageLeft.prepare (sampleRate, 0x13579bdu);
    outputStageRight.prepare (sampleRate, 0x2468aceu);
    smoothedMeterDb = 0.0f;
    gainReductionMeterDb.store (0.0f, std::memory_order_relaxed);
}

void OptoOneAudioProcessor::releaseResources()
{}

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
    if (channels == 0 || dryBuffer.getNumChannels() < channels || dryBuffer.getNumSamples() < samples)
    {
        gainReductionMeterDb.store (0.0f, std::memory_order_relaxed);
        return;
    }

    for (int channel = 0; channel < channels; ++channel)
        dryBuffer.copyFrom (channel, 0, buffer, channel, 0, samples);

    const auto peakReduction = parameters.getRawParameterValue (peakReductionId)->load() / 100.0f;
    const auto gainControl = parameters.getRawParameterValue (gainId)->load() / 100.0f;
    const auto mix = parameters.getRawParameterValue (mixId)->load() / 100.0f;
    const auto drive = parameters.getRawParameterValue (driveId)->load() / 100.0f;
    const auto stereoLink = parameters.getRawParameterValue (stereoLinkId)->load() / 100.0f;
    const auto modeValue = parameters.getRawParameterValue (modeId)->load();
    const auto compressorMode = modeValue >= 0.5f ? opto::OptoEnvelope::Mode::limit
                                                   : opto::OptoEnvelope::Mode::compress;
    const auto thresholdDb = -24.0f + peakReduction * 18.0f;
    const auto ratio = 3.0f + peakReduction * 3.0f;
    const auto makeup = dbToGain ((gainControl - 0.5f) * 24.0f);
    const auto driveAmount = 1.0f + drive * 3.0f;
    opto::TubeOutputStage::Settings outputSettings;
    outputSettings.drive = driveAmount;
    outputSettings.asymmetry = parameters.getRawParameterValue (tubeAsymmetryId)->load();
    outputSettings.secondHarmonic = parameters.getRawParameterValue (harmonic2Id)->load();
    outputSettings.thirdHarmonic = parameters.getRawParameterValue (harmonic3Id)->load();
    outputSettings.noiseEnabled = parameters.getRawParameterValue (analogNoiseId)->load() >= 0.5f;
    outputSettings.noiseDb = parameters.getRawParameterValue (noiseLevelId)->load();
    const auto sampleRate = std::max (1.0, getSampleRate());
    const auto meterAttack = std::exp (-1.0f / (0.008f * static_cast<float> (sampleRate)));
    const auto meterRelease = std::exp (-1.0f / (0.280f * static_cast<float> (sampleRate)));

    auto* left = buffer.getWritePointer (0);
    auto* right = channels > 1 ? buffer.getWritePointer (1) : nullptr;
    const auto* dryLeft = dryBuffer.getReadPointer (0);
    const auto* dryRight = channels > 1 ? dryBuffer.getReadPointer (1) : nullptr;

    for (int sample = 0; sample < samples; ++sample)
    {
        const auto inputL = left[sample];
        const auto inputR = right != nullptr ? right[sample] : 0.0f;
        const auto gr = stereoEngine.process (inputL, inputR, stereoLink, thresholdDb, ratio, 6.0f, compressorMode);
        const auto targetMeterDb = std::max (gr.leftDb, gr.rightDb);
        const auto meterCoefficient = targetMeterDb > smoothedMeterDb ? meterAttack : meterRelease;
        smoothedMeterDb = targetMeterDb + meterCoefficient * (smoothedMeterDb - targetMeterDb);

        auto processedL = inputL * dbToGain (-gr.leftDb) * makeup;
        processedL = outputStageLeft.process (processedL, outputSettings);
        left[sample] = dryLeft[sample] * (1.0f - mix) + processedL * mix;

        if (right != nullptr)
        {
            auto processedR = inputR * dbToGain (-gr.rightDb) * makeup;
            processedR = outputStageRight.process (processedR, outputSettings);
            right[sample] = dryRight[sample] * (1.0f - mix) + processedR * mix;
        }
    }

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
