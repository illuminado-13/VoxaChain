#include "VoxaChainProcessor.h"
#include "VoxaChainEditor.h"

VoxaChainAudioProcessor::VoxaChainAudioProcessor()
    : AudioProcessor(BusesProperties()
          .withInput("Input", juce::AudioChannelSet::stereo(), true)
          .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "VOXACHAIN_STATE", voxachain::core::createParameterLayout(voxachain::core::SuiteModuleKind::FullChain))
{
    // Open directly on our flagship chain ("Voxa Pro Lead")
    presetManager.applyVocalPreset(apvts, 0);
    presetManager.setCurrentPresetIndex(0);
    stateA = apvts.copyState();
    stateB = apvts.copyState();
}

void VoxaChainAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    const int maxBlock = std::max(64, samplesPerBlock);
    engine.prepare(sampleRate, maxBlock);
    scratchL.assign(static_cast<size_t>(maxBlock), 0.0f);
    scratchR.assign(static_cast<size_t>(maxBlock), 0.0f);

    const auto params = voxachain::core::readChainParams(apvts, lastBpm);
    const int lat = engine.getLatencySamples(params);
    setLatencySamples(lat);
    lastReportedLatency = lat;
}

void VoxaChainAudioProcessor::releaseResources()
{
    engine.reset();
}

bool VoxaChainAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto outSet = layouts.getMainOutputChannelSet();
    if (outSet != juce::AudioChannelSet::mono() && outSet != juce::AudioChannelSet::stereo())
        return false;
    return layouts.getMainInputChannelSet() == outSet
        || layouts.getMainInputChannelSet() == juce::AudioChannelSet::mono();
}

void VoxaChainAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    const int numIn = getTotalNumInputChannels();
    const int numOut = getTotalNumOutputChannels();

    for (int ch = numIn; ch < numOut; ++ch)
        buffer.clear(ch, 0, numSamples);

    if (numSamples <= 0 || numIn <= 0)
        return;

    // Fetch host BPM when available
    if (auto* ph = getPlayHead())
    {
        if (auto pos = ph->getPosition())
        {
            if (auto bpm = pos->getBpm())
                lastBpm = *bpm;
        }
    }

    const auto params = voxachain::core::readChainParams(apvts, lastBpm);
    const int desiredLat = engine.getLatencySamples(params);
    if (desiredLat != lastReportedLatency)
    {
        setLatencySamples(desiredLat);
        lastReportedLatency = desiredLat;
    }

    if (static_cast<int>(scratchL.size()) < numSamples)
        return;

    const float* inL = buffer.getReadPointer(0);
    const float* inR = numIn > 1 ? buffer.getReadPointer(1) : inL;
    for (int i = 0; i < numSamples; ++i)
    {
        scratchL[static_cast<size_t>(i)] = inL[i];
        scratchR[static_cast<size_t>(i)] = inR[i];
    }

    engine.processBlock(scratchL.data(), scratchR.data(), numSamples, params);

    float* outL = buffer.getWritePointer(0);
    for (int i = 0; i < numSamples; ++i)
        outL[i] = scratchL[static_cast<size_t>(i)];
    if (numOut > 1)
    {
        float* outR = buffer.getWritePointer(1);
        for (int i = 0; i < numSamples; ++i)
            outR[i] = scratchR[static_cast<size_t>(i)];
    }
}

juce::AudioProcessorEditor* VoxaChainAudioProcessor::createEditor()
{
    return new VoxaChainAudioProcessorEditor(*this);
}

int VoxaChainAudioProcessor::getNumPrograms()
{
    return static_cast<int>(presetManager.getVocalPresets().size());
}

int VoxaChainAudioProcessor::getCurrentProgram()
{
    return presetManager.getCurrentPresetIndex();
}

void VoxaChainAudioProcessor::setCurrentProgram(int index)
{
    presetManager.setCurrentPresetIndex(index);
    presetManager.applyVocalPreset(apvts, index);
}

const juce::String VoxaChainAudioProcessor::getProgramName(int index)
{
    const auto& list = presetManager.getVocalPresets();
    if (index >= 0 && index < static_cast<int>(list.size()))
        return list[static_cast<size_t>(index)].name;
    return "Voxa Pro Lead";
}

void VoxaChainAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    if (auto xml = state.createXml())
        copyXmlToBinary(*xml, destData);
}

void VoxaChainAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary(data, sizeInBytes))
    {
        if (xml->hasTagName(apvts.state.getType()))
            apvts.replaceState(juce::ValueTree::fromXml(*xml));
    }
}

void VoxaChainAudioProcessor::toggleAB()
{
    if (!usingStateB)
    {
        stateA = apvts.copyState();
        apvts.replaceState(stateB.createCopy());
        usingStateB = true;
    }
    else
    {
        stateB = apvts.copyState();
        apvts.replaceState(stateA.createCopy());
        usingStateB = false;
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new VoxaChainAudioProcessor();
}
