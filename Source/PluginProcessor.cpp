#include "PluginProcessor.h"

namespace
{
constexpr auto peakReductionId = "peakReduction";
constexpr auto gainId = "gain";
constexpr auto mixId = "mix";
constexpr auto driveId = "drive";
constexpr auto modeId = "mode";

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
    params.push_back (std::make_unique<AudioParameterChoice> (ParameterID { modeId, 1 },
        "Mode", StringArray { "Compress", "Limit" }, 0));
    return { params.begin(), params.end() };
}

void OptoOneAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    dryBuffer.setSize (getTotalNumOutputChannels(), samplesPerBlock);
    for (auto& detector : envelope)
        detector.prepare (sampleRate);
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
    if (dryBuffer.getNumChannels() < channels || dryBuffer.getNumSamples() < samples)
        return;

    dryBuffer.makeCopyOf (buffer, true);
    const auto peakReduction = parameters.getRawParameterValue (peakReductionId)->load() / 100.0f;
    const auto gainControl = parameters.getRawParameterValue (gainId)->load() / 100.0f;
    const auto mix = parameters.getRawParameterValue (mixId)->load() / 100.0f;
    const auto drive = parameters.getRawParameterValue (driveId)->load() / 100.0f;
    const auto mode = parameters.getRawParameterValue (modeId)->load();
    const auto thresholdDb = -24.0f + peakReduction * 18.0f;
    const auto ratio = 3.0f + peakReduction * 3.0f;
    const auto makeupDb = (gainControl - 0.5f) * 24.0f;
    const auto makeup = dbToGain (makeupDb);

    for (int channel = 0; channel < channels; ++channel)
    {
        auto* wet = buffer.getWritePointer (channel);
        const auto* dry = dryBuffer.getReadPointer (channel);
        const auto compressorMode = mode >= 0.5f ? opto::OptoEnvelope::Mode::limit
                                                 : opto::OptoEnvelope::Mode::compress;
        for (int sample = 0; sample < samples; ++sample)
        {
            const auto input = wet[sample];
            const auto reductionDb = envelope[channel].process (std::abs (input), thresholdDb, ratio, 6.0f, compressorMode);
            auto processed = input * dbToGain (-reductionDb) * makeup;
            const auto driveAmount = 1.0f + drive * 3.0f;
            processed = std::tanh (processed * driveAmount) / std::tanh (driveAmount);
            wet[sample] = dry[sample] * (1.0f - mix) + processed * mix;
        }
    }
}

juce::AudioProcessorEditor* OptoOneAudioProcessor::createEditor()
{
    return new juce::GenericAudioProcessorEditor (*this);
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
