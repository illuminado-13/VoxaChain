#include "Core/Parameters.h"
#include "Core/PresetManager.h"
#include "DSP/VocalChainEngine.h"
#include "UI/LookAndFeel.h"
#include "UI/ModuleViews.h"
#include <juce_audio_processors/juce_audio_processors.h>

#ifndef VOXA_MODULE_KIND
#define VOXA_MODULE_KIND 1
#endif

#ifndef VOXA_PRODUCT_NAME
#define VOXA_PRODUCT_NAME "VoxaModule"
#endif

static constexpr voxachain::core::SuiteModuleKind kModuleKind =
    static_cast<voxachain::core::SuiteModuleKind>(VOXA_MODULE_KIND);

class VoxaModuleProcessor : public juce::AudioProcessor
{
public:
    VoxaModuleProcessor()
        : AudioProcessor(BusesProperties()
              .withInput("Input", juce::AudioChannelSet::stereo(), true)
              .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
          apvts(*this, nullptr, "VOXA_MODULE_STATE", voxachain::core::createParameterLayout(kModuleKind))
    {
        // Enable the specific module by default in standalone mode
        auto setOn = [&](const char* pid, bool val)
        {
            if (auto* p = apvts.getParameter(pid))
                p->setValueNotifyingHost(val ? 1.0f : 0.0f);
        };
        setOn(voxachain::core::id::tuneOn,    kModuleKind == voxachain::core::SuiteModuleKind::Tune);
        setOn(voxachain::core::id::harmOn,    kModuleKind == voxachain::core::SuiteModuleKind::Harmony);
        setOn(voxachain::core::id::eqOn,      kModuleKind == voxachain::core::SuiteModuleKind::Eq);
        setOn(voxachain::core::id::airOn,     kModuleKind == voxachain::core::SuiteModuleKind::Eq);
        setOn(voxachain::core::id::dynOn,     kModuleKind == voxachain::core::SuiteModuleKind::Dyn);
        setOn(voxachain::core::id::preOn,     kModuleKind == voxachain::core::SuiteModuleKind::Dyn);
        setOn(voxachain::core::id::spaceOn,   kModuleKind == voxachain::core::SuiteModuleKind::Space);
        setOn(voxachain::core::id::fxOn,      kModuleKind == voxachain::core::SuiteModuleKind::Flavor);
    }

    void prepareToPlay(double sampleRate, int samplesPerBlock) override
    {
        const int sz = std::max(64, samplesPerBlock);
        engine.prepare(sampleRate, sz);
        scratchL.assign(static_cast<size_t>(sz), 0.0f);
        scratchR.assign(static_cast<size_t>(sz), 0.0f);
        const auto p = voxachain::core::readChainParams(apvts, lastBpm);
        setLatencySamples(engine.getLatencySamples(p));
    }

    void releaseResources() override { engine.reset(); }

    bool isBusesLayoutSupported(const BusesLayout& layouts) const override
    {
        const auto outSet = layouts.getMainOutputChannelSet();
        if (outSet != juce::AudioChannelSet::mono() && outSet != juce::AudioChannelSet::stereo())
            return false;
        return layouts.getMainInputChannelSet() == outSet || layouts.getMainInputChannelSet() == juce::AudioChannelSet::mono();
    }

    void processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) override
    {
        juce::ScopedNoDenormals noDenormals;
        const int numSamples = buffer.getNumSamples();
        const int numIn = getTotalNumInputChannels();
        const int numOut = getTotalNumOutputChannels();
        for (int ch = numIn; ch < numOut; ++ch)
            buffer.clear(ch, 0, numSamples);
        if (numSamples <= 0 || numIn <= 0 || static_cast<int>(scratchL.size()) < numSamples)
            return;

        if (auto* ph = getPlayHead())
            if (auto pos = ph->getPosition())
                if (auto bpm = pos->getBpm())
                    lastBpm = *bpm;

        auto params = voxachain::core::readChainParams(apvts, lastBpm);
        // Strictly restrict engine to the standalone plugin's module(s)
        params.tune.enabled    = params.tune.enabled    && (kModuleKind == voxachain::core::SuiteModuleKind::Tune);
        params.harmony.enabled = params.harmony.enabled && (kModuleKind == voxachain::core::SuiteModuleKind::Harmony);
        params.preamp.enabled  = params.preamp.enabled  && (kModuleKind == voxachain::core::SuiteModuleKind::Dyn);
        params.dyn.enabled     = params.dyn.enabled     && (kModuleKind == voxachain::core::SuiteModuleKind::Dyn);
        params.eq.enabled      = params.eq.enabled      && (kModuleKind == voxachain::core::SuiteModuleKind::Eq);
        params.air.enabled     = params.air.enabled     && (kModuleKind == voxachain::core::SuiteModuleKind::Eq);
        params.space.enabled   = params.space.enabled   && (kModuleKind == voxachain::core::SuiteModuleKind::Space);
        params.flavor.enabled  = params.flavor.enabled  && (kModuleKind == voxachain::core::SuiteModuleKind::Flavor);

        const int lat = engine.getLatencySamples(params);
        if (lat != lastLat) { setLatencySamples(lat); lastLat = lat; }

        const float* inL = buffer.getReadPointer(0);
        const float* inR = numIn > 1 ? buffer.getReadPointer(1) : inL;
        for (int i = 0; i < numSamples; ++i)
        {
            scratchL[static_cast<size_t>(i)] = inL[i];
            scratchR[static_cast<size_t>(i)] = inR[i];
        }
        engine.processBlock(scratchL.data(), scratchR.data(), numSamples, params);
        float* outL = buffer.getWritePointer(0);
        for (int i = 0; i < numSamples; ++i) outL[i] = scratchL[static_cast<size_t>(i)];
        if (numOut > 1)
        {
            float* outR = buffer.getWritePointer(1);
            for (int i = 0; i < numSamples; ++i) outR[i] = scratchR[static_cast<size_t>(i)];
        }
    }

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return VOXA_PRODUCT_NAME; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return kModuleKind == voxachain::core::SuiteModuleKind::Space ? 2.5 : 0.2; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return "Default"; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override
    {
        if (auto xml = apvts.copyState().createXml())
            copyXmlToBinary(*xml, destData);
    }
    void setStateInformation(const void* data, int sizeInBytes) override
    {
        if (auto xml = getXmlFromBinary(data, sizeInBytes))
            if (xml->hasTagName(apvts.state.getType()))
                apvts.replaceState(juce::ValueTree::fromXml(*xml));
    }

