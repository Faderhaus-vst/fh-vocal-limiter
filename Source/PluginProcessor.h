#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PbPresets.h"
#include "PbI18nParams.h"
#include "LookaheadLimiter.h"

class VocalLimiterProcessor : public juce::AudioProcessor,
                              private juce::AsyncUpdater
{
public:
    VocalLimiterProcessor();
    ~VocalLimiterProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override                     { return true; }

    const juce::String getName() const override         { return JucePlugin_Name; }
    bool acceptsMidi() const override                   { return false; }
    bool producesMidi() const override                  { return false; }
    bool isMidiEffect() const override                  { return false; }
    double getTailLengthSeconds() const override        { return 0.0; }

    // Programme = Standard + Werks-Presets (für den Preset-Browser des Hosts), wie im FH Kit
    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState params;

    /** Presets laden/speichern (Message-Thread). Werks-Presets in Presets.cpp. */
    pb::PresetManager& presets();
    static std::vector<pb::Preset> getFactoryPresets();

    LookaheadLimiter& getLimiter() noexcept            { return limiter; }
    double getProcessingSampleRate() const noexcept     { return currentSampleRate; }

private:
    void handleAsyncUpdate() override;
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameters();

    LookaheadLimiter limiter;
    double currentSampleRate = 0.0;
    std::atomic<float>* gainParam = nullptr;
    std::atomic<float>* ceilingParam = nullptr;
    std::atomic<float>* releaseParam = nullptr;
    std::atomic<float>* lookaheadParam = nullptr;

    std::unique_ptr<pb::PresetManager> presetManager;
    pb::HostLanguageUpdate hostLanguage;   // nach params: neue Namen an den Host nach einem Sprachwechsel

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VocalLimiterProcessor)
};
