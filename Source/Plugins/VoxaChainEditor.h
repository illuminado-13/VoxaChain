#pragma once

#include "UI/LookAndFeel.h"
#include "UI/ModuleViews.h"
#include "VoxaChainProcessor.h"
#include <juce_audio_processors/juce_audio_processors.h>

class VoxaChainAudioProcessorEditor : public juce::AudioProcessorEditor,
                                      public juce::DragAndDropContainer,
                                      private juce::Timer
{
public:
    explicit VoxaChainAudioProcessorEditor(VoxaChainAudioProcessor&);
    ~VoxaChainAudioProcessorEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void refreshPresetMenu();
    void selectTab(int tabIdx);

    VoxaChainAudioProcessor& processor;
    voxachain::ui::VoxaLookAndFeel lnf;

    // Top bar
    juce::Label brandLabel;
    juce::Label versionBadge;
    juce::ComboBox presetBox;
    juce::TextButton prevPresetBtn { "<" }, nextPresetBtn { ">" };
    juce::TextButton savePresetBtn { "SAVE" };
    juce::TextButton abBtn { "A (A/B)" };
    juce::TextButton lowLatBtn { "LOW LAT" };
    juce::TextButton bypassBtn { "BYPASS" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> lowLatAtt, bypassAtt;

    // Signal flow & tabs
    voxachain::ui::SignalFlowBar flowBar;
    std::array<juce::TextButton, 6> tabButtons;
    int activeTab = 0;

    // Footer status readout
    juce::Label statusLabel;

    // Views
    voxachain::ui::TunePanel tunePanel;
    voxachain::ui::HarmonyPanel harmonyPanel;
    voxachain::ui::PreampAirPanel preampPanel;
    voxachain::ui::EqPanel eqPanel;
    voxachain::ui::DynPanel dynPanel;
    voxachain::ui::SpacePanel spacePanel;
    voxachain::ui::FlavorPanel flavorPanel;

    // Right meter strip
    voxachain::ui::LabeledKnob inKnob, outKnob;
    voxachain::ui::LevelMeter inMeter { "IN" }, grMeter { "GR", true }, outMeter { "OUT" };
    juce::TextButton limBtn { "LIMIT" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> limAtt;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(VoxaChainAudioProcessorEditor)
};
