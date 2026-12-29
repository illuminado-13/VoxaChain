#pragma once

#include "Controls.h"
#include "Core/Parameters.h"
#include "Core/PresetManager.h"
#include "MultiFxRackView.h"
#include "PitchGraphView.h"
#include "SpectrumEqView.h"

namespace voxachain::ui
{

// 1) TUNE + GRAPH MODE Panel (with Reset Offsets + live pitch confidence bar)
class TunePanel : public juce::Component
{
public:
    TunePanel(juce::AudioProcessorValueTreeState& state, dsp::PitchTunerModule& tunerRef)
        : apvts(state), tuner(tunerRef), graphView(state, tunerRef)
    {
        onBtn.setClickingTogglesState(true);
        onBtn.setColour(juce::TextButton::buttonOnColourId, Palette::accentCyan);
        addAndMakeVisible(onBtn);
        onAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts, core::id::tuneOn, onBtn);

        graphBtn.setClickingTogglesState(true);
        graphBtn.setColour(juce::TextButton::buttonOnColourId, Palette::accentAmber);
        addAndMakeVisible(graphBtn);
        graphAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts, core::id::graphMode, graphBtn);

        resetNotesBtn.onClick = [this]
        {
            for (int pc = 0; pc < 12; ++pc)
            {
                if (auto* p = apvts.getParameter(core::id::tuneNoteOff(pc)))
                    p->setValueNotifyingHost(p->convertTo0to1(0.0f));
                if (auto* a = apvts.getParameter(core::id::tuneNoteAct(pc)))
                    a->setValueNotifyingHost(1.0f);
            }
        };
        addAndMakeVisible(resetNotesBtn);

        modeBox.addItemList({ "LEAD", "DUBS" }, 1);
        addAndMakeVisible(modeBox);
        modeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts, core::id::tuneMode, modeBox);

        voiceBox.addItemList({ "AUTO", "SOPRANO", "ALTO/TENOR", "LOW MALE" }, 1);
        addAndMakeVisible(voiceBox);
        voiceAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts, core::id::voiceType, voiceBox);

        keyBox.addItemList({ "C","C#","D","D#","E","F","F#","G","G#","A","A#","B" }, 1);
        addAndMakeVisible(keyBox);
        keyAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts, core::id::keyRoot, keyBox);

        scaleBox.addItemList({ "Chromatic","Major","Minor","Harm Minor","Mel Minor","Min Pent","Maj Pent","Dorian","Phrygian" }, 1);
        addAndMakeVisible(scaleBox);
        scaleAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts, core::id::scaleType, scaleBox);

        kRetune   = std::make_unique<LabeledKnob>(apvts, core::id::retune, "RETUNE", Palette::accentCyan);
        kHumanize = std::make_unique<LabeledKnob>(apvts, core::id::humanize, "HUMANIZE", Palette::accentBlue);
        kFlex     = std::make_unique<LabeledKnob>(apvts, core::id::flex, "FLEX", Palette::accentViolet);
        kVibrato  = std::make_unique<LabeledKnob>(apvts, core::id::vibrato, "VIBRATO", Palette::accentAmber);
        kFormant  = std::make_unique<LabeledKnob>(apvts, core::id::tuneFormant, "FORMANT", Palette::accentCoral, " st");
        kMix      = std::make_unique<LabeledKnob>(apvts, core::id::tuneMix, "MIX", Palette::accentCyan);

        for (auto* k : { kRetune.get(), kHumanize.get(), kFlex.get(), kVibrato.get(), kFormant.get(), kMix.get() })
            addAndMakeVisible(*k);

        addAndMakeVisible(confBar);
        addAndMakeVisible(graphView);
    }

    void updateTelemetry()
    {
        const float c = tuner.isVoiced() ? tuner.getConfidence() * 100.0f : 0.0f;
        confBar.setValue(c, juce::String(juce::roundToInt(c)) + "%");
    }

    void paint(juce::Graphics& g) override
    {
        drawCard(g, getLocalBounds(), "TUNE & GRAPH MODE", Palette::accentCyan, onBtn.getToggleState());
    }

    void resized() override
    {
        auto b = getLocalBounds().reduced(12).withTrimmedTop(24);
        auto top = b.removeFromTop(24);
        onBtn.setBounds(top.removeFromLeft(54));
        top.removeFromLeft(5);
        modeBox.setBounds(top.removeFromLeft(66));
        top.removeFromLeft(5);
        voiceBox.setBounds(top.removeFromLeft(90));
        top.removeFromLeft(5);
        keyBox.setBounds(top.removeFromLeft(50));
        top.removeFromLeft(5);
        scaleBox.setBounds(top.removeFromLeft(92));
        resetNotesBtn.setBounds(top.removeFromRight(52));
        top.removeFromRight(4);
        graphBtn.setBounds(top.removeFromRight(88));

        b.removeFromTop(6);
        auto knobRow = b.removeFromBottom(88);
        const int kw = knobRow.getWidth() / 6;
        for (auto* k : { kRetune.get(), kHumanize.get(), kFlex.get(), kVibrato.get(), kFormant.get(), kMix.get() })
            k->setBounds(knobRow.removeFromLeft(kw));

        b.removeFromBottom(4);
        confBar.setBounds(b.removeFromBottom(16));
        b.removeFromBottom(4);
        graphView.setBounds(b);
    }

