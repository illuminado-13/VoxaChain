#include "VoxaChainEditor.h"

VoxaChainAudioProcessorEditor::VoxaChainAudioProcessorEditor(VoxaChainAudioProcessor& p)
    : AudioProcessorEditor(&p),
      processor(p),
      flowBar([this](int tab) { selectTab(tab); }),
      tunePanel(p.getAPVTS(), p.getEngine().getTuner()),
      harmonyPanel(p.getAPVTS()),
      preampPanel(p.getAPVTS()),
      eqPanel(p.getAPVTS(), p.getEngine().getEq()),
      dynPanel(p.getAPVTS(), &p.getEngine().getDyn()),
      spacePanel(p.getAPVTS(), &p.getEngine().getSpace()),
      flavorPanel(p.getAPVTS(), p.getPresetManager()),
      inKnob(p.getAPVTS(), voxachain::core::id::inGain, "IN", voxachain::ui::Palette::accentBlue, " dB"),
      outKnob(p.getAPVTS(), voxachain::core::id::outGain, "OUT", voxachain::ui::Palette::accentCyan, " dB")
{
    setLookAndFeel(&lnf);

    // Resizable 70% to 160% of 1180x720 flagship studio console layout
    setResizable(true, true);
    setResizeLimits(826, 504, 1888, 1152);
    setSize(1180, 720);

    brandLabel.setText("VOXACHAIN", juce::dontSendNotification);
    brandLabel.setFont(juce::FontOptions(17.5f, juce::Font::bold));
    brandLabel.setColour(juce::Label::textColourId, voxachain::ui::Palette::accentCyan);
    addAndMakeVisible(brandLabel);

    versionBadge.setText("PRO 2.0", juce::dontSendNotification);
    versionBadge.setFont(juce::FontOptions(9.0f, juce::Font::bold));
    versionBadge.setColour(juce::Label::textColourId, voxachain::ui::Palette::accentAmber);
    addAndMakeVisible(versionBadge);

    refreshPresetMenu();
    presetBox.onChange = [this]
    {
        const int idx = presetBox.getSelectedId() - 1;
        if (idx >= 0)
            processor.setCurrentProgram(idx);
    };
    addAndMakeVisible(presetBox);

    prevPresetBtn.onClick = [this]
    {
        const int total = processor.getNumPrograms();
        if (total <= 0) return;
        const int next = (processor.getCurrentProgram() - 1 + total) % total;
        processor.setCurrentProgram(next);
        presetBox.setSelectedId(next + 1, juce::dontSendNotification);
    };
    nextPresetBtn.onClick = [this]
    {
        const int total = processor.getNumPrograms();
        if (total <= 0) return;
        const int next = (processor.getCurrentProgram() + 1) % total;
        processor.setCurrentProgram(next);
        presetBox.setSelectedId(next + 1, juce::dontSendNotification);
    };
    addAndMakeVisible(prevPresetBtn);
    addAndMakeVisible(nextPresetBtn);

    savePresetBtn.onClick = [this]
    {
        auto* w = new juce::AlertWindow("Save Vocal Preset", "Enter a name for your preset (saved in USER):", juce::MessageBoxIconType::NoIcon);
        w->addTextEditor("name", "My Vocal Chain");
        w->addButton("Save", 1);
        w->addButton("Cancel", 0);
        w->enterModalState(true, juce::ModalCallbackFunction::create([this, w](int res)
        {
            if (res == 1 && processor.getPresetManager().saveUserVocalPreset(w->getTextEditorContents("name"), processor.getAPVTS()))
                refreshPresetMenu();
        }), true);
    };
    addAndMakeVisible(savePresetBtn);

    abBtn.onClick = [this]
    {
        processor.toggleAB();
        abBtn.setButtonText(processor.isStateB() ? "B (A/B)" : "A (A/B)");
    };
    addAndMakeVisible(abBtn);

    lowLatBtn.setClickingTogglesState(true);
    lowLatBtn.setColour(juce::TextButton::buttonOnColourId, voxachain::ui::Palette::accentAmber);
    addAndMakeVisible(lowLatBtn);
    lowLatAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        processor.getAPVTS(), voxachain::core::id::lowLat, lowLatBtn);

    bypassBtn.setClickingTogglesState(true);
    bypassBtn.setColour(juce::TextButton::buttonOnColourId, voxachain::ui::Palette::accentCoral);
    addAndMakeVisible(bypassBtn);
    bypassAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        processor.getAPVTS(), voxachain::core::id::bypass, bypassBtn);

    limBtn.setClickingTogglesState(true);
    limBtn.setColour(juce::TextButton::buttonOnColourId, voxachain::ui::Palette::accentCyan);
    addAndMakeVisible(limBtn);
    limAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        processor.getAPVTS(), voxachain::core::id::softLim, limBtn);

    static constexpr const char* kTabNames[6] = {
        "OVERVIEW", "TUNE + GRAPH", "VOX EQ + FFT", "PREAMP + DYN", "SPACE", "MULTI-FX"
    };
    for (int i = 0; i < 6; ++i)
    {
        auto& b = tabButtons[static_cast<size_t>(i)];
        b.setButtonText(kTabNames[i]);
        b.setClickingTogglesState(false);
        b.onClick = [this, i] { selectTab(i); };
        addAndMakeVisible(b);
    }

    addAndMakeVisible(flowBar);

    statusLabel.setFont(juce::FontOptions(10.0f));
    statusLabel.setColour(juce::Label::textColourId, voxachain::ui::Palette::textMuted);
    statusLabel.setJustificationType(juce::Justification::centredLeft);
    addAndMakeVisible(statusLabel);

    addAndMakeVisible(tunePanel);
    addAndMakeVisible(harmonyPanel);
    addAndMakeVisible(preampPanel);
    addAndMakeVisible(eqPanel);
    addAndMakeVisible(dynPanel);
    addAndMakeVisible(spacePanel);
    addAndMakeVisible(flavorPanel);

    addAndMakeVisible(inKnob);
    addAndMakeVisible(outKnob);
    addAndMakeVisible(inMeter);
    addAndMakeVisible(grMeter);
    addAndMakeVisible(outMeter);

    selectTab(0);
    startTimerHz(30);
}