    juce::AudioProcessorValueTreeState apvts;
    voxachain::dsp::VocalChainEngine engine;
    voxachain::core::PresetManager presetManager;

private:
    std::vector<float> scratchL, scratchR;
    double lastBpm = 120.0;
    int lastLat = -1;
};

class VoxaModuleEditor : public juce::AudioProcessorEditor,
                         public juce::DragAndDropContainer
{
public:
    explicit VoxaModuleEditor(VoxaModuleProcessor& p)
        : AudioProcessorEditor(&p), processor(p)
    {
        setLookAndFeel(&lnf);
        setResizable(true, true);
        setResizeLimits(520, 320, 1280, 820);
        setSize(760, 440);

        title.setText(VOXA_PRODUCT_NAME, juce::dontSendNotification);
        title.setFont(juce::FontOptions(16.0f, juce::Font::bold));
        title.setColour(juce::Label::textColourId, voxachain::ui::Palette::accentCyan);
        addAndMakeVisible(title);

        switch (kModuleKind)
        {
            case voxachain::core::SuiteModuleKind::Tune:
                content = std::make_unique<voxachain::ui::TunePanel>(p.apvts, p.engine.getTuner());
                break;
            case voxachain::core::SuiteModuleKind::Harmony:
                content = std::make_unique<voxachain::ui::HarmonyPanel>(p.apvts);
                break;
            case voxachain::core::SuiteModuleKind::Eq:
                content = std::make_unique<voxachain::ui::EqPanel>(p.apvts, p.engine.getEq());
                break;
            case voxachain::core::SuiteModuleKind::Dyn:
                content = std::make_unique<voxachain::ui::DynPanel>(p.apvts);
                break;
            case voxachain::core::SuiteModuleKind::Space:
                content = std::make_unique<voxachain::ui::SpacePanel>(p.apvts);
                break;
            case voxachain::core::SuiteModuleKind::Flavor:
            default:
                content = std::make_unique<voxachain::ui::FlavorPanel>(p.apvts, p.presetManager);
                break;
        }
        addAndMakeVisible(*content);
    }

    ~VoxaModuleEditor() override { setLookAndFeel(nullptr); }

    void paint(juce::Graphics& g) override
    {
        g.fillAll(voxachain::ui::Palette::bgDark);
    }

    void resized() override
    {
        auto b = getLocalBounds().reduced(12);
        title.setBounds(b.removeFromTop(30));
        b.removeFromTop(6);
        if (content) content->setBounds(b);
    }

private:
    VoxaModuleProcessor& processor;
    voxachain::ui::VoxaLookAndFeel lnf;
    juce::Label title;
    std::unique_ptr<juce::Component> content;
};

juce::AudioProcessorEditor* VoxaModuleProcessor::createEditor()
{
    return new VoxaModuleEditor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new VoxaModuleProcessor();
}