private:
    juce::AudioProcessorValueTreeState& apvts;
    dsp::PitchTunerModule& tuner;
    juce::TextButton onBtn { "ON" }, graphBtn { "GRAPH" }, resetNotesBtn { "CLR" };
    juce::ComboBox modeBox, voiceBox, keyBox, scaleBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> onAtt, graphAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> modeAtt, voiceAtt, keyAtt, scaleAtt;
    std::unique_ptr<LabeledKnob> kRetune, kHumanize, kFlex, kVibrato, kFormant, kMix;
    HorizontalMeterBar confBar { "LOCK", 100.0f, Palette::accentCyan };
    PitchGraphView graphView;
};

// 2) HARMONY Panel
class HarmonyPanel : public juce::Component
{
public:
    explicit HarmonyPanel(juce::AudioProcessorValueTreeState& apvts)
    {
        onBtn.setClickingTogglesState(true);
        onBtn.setColour(juce::TextButton::buttonOnColourId, Palette::accentViolet);
        addAndMakeVisible(onBtn);
        onAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts, core::id::harmOn, onBtn);

        intervalBox.addItemList({ "3rd Up", "3rd Down", "5th Up", "Octave Down", "Octave Up", "Choir 3+5" }, 1);
        addAndMakeVisible(intervalBox);
        intAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts, core::id::harmInterval, intervalBox);

        kMix = std::make_unique<LabeledKnob>(apvts, core::id::harmMix, "MIX", Palette::accentViolet);
        kWidth = std::make_unique<LabeledKnob>(apvts, core::id::harmWidth, "WIDTH", Palette::accentBlue);
        kFormant = std::make_unique<LabeledKnob>(apvts, core::id::harmFormant, "FORMANT", Palette::accentCoral, " st");
        addAndMakeVisible(*kMix);
        addAndMakeVisible(*kWidth);
        addAndMakeVisible(*kFormant);
    }

    void paint(juce::Graphics& g) override
    {
        drawCard(g, getLocalBounds(), "AUTO HARMONY", Palette::accentViolet, onBtn.getToggleState());
    }

    void resized() override
    {
        auto b = getLocalBounds().reduced(12).withTrimmedTop(24);
        auto top = b.removeFromTop(24);
        onBtn.setBounds(top.removeFromLeft(54));
        top.removeFromLeft(8);
        intervalBox.setBounds(top.removeFromLeft(124));
        b.removeFromTop(8);
        const int kw = b.getWidth() / 3;
        kMix->setBounds(b.removeFromLeft(kw));
        kWidth->setBounds(b.removeFromLeft(kw));
        kFormant->setBounds(b);
    }

private:
    juce::TextButton onBtn { "ON" };
    juce::ComboBox intervalBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> onAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> intAtt;
    std::unique_ptr<LabeledKnob> kMix, kWidth, kFormant;
};