VoxaChainAudioProcessorEditor::~VoxaChainAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel(nullptr);
}

void VoxaChainAudioProcessorEditor::refreshPresetMenu()
{
    presetBox.clear(juce::dontSendNotification);
    const auto& list = processor.getPresetManager().getVocalPresets();
    for (int i = 0; i < static_cast<int>(list.size()); ++i)
    {
        const auto& p = list[static_cast<size_t>(i)];
        presetBox.addItem("[" + p.category + "] " + p.name
            + (p.genre.isNotEmpty() ? "  (" + p.genre + ")" : ""), i + 1);
    }
    presetBox.setSelectedId(processor.getCurrentProgram() + 1, juce::dontSendNotification);
}

void VoxaChainAudioProcessorEditor::selectTab(int tabIdx)
{
    activeTab = tabIdx;
    for (int i = 0; i < 6; ++i)
        tabButtons[static_cast<size_t>(i)].setToggleState(i == tabIdx, juce::dontSendNotification);

    const bool showAll = (tabIdx == 0);
    tunePanel.setVisible(showAll || tabIdx == 1);
    harmonyPanel.setVisible(showAll || tabIdx == 1);
    eqPanel.setVisible(showAll || tabIdx == 2);
    preampPanel.setVisible(showAll || tabIdx == 3);
    dynPanel.setVisible(showAll || tabIdx == 3);
    spacePanel.setVisible(showAll || tabIdx == 4);
    flavorPanel.setVisible(showAll || tabIdx == 5);
    resized();
}

void VoxaChainAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(voxachain::ui::Palette::bgDark);

    // Top console bar
    auto header = getLocalBounds().removeFromTop(52).toFloat();
    juce::ColourGradient hdrGrad(voxachain::ui::Palette::bgCard, 0.0f, 0.0f,
                                 voxachain::ui::Palette::bgPanel, 0.0f, 52.0f, false);
    g.setGradientFill(hdrGrad);
    g.fillRect(header);
    g.setColour(voxachain::ui::Palette::border);
    g.drawHorizontalLine(52, 0.0f, static_cast<float>(getWidth()));

    // Tab + signal-flow bar
    auto subBar = getLocalBounds().withTrimmedTop(52).removeFromTop(62).toFloat();
    g.setColour(voxachain::ui::Palette::bgPanel.darker(0.15f));
    g.fillRect(subBar);
    g.setColour(voxachain::ui::Palette::border);
    g.drawHorizontalLine(114, 0.0f, static_cast<float>(getWidth()));

    // Footer status strip
    auto footer = getLocalBounds().removeFromBottom(22).toFloat();
    g.setColour(voxachain::ui::Palette::bgPanel);
    g.fillRect(footer);
    g.setColour(voxachain::ui::Palette::border);
    g.drawHorizontalLine(getHeight() - 22, 0.0f, static_cast<float>(getWidth()));
}

