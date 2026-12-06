#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "PbFrame.h"

using namespace juce;

AudioProcessorValueTreeState::ParameterLayout VocalLimiterProcessor::createParameters()
{
    AudioProcessorValueTreeState::ParameterLayout layout;

    const auto db = [] (float v, int) { return String (v, 1) + " dB"; };

    layout.add (std::make_unique<pb::Translated<AudioParameterFloat>> (
        ParameterID { "gain", 1 }, "param.gain", NormalisableRange<float> (0.0f, 24.0f, 0.1f), 0.0f,
        AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (db)));

    layout.add (std::make_unique<pb::Translated<AudioParameterFloat>> (
        ParameterID { "ceiling", 1 }, "param.ceiling", NormalisableRange<float> (-12.0f, 0.0f, 0.1f), -1.0f,
        AudioParameterFloatAttributes().withLabel ("dBFS").withStringFromValueFunction (db)));

    NormalisableRange<float> releaseRange (5.0f, 500.0f, 1.0f);
    releaseRange.setSkewForCentre (60.0f);
    layout.add (std::make_unique<pb::Translated<AudioParameterFloat>> (
        ParameterID { "release", 1 }, "param.release", releaseRange, 60.0f,
        AudioParameterFloatAttributes().withLabel ("ms")
                                       .withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v)) + " ms"; })));

    NormalisableRange<float> lookRange (0.1f, 5.0f, 0.1f);
    lookRange.setSkewForCentre (1.0f);
    layout.add (std::make_unique<pb::Translated<AudioParameterFloat>> (
        ParameterID { "lookahead", 1 }, "param.lookahead", lookRange, 1.0f,
        AudioParameterFloatAttributes().withLabel ("ms")
                                       .withStringFromValueFunction ([] (float v, int) { return String (v, 1) + " ms"; })));

    return layout;
}

VocalLimiterProcessor::VocalLimiterProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      params (*this, nullptr, "VocalLimiter", createParameters()),
      hostLanguage (*this)
{
    gainParam      = params.getRawParameterValue ("gain");
    ceilingParam   = params.getRawParameterValue ("ceiling");
    releaseParam   = params.getRawParameterValue ("release");
    lookaheadParam = params.getRawParameterValue ("lookahead");
}

VocalLimiterProcessor::~VocalLimiterProcessor()
{
    cancelPendingUpdate();
}

bool VocalLimiterProcessor::isBusesLayoutSupported (const BusesLayout& layout) const
{
    const auto in = layout.getMainInputChannelSet();
    const auto out = layout.getMainOutputChannelSet();
    return in == out && (in == AudioChannelSet::mono() || in == AudioChannelSet::stereo());
}

void VocalLimiterProcessor::prepareToPlay (double sampleRate, int)
{
    currentSampleRate = sampleRate;
    limiter.setLookaheadMs (lookaheadParam->load());
    limiter.prepare (sampleRate);
    setLatencySamples (limiter.getLatencySamples());
}

void VocalLimiterProcessor::handleAsyncUpdate()
{
    // Lookahead geändert -> Host die neue Latenz mitteilen (vom Message-Thread aus)
    setLatencySamples (limiter.getLatencySamples());
}

void VocalLimiterProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    ScopedNoDenormals noDenormals;

    limiter.setLookaheadMs (lookaheadParam->load());
    if (limiter.getLatencySamples() != getLatencySamples())
        triggerAsyncUpdate();

    LookaheadLimiter::Settings s;
    s.inputGainDb = gainParam->load();
    s.ceilingDb = ceilingParam->load();
    s.releaseMs = releaseParam->load();

    limiter.process (buffer.getArrayOfWritePointers(), jmin (2, buffer.getNumChannels()), buffer.getNumSamples(), s);
}

void VocalLimiterProcessor::getStateInformation (MemoryBlock& destData)
{
    if (presetManager != nullptr)
        presetManager->writeModifiedFlag();   // "*" nach dem Neuladen erhalten
    if (auto xml = params.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void VocalLimiterProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes); xml != nullptr && xml->hasTagName (params.state.getType()))
    {
        params.replaceState (ValueTree::fromXml (*xml));
        presets().stateRestored();
    }
}

//--- Presets / Programme (wie kit/PbPlugin.cpp) ----------------------------------
pb::PresetManager& VocalLimiterProcessor::presets()
{
    if (presetManager == nullptr)
        presetManager = std::make_unique<pb::PresetManager> (params, getFactoryPresets(), String (JucePlugin_Name));
    return *presetManager;
}

int VocalLimiterProcessor::getNumPrograms()
{
    return 1 + (int) presets().getFactoryPresets().size();
}

int VocalLimiterProcessor::getCurrentProgram()
{
    auto& p = presets();
    if (p.currentIsUser())
        return 0;
    const auto& list = p.getFactoryPresets();
    for (size_t i = 0; i < list.size(); ++i)
        if (list[i].name == p.getCurrentName() && list[i].category == p.getCurrentCategory())
            return (int) i + 1;
    return 0;
}

void VocalLimiterProcessor::setCurrentProgram (int index)
{
    // Gleiches Programm nicht neu laden: manche Hosts melden das Programm nach dem Laden eines Projekts
    // noch einmal - das würde verstellte Werte auf das Preset zurücksetzen.
    if (index == getCurrentProgram() && ! presets().currentIsUser())
        return;
    if (index <= 0) presets().loadDefault();
    else            presets().loadFactory (index - 1);
}

const String VocalLimiterProcessor::getProgramName (int index)
{
    if (index <= 0)
        return pb::tr ("Standard");
    const auto& list = presets().getFactoryPresets();
    if (! isPositiveAndBelow (index - 1, (int) list.size()))
        return {};
    const auto& p = list[(size_t) index - 1];
    return pb::programName (p.category, p.name);
}

AudioProcessorEditor* VocalLimiterProcessor::createEditor()
{
    return new pb::frame::Framed<VocalLimiterEditor> (*this, pb::frame::Kind::gold);   // Goldrahmen (Vocal-Reihe)
}

AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new VocalLimiterProcessor();
}