// 3) PREAMP + AIR Panel (with 1x / 2x HQ / 4x Ultra Oversampling selector!)
class PreampAirPanel : public juce::Component
{
public:
    explicit PreampAirPanel(juce::AudioProcessorValueTreeState& apvts)
    {
        preOn.setClickingTogglesState(true);
        preOn.setColour(juce::TextButton::buttonOnColourId, Palette::accentAmber);
        addAndMakeVisible(preOn);
        preOnAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts, core::id::preOn, preOn);

        modelBox.addItemList({ "Tube 610", "Iron 73", "Punch 512", "Air 250", "FET 76", "Opto 737" }, 1);
        addAndMakeVisible(modelBox);
        modelAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts, core::id::preModel, modelBox);

        osBox.addItemList({ "1x", "2x HQ", "4x" }, 1);
        addAndMakeVisible(osBox);
        osAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts, core::id::preOS, osBox);

        airOn.setClickingTogglesState(true);
        airOn.setColour(juce::TextButton::buttonOnColourId, Palette::accentCyan);
        addAndMakeVisible(airOn);
        airOnAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts, core::id::airOn, airOn);

        airFreqBox.addItemList({ "2.5k", "5k", "10k", "20k", "40k" }, 1);
        addAndMakeVisible(airFreqBox);
        airFreqAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts, core::id::airFreq, airFreqBox);

        kDrive  = std::make_unique<LabeledKnob>(apvts, core::id::preDrive, "DRIVE", Palette::accentAmber);
        kBody   = std::make_unique<LabeledKnob>(apvts, core::id::preBody, "BODY", Palette::accentCoral);
        kBright = std::make_unique<LabeledKnob>(apvts, core::id::preBright, "BRIGHT", Palette::accentCyan);
        kOut    = std::make_unique<LabeledKnob>(apvts, core::id::preOut, "OUT", Palette::accentBlue, " dB");
        kAir    = std::make_unique<LabeledKnob>(apvts, core::id::airAmt, "AIR", Palette::accentCyan);
        for (auto* k : { kDrive.get(), kBody.get(), kBright.get(), kOut.get(), kAir.get() })
            addAndMakeVisible(*k);
    }

    void paint(juce::Graphics& g) override
    {
        drawCard(g, getLocalBounds(), "PREAMP (OS) & AIR", Palette::accentAmber, preOn.getToggleState() || airOn.getToggleState());
    }

    void resized() override
    {
        auto b = getLocalBounds().reduced(12).withTrimmedTop(24);
        auto top = b.removeFromTop(24);
        preOn.setBounds(top.removeFromLeft(50));
        top.removeFromLeft(4);
        modelBox.setBounds(top.removeFromLeft(94));
        top.removeFromLeft(4);
        osBox.setBounds(top.removeFromLeft(66));

        airFreqBox.setBounds(top.removeFromRight(60));
        top.removeFromRight(4);
        airOn.setBounds(top.removeFromRight(52));

        b.removeFromTop(8);
        const int kw = b.getWidth() / 5;
        for (auto* k : { kDrive.get(), kBody.get(), kBright.get(), kOut.get(), kAir.get() })
            k->setBounds(b.removeFromLeft(kw));
    }

private:
    juce::TextButton preOn { "ON" }, airOn { "AIR" };
    juce::ComboBox modelBox, osBox, airFreqBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> preOnAtt, airOnAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> modelAtt, osAtt, airFreqAtt;
    std::unique_ptr<LabeledKnob> kDrive, kBody, kBright, kOut, kAir;
};

// 4) VOX EQ + GRAPHIC EQ SPECTRUM Panel
class EqPanel : public juce::Component
{
public:
    EqPanel(juce::AudioProcessorValueTreeState& apvts, dsp::VoxEQModule& eq)
        : spectrum(apvts, eq)
    {
        onBtn.setClickingTogglesState(true);
        onBtn.setColour(juce::TextButton::buttonOnColourId, Palette::accentCyan);
        addAndMakeVisible(onBtn);
        onAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts, core::id::eqOn, onBtn);