void VoxaChainAudioProcessorEditor::resized()
{
    auto b = getLocalBounds();

    // Top bar (52 px)
    auto top = b.removeFromTop(52).reduced(14, 11);
    brandLabel.setBounds(top.removeFromLeft(116));
    versionBadge.setBounds(top.removeFromLeft(54).withTrimmedTop(5));
    top.removeFromLeft(6);
    prevPresetBtn.setBounds(top.removeFromLeft(28));
    top.removeFromLeft(4);
    presetBox.setBounds(top.removeFromLeft(std::max(180, getWidth() - 690)));
    top.removeFromLeft(4);
    nextPresetBtn.setBounds(top.removeFromLeft(28));
    top.removeFromLeft(6);
    savePresetBtn.setBounds(top.removeFromLeft(56));

    bypassBtn.setBounds(top.removeFromRight(72));
    top.removeFromRight(6);
    lowLatBtn.setBounds(top.removeFromRight(80));
    top.removeFromRight(6);
    abBtn.setBounds(top.removeFromRight(68));

    // Module tabs (34 px) + Signal flow strip (28 px)
    auto tabs = b.removeFromTop(34).reduced(14, 4);
    const int tabW = std::min(150, (tabs.getWidth() - 30) / 6);
    for (int i = 0; i < 6; ++i)
    {
        tabButtons[static_cast<size_t>(i)].setBounds(tabs.removeFromLeft(tabW));
        tabs.removeFromLeft(6);
    }

    flowBar.setBounds(b.removeFromTop(28).reduced(14, 3));

    // Footer (22 px)
    statusLabel.setBounds(b.removeFromBottom(22).reduced(14, 2));

    // Right Master Meter Strip (102 px)
    auto meters = b.removeFromRight(102).reduced(8, 10);
    inKnob.setBounds(meters.removeFromTop(84));
    meters.removeFromTop(6);
    limBtn.setBounds(meters.removeFromBottom(24));
    meters.removeFromBottom(6);
    outKnob.setBounds(meters.removeFromBottom(84));
    meters.removeFromBottom(6);
    const int mw = meters.getWidth() / 3;
    inMeter.setBounds(meters.removeFromLeft(mw));
    grMeter.setBounds(meters.removeFromLeft(mw));
    outMeter.setBounds(meters);

    // Main Workspace
    auto main = b.reduced(10);
    const int gap = 8;

    if (activeTab == 0)
    {
        auto row1 = main.removeFromTop((main.getHeight() - gap) / 2);
        main.removeFromTop(gap);
        auto row2 = main;

        const int c1 = (row1.getWidth() - gap * 2) / 3;
        tunePanel.setBounds(row1.removeFromLeft(c1));
        row1.removeFromLeft(gap);
        eqPanel.setBounds(row1.removeFromLeft(c1));
        row1.removeFromLeft(gap);
        dynPanel.setBounds(row1);

        const int c2 = (row2.getWidth() - gap * 2) / 3;
        auto preHarmCol = row2.removeFromLeft(c2);
        preampPanel.setBounds(preHarmCol.removeFromTop((preHarmCol.getHeight() - gap) / 2));
        preHarmCol.removeFromTop(gap);
        harmonyPanel.setBounds(preHarmCol);

        row2.removeFromLeft(gap);
        spacePanel.setBounds(row2.removeFromLeft(c2));
        row2.removeFromLeft(gap);
        flavorPanel.setBounds(row2);
    }
    else if (activeTab == 1)
    {
        harmonyPanel.setBounds(main.removeFromRight(std::max(270, main.getWidth() / 3)));
        main.removeFromRight(gap);
        tunePanel.setBounds(main);
    }
    else if (activeTab == 2)
    {
        eqPanel.setBounds(main);
    }
    else if (activeTab == 3)
    {
        preampPanel.setBounds(main.removeFromTop(main.getHeight() * 40 / 100));
        main.removeFromTop(gap);
        dynPanel.setBounds(main);
    }
    else if (activeTab == 4)
    {
        spacePanel.setBounds(main);
    }
    else if (activeTab == 5)
    {
        flavorPanel.setBounds(main);
    }
}

void VoxaChainAudioProcessorEditor::timerCallback()
{
    auto& eng = processor.getEngine();
    const bool clipped = eng.consumeClipFlag();
    inMeter.setLevelDb(eng.getInPeakDb(), eng.getInRmsDb(), false);
    grMeter.setLevelDb(eng.getGainReductionDb());
    outMeter.setLevelDb(eng.getOutPeakDb(), eng.getOutRmsDb(), clipped);

    tunePanel.updateTelemetry();
    dynPanel.updateTelemetry();
    spacePanel.updateTelemetry();

    const auto p = voxachain::core::readChainParams(processor.getAPVTS());
    flowBar.setModuleStates({
        p.tune.enabled, p.harmony.enabled, p.preamp.enabled, p.eq.enabled,
        p.dyn.enabled, p.air.enabled, p.flavor.enabled, p.space.enabled
    }, activeTab);

    const double sr = std::max(8000.0, eng.getSampleRate());
    const int lat = eng.getLatencySamples(p);
    const double latMs = 1000.0 * static_cast<double>(lat) / sr;
    const juce::String osTxt = (p.lowLatency || p.tune.lowLatency) ? "LOW LAT (1x OS)"
        : (p.preamp.oversamplingMode == 2 ? "4x OS" : (p.preamp.oversamplingMode == 1 ? "2x OS" : "1x OS"));
    statusLabel.setText(
        "Engine: Native C++20 / Signalsmith Stretch  |  " + osTxt
        + "  |  Latency: " + juce::String(latMs, 1) + " ms (" + juce::String(lat) + " smp)"
        + "  |  " + juce::String(sr / 1000.0, 1) + " kHz"
        + "  |  138 Presets (88 Vocal + 50 Multi-FX)",
        juce::dontSendNotification);
}
