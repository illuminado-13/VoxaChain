#pragma once

#include "Core/Parameters.h"
#include "Core/PresetManager.h"
#include "DSP/VocalChainEngine.h"
#include <juce_audio_processors/juce_audio_processors.h>

class VoxaChainAudioProcessor : public juce::AudioProcessor
{
public:
    VoxaChainAudioProcessor();
    ~VoxaChainAudioProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "VoxaChain"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 2.5; }

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState& getAPVTS() noexcept { return apvts; }
    voxachain::dsp::VocalChainEngine& getEngine() noexcept { return engine; }
    voxachain::core::PresetManager& getPresetManager() noexcept { return presetManager; }

    // A/B state comparison
    void toggleAB();
    bool isStateB() const noexcept { return usingStateB; }

private:
    juce::AudioProcessorValueTreeState apvts;
    voxachain::dsp::VocalChainEngine engine;
    voxachain::core::PresetManager presetManager;

    std::vector<float> scratchL, scratchR;
    int lastReportedLatency = -1;
    double lastBpm = 120.0;

    bool usingStateB = false;
    juce::ValueTree stateA, stateB;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(VoxaChainAudioProcessor)
};