        kLoCut = std::make_unique<LabeledKnob>(apvts, core::id::eqLowCut, "LOW CUT", Palette::accentBlue, " Hz");
        kSub   = std::make_unique<LabeledKnob>(apvts, core::id::eqSub, "SUB", Palette::accentCyan, " dB");
        k40    = std::make_unique<LabeledKnob>(apvts, core::id::eq40, "40", Palette::accentCyan, " dB");
        k160   = std::make_unique<LabeledKnob>(apvts, core::id::eq160, "160", Palette::accentCyan, " dB");
        k650   = std::make_unique<LabeledKnob>(apvts, core::id::eq650, "650", Palette::accentAmber, " dB");
        k2k5   = std::make_unique<LabeledKnob>(apvts, core::id::eq2k5, "2.5K", Palette::accentAmber, " dB");
        kHiCut = std::make_unique<LabeledKnob>(apvts, core::id::eqHiCut, "HI CUT", Palette::accentBlue, " Hz");
        kTrim  = std::make_unique<LabeledKnob>(apvts, core::id::eqTrim, "TRIM", Palette::accentViolet, " dB");

        for (auto* k : { kLoCut.get(), kSub.get(), k40.get(), k160.get(), k650.get(), k2k5.get(), kHiCut.get(), kTrim.get() })
            addAndMakeVisible(*k);
        addAndMakeVisible(spectrum);
    }

    void paint(juce::Graphics& g) override
    {
        drawCard(g, getLocalBounds(), "VOX EQ & LIVE SPECTRUM", Palette::accentCyan, onBtn.getToggleState());
    }

    void resized() override
    {
        auto b = getLocalBounds().reduced(12).withTrimmedTop(24);
        onBtn.setBounds(b.removeFromTop(24).removeFromLeft(54));
        b.removeFromTop(6);
        auto knobRow = b.removeFromBottom(88);
        const int kw = knobRow.getWidth() / 8;
        for (auto* k : { kLoCut.get(), kSub.get(), k40.get(), k160.get(), k650.get(), k2k5.get(), kHiCut.get(), kTrim.get() })
            k->setBounds(knobRow.removeFromLeft(kw));
        b.removeFromBottom(6);
        spectrum.setBounds(b);
    }

private:
    juce::TextButton onBtn { "ON" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> onAtt;
    std::unique_ptr<LabeledKnob> kLoCut, kSub, k40, k160, k650, k2k5, kHiCut, kTrim;
    SpectrumEqView spectrum;
};

// 5) DYNAMICS Panel (3 Characters + 2x Tape + Color + De-Esser meter + Gate)
class DynPanel : public juce::Component
{
public:
    explicit DynPanel(juce::AudioProcessorValueTreeState& apvts, dsp::DynModule* dynRef = nullptr)
        : dyn(dynRef)
    {
        onBtn.setClickingTogglesState(true);
        onBtn.setColour(juce::TextButton::buttonOnColourId, Palette::accentCoral);
        addAndMakeVisible(onBtn);
        onAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts, core::id::dynOn, onBtn);

        charBox.addItemList({ "Z-Curve", "Punch", "Clean" }, 1);
        addAndMakeVisible(charBox);
        charAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts, core::id::dynChar, charBox);

        kComp    = std::make_unique<LabeledKnob>(apvts, core::id::dynComp, "COMP", Palette::accentAmber);
        kAtt     = std::make_unique<LabeledKnob>(apvts, core::id::dynAtt, "ATTACK", Palette::accentBlue, " ms");
        kRel     = std::make_unique<LabeledKnob>(apvts, core::id::dynRel, "RELEASE", Palette::accentBlue, " ms");
        kMakeup  = std::make_unique<LabeledKnob>(apvts, core::id::dynMakeup, "MAKEUP", Palette::accentCyan, " dB");
        kTape    = std::make_unique<LabeledKnob>(apvts, core::id::dynTape, "TAPE 2x", Palette::accentCoral);
        kColor   = std::make_unique<LabeledKnob>(apvts, core::id::dynColor, "COLOR", Palette::accentViolet);
        kDeEss   = std::make_unique<LabeledKnob>(apvts, core::id::deEssAmt, "DE-ESS", Palette::accentAmber);
        kDeFreq  = std::make_unique<LabeledKnob>(apvts, core::id::deEssFreq, "SIB HZ", Palette::accentAmber, " Hz");
        kGateAmt = std::make_unique<LabeledKnob>(apvts, core::id::gateAmt, "GATE", Palette::accentBlue);
        kGateThr = std::make_unique<LabeledKnob>(apvts, core::id::gateThresh, "THR", Palette::accentBlue, " dB");

        for (auto* k : { kComp.get(), kAtt.get(), kRel.get(), kMakeup.get(), kTape.get(),
                         kColor.get(), kDeEss.get(), kDeFreq.get(), kGateAmt.get(), kGateThr.get() })
            addAndMakeVisible(*k);

        addAndMakeVisible(deEssMeter);
    }

    void updateTelemetry()
    {
        if (!dyn) return;
        const float de = dyn->getDeEssReductionDb();
        deEssMeter.setValue(de, "-" + juce::String(de, 1) + " dB");
    }

    void paint(juce::Graphics& g) override
    {
        drawCard(g, getLocalBounds(), "DYNAMICS, TAPE & DE-ESSER", Palette::accentCoral, onBtn.getToggleState());
    }

    void resized() override
    {
        auto b = getLocalBounds().reduced(12).withTrimmedTop(24);
        auto top = b.removeFromTop(24);
        onBtn.setBounds(top.removeFromLeft(54));
        top.removeFromLeft(8);
        charBox.setBounds(top.removeFromLeft(105));
        top.removeFromLeft(8);
        deEssMeter.setBounds(top);
        b.removeFromTop(8);

        auto row1 = b.removeFromTop(b.getHeight() / 2);
        const int w1 = row1.getWidth() / 5;
        for (auto* k : { kComp.get(), kAtt.get(), kRel.get(), kMakeup.get(), kTape.get() })
            k->setBounds(row1.removeFromLeft(w1));

        const int w2 = b.getWidth() / 5;
        for (auto* k : { kColor.get(), kDeEss.get(), kDeFreq.get(), kGateAmt.get(), kGateThr.get() })
            k->setBounds(b.removeFromLeft(w2));
    }

private:
    dsp::DynModule* dyn = nullptr;
    juce::TextButton onBtn { "ON" };
    juce::ComboBox charBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> onAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> charAtt;
    std::unique_ptr<LabeledKnob> kComp, kAtt, kRel, kMakeup, kTape, kColor, kDeEss, kDeFreq, kGateAmt, kGateThr;
    HorizontalMeterBar deEssMeter { "DE-ESS", 12.0f, Palette::accentAmber };
};

// 6) SPACE Panel (Modulated Reverb + Analog Tape Delay + Live Smart Ducking bar)
class SpacePanel : public juce::Component
{
public:
    explicit SpacePanel(juce::AudioProcessorValueTreeState& apvts, dsp::SpaceModule* spaceRef = nullptr)
        : space(spaceRef)
    {
        onBtn.setClickingTogglesState(true);
        onBtn.setColour(juce::TextButton::buttonOnColourId, Palette::accentBlue);
        addAndMakeVisible(onBtn);
        onAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts, core::id::spaceOn, onBtn);

        ppBtn.setClickingTogglesState(true);
        ppBtn.setColour(juce::TextButton::buttonOnColourId, Palette::accentBlue);
        addAndMakeVisible(ppBtn);
        ppAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts, core::id::delPingPong, ppBtn);

        wetBtn.setClickingTogglesState(true);
        wetBtn.setColour(juce::TextButton::buttonOnColourId, Palette::accentViolet);
        addAndMakeVisible(wetBtn);
        wetAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts, core::id::wetOnly, wetBtn);

        revBox.addItemList({ "Hall", "Plate", "Room", "Chamber" }, 1);
        addAndMakeVisible(revBox);
        revAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts, core::id::revType, revBox);

        syncBox.addItemList({ "1/16", "1/8T", "1/8", "1/8D", "1/4T", "1/4", "1/4D", "1/2", "1/1" }, 1);
        addAndMakeVisible(syncBox);
        syncAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts, core::id::delSync, syncBox);

        kRevMix = std::make_unique<LabeledKnob>(apvts, core::id::revMix, "REV MIX", Palette::accentViolet);
        kDecay  = std::make_unique<LabeledKnob>(apvts, core::id::revDecay, "DECAY", Palette::accentViolet);
        kPreDel = std::make_unique<LabeledKnob>(apvts, core::id::revPreDelay, "PREDELAY", Palette::accentViolet, " ms");
        kDamp   = std::make_unique<LabeledKnob>(apvts, core::id::revDamp, "DAMP", Palette::accentViolet);
        kDelMix = std::make_unique<LabeledKnob>(apvts, core::id::delMix, "DEL MIX", Palette::accentBlue);
        kFb     = std::make_unique<LabeledKnob>(apvts, core::id::delFb, "FEEDBACK", Palette::accentBlue);
        kDuck   = std::make_unique<LabeledKnob>(apvts, core::id::duckAmt, "DUCK", Palette::accentCyan);
        kLoCut  = std::make_unique<LabeledKnob>(apvts, core::id::revLowCut, "REV HP", Palette::accentBlue, " Hz");

        for (auto* k : { kRevMix.get(), kDecay.get(), kPreDel.get(), kDamp.get(), kDelMix.get(), kFb.get(), kDuck.get(), kLoCut.get() })
            addAndMakeVisible(*k);

        addAndMakeVisible(duckMeter);
    }

    void updateTelemetry()
    {
        if (!space) return;
        const float d = space->getDuckAmountDb();
        duckMeter.setValue(d, "-" + juce::String(d, 1) + " dB");
    }

    void paint(juce::Graphics& g) override
    {
        drawCard(g, getLocalBounds(), "SPACE: REVERB, DELAY & DUCK", Palette::accentBlue, onBtn.getToggleState());
    }

    void resized() override
    {
        auto b = getLocalBounds().reduced(12).withTrimmedTop(24);
        auto top = b.removeFromTop(24);
        onBtn.setBounds(top.removeFromLeft(52));
        top.removeFromLeft(5);
        revBox.setBounds(top.removeFromLeft(88));
        top.removeFromLeft(5);
        syncBox.setBounds(top.removeFromLeft(66));
        top.removeFromLeft(5);
        ppBtn.setBounds(top.removeFromLeft(88));
        wetBtn.setBounds(top.removeFromRight(80));

        b.removeFromTop(6);
        duckMeter.setBounds(b.removeFromBottom(16));
        b.removeFromBottom(4);

        auto row1 = b.removeFromTop(b.getHeight() / 2);
        const int w1 = row1.getWidth() / 4;
        for (auto* k : { kRevMix.get(), kDecay.get(), kPreDel.get(), kDamp.get() })
            k->setBounds(row1.removeFromLeft(w1));

        const int w2 = b.getWidth() / 4;
        for (auto* k : { kDelMix.get(), kFb.get(), kDuck.get(), kLoCut.get() })
            k->setBounds(b.removeFromLeft(w2));
    }

private:
    dsp::SpaceModule* space = nullptr;
    juce::TextButton onBtn { "ON" }, ppBtn { "PING-PONG" }, wetBtn { "WET ONLY" };
    juce::ComboBox revBox, syncBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> onAtt, ppAtt, wetAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> revAtt, syncAtt;
    std::unique_ptr<LabeledKnob> kRevMix, kDecay, kPreDel, kDamp, kDelMix, kFb, kDuck, kLoCut;
    HorizontalMeterBar duckMeter { "DUCK", 16.0f, Palette::accentCyan };
};

// 7) FLAVOR / MULTI-FX Panel
class FlavorPanel : public juce::Component
{
public:
    FlavorPanel(juce::AudioProcessorValueTreeState& apvts, core::PresetManager& pm)
        : rack(apvts, pm)
    {
        onBtn.setClickingTogglesState(true);
        onBtn.setColour(juce::TextButton::buttonOnColourId, Palette::accentAmber);
        addAndMakeVisible(onBtn);
        onAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts, core::id::fxOn, onBtn);
        addAndMakeVisible(rack);
    }

    void paint(juce::Graphics& g) override
    {
        drawCard(g, getLocalBounds(), "FLAVOR & MULTI-FX (3-SLOT)", Palette::accentAmber, onBtn.getToggleState());
    }

    void resized() override
    {
        auto b = getLocalBounds().reduced(12).withTrimmedTop(24);
        onBtn.setBounds(b.removeFromTop(24).removeFromLeft(54));
        b.removeFromTop(6);
        rack.setBounds(b);
    }

private:
    juce::TextButton onBtn { "ON" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> onAtt;
    MultiFxRackView rack;
};

} // namespace voxachain::ui
