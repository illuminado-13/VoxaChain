#pragma once

#include "DSP/VocalChainEngine.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>

namespace voxachain::core
{

enum class SuiteModuleKind : int
{
    FullChain = 0,
    Tune = 1,
    Harmony = 2,
    Eq = 3,
    Dyn = 4,
    Space = 5,
    Flavor = 6
};

namespace id
{
    // Global
    inline constexpr const char* bypass       = "bypass";
    inline constexpr const char* lowLat       = "low_lat";
    inline constexpr const char* inGain       = "in_gain";
    inline constexpr const char* outGain      = "out_gain";
    inline constexpr const char* softLim      = "soft_lim";

    // ZTUNE
    inline constexpr const char* tuneOn       = "tune_on";
    inline constexpr const char* tuneMode     = "tune_mode";
    inline constexpr const char* voiceType    = "voice_type";
    inline constexpr const char* keyRoot      = "key_root";
    inline constexpr const char* scaleType    = "scale_type";
    inline constexpr const char* retune       = "retune";
    inline constexpr const char* humanize     = "humanize";
    inline constexpr const char* flex         = "flex";
    inline constexpr const char* vibrato      = "vibrato";
    inline constexpr const char* tuneFormant  = "tune_formant";
    inline constexpr const char* tuneMix      = "tune_mix";
    inline constexpr const char* graphMode    = "graph_mode";

    // Harmony
    inline constexpr const char* harmOn       = "harm_on";
    inline constexpr const char* harmInterval = "harm_interval";
    inline constexpr const char* harmMix      = "harm_mix";
    inline constexpr const char* harmWidth    = "harm_width";
    inline constexpr const char* harmFormant  = "harm_formant";

    // Preamp
    inline constexpr const char* preOn        = "pre_on";
    inline constexpr const char* preModel     = "pre_model";
    inline constexpr const char* preDrive     = "pre_drive";
    inline constexpr const char* preBody      = "pre_body";
    inline constexpr const char* preBright    = "pre_bright";
    inline constexpr const char* preOut       = "pre_out";
    inline constexpr const char* preOS        = "pre_os";

    // Air
    inline constexpr const char* airOn        = "air_on";
    inline constexpr const char* airFreq      = "air_freq";
    inline constexpr const char* airAmt       = "air_amt";

    // EQ
    inline constexpr const char* eqOn         = "eq_on";
    inline constexpr const char* eqLowCut     = "eq_locut";
    inline constexpr const char* eqHiCut      = "eq_hicut";
    inline constexpr const char* eqSub        = "eq_sub";
    inline constexpr const char* eq40         = "eq_40";
    inline constexpr const char* eq160        = "eq_160";
    inline constexpr const char* eq650        = "eq_650";
    inline constexpr const char* eq2k5        = "eq_2k5";
    inline constexpr const char* eqTrim       = "eq_trim";

    // Dyn
    inline constexpr const char* dynOn        = "dyn_on";
    inline constexpr const char* dynChar      = "dyn_char";
    inline constexpr const char* dynComp      = "dyn_comp";
    inline constexpr const char* dynAtt       = "dyn_att";
    inline constexpr const char* dynRel       = "dyn_rel";
    inline constexpr const char* dynMakeup    = "dyn_makeup";
    inline constexpr const char* dynTape      = "dyn_tape";
    inline constexpr const char* dynColor     = "dyn_color";
    inline constexpr const char* deEssAmt     = "deess_amt";
    inline constexpr const char* deEssFreq    = "deess_freq";
    inline constexpr const char* gateThresh   = "gate_thresh";
    inline constexpr const char* gateAmt      = "gate_amt";

    // Space
    inline constexpr const char* spaceOn      = "space_on";
    inline constexpr const char* revType      = "rev_type";
    inline constexpr const char* revMix       = "rev_mix";
    inline constexpr const char* revDecay     = "rev_decay";
    inline constexpr const char* revPreDelay  = "rev_predelay";
    inline constexpr const char* revDamp      = "rev_damp";
    inline constexpr const char* revLowCut    = "rev_locut";
    inline constexpr const char* delMix       = "del_mix";
    inline constexpr const char* delSync      = "del_sync";
    inline constexpr const char* delFb        = "del_fb";
    inline constexpr const char* delPingPong  = "del_pp";
    inline constexpr const char* duckAmt      = "duck_amt";
    inline constexpr const char* wetOnly      = "wet_only";

    // Flavor / Multi FX
    inline constexpr const char* fxOn         = "fx_on";
    inline constexpr const char* fxMulti      = "fx_multi";
    inline constexpr const char* fx1Type      = "fx1_type";
    inline constexpr const char* fx1P1        = "fx1_p1";
    inline constexpr const char* fx1P2        = "fx1_p2";
    inline constexpr const char* fx1Mix       = "fx1_mix";
    inline constexpr const char* fx2Type      = "fx2_type";
    inline constexpr const char* fx2P1        = "fx2_p1";
    inline constexpr const char* fx2P2        = "fx2_p2";
    inline constexpr const char* fx2Mix       = "fx2_mix";
    inline constexpr const char* fx3Type      = "fx3_type";
    inline constexpr const char* fx3P1        = "fx3_p1";
    inline constexpr const char* fx3P2        = "fx3_p2";
    inline constexpr const char* fx3Mix       = "fx3_mix";

    inline juce::String gBandActive(int idx) { return "geq_a" + juce::String(idx); }
    inline juce::String gBandFreq(int idx)   { return "geq_f" + juce::String(idx); }
    inline juce::String gBandGain(int idx)   { return "geq_g" + juce::String(idx); }
    inline juce::String gBandQ(int idx)      { return "geq_q" + juce::String(idx); }
    inline juce::String tuneNoteOff(int pc)  { return "tn_off_" + juce::String(pc); }
    inline juce::String tuneNoteAct(int pc)  { return "tn_act_" + juce::String(pc); }
}

inline juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout(SuiteModuleKind kind = SuiteModuleKind::FullChain)
{
    using P = juce::ParameterID;
    using PF = juce::AudioParameterFloat;
    using PB = juce::AudioParameterBool;
    using PC = juce::AudioParameterChoice;
    using NR = juce::NormalisableRange<float>;

    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    auto addGlobal = [&]
    {
        params.push_back(std::make_unique<PB>(P{id::bypass, 1}, "Bypass", false));
        params.push_back(std::make_unique<PB>(P{id::lowLat, 1}, "Low Latency", false));
        params.push_back(std::make_unique<PF>(P{id::inGain, 1}, "Input Gain", NR{-24.0f, 24.0f, 0.1f}, 0.0f));
        params.push_back(std::make_unique<PF>(P{id::outGain, 1}, "Output Gain", NR{-24.0f, 24.0f, 0.1f}, 0.0f));
        params.push_back(std::make_unique<PB>(P{id::softLim, 1}, "Soft Limiter", true));
    };

    auto addTune = [&]
    {
        params.push_back(std::make_unique<PB>(P{id::tuneOn, 1}, "Tune On", true));
        params.push_back(std::make_unique<PC>(P{id::tuneMode, 1}, "Tune Mode", juce::StringArray{"Lead", "Dubs"}, 0));
        params.push_back(std::make_unique<PC>(P{id::voiceType, 1}, "Voice Type", juce::StringArray{"Auto", "Soprano", "Alto/Tenor", "Low Male"}, 0));
        params.push_back(std::make_unique<PC>(P{id::keyRoot, 1}, "Key", juce::StringArray{"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"}, 0));
        params.push_back(std::make_unique<PC>(P{id::scaleType, 1}, "Scale",
            juce::StringArray{"Chromatic","Major","Minor","Harm Minor","Mel Minor","Min Pent","Maj Pent","Dorian","Phrygian"}, 2));
        params.push_back(std::make_unique<PF>(P{id::retune, 1}, "Retune Speed", NR{0.0f, 1.0f, 0.001f}, 0.72f));
        params.push_back(std::make_unique<PF>(P{id::humanize, 1}, "Humanize", NR{0.0f, 1.0f, 0.001f}, 0.22f));
        params.push_back(std::make_unique<PF>(P{id::flex, 1}, "Flex", NR{0.0f, 1.0f, 0.001f}, 0.25f));
        params.push_back(std::make_unique<PF>(P{id::vibrato, 1}, "Vibrato", NR{0.0f, 1.0f, 0.001f}, 0.0f));
        params.push_back(std::make_unique<PF>(P{id::tuneFormant, 1}, "Tune Formant", NR{-12.0f, 12.0f, 0.1f}, 0.0f));
        params.push_back(std::make_unique<PF>(P{id::tuneMix, 1}, "Tune Mix", NR{0.0f, 1.0f, 0.001f}, 1.0f));
        params.push_back(std::make_unique<PB>(P{id::graphMode, 1}, "Graph Mode", false));
        for (int pc = 0; pc < 12; ++pc)
        {
            params.push_back(std::make_unique<PF>(P{id::tuneNoteOff(pc), 1}, "Note Offset " + juce::String(dsp::getNoteName(pc)), NR{-2.0f, 2.0f, 0.05f}, 0.0f));
            params.push_back(std::make_unique<PB>(P{id::tuneNoteAct(pc), 1}, "Note Active " + juce::String(dsp::getNoteName(pc)), true));
        }
    };

    auto addHarmony = [&]
    {
        params.push_back(std::make_unique<PB>(P{id::harmOn, 1}, "Harmony On", false));
        params.push_back(std::make_unique<PC>(P{id::harmInterval, 1}, "Harmony Interval",
            juce::StringArray{"3rd Up", "3rd Down", "5th Up", "Octave Down", "Octave Up", "Choir 3+5"}, 5));
        params.push_back(std::make_unique<PF>(P{id::harmMix, 1}, "Harmony Mix", NR{0.0f, 1.0f, 0.001f}, 0.28f));
        params.push_back(std::make_unique<PF>(P{id::harmWidth, 1}, "Harmony Width", NR{0.0f, 1.0f, 0.001f}, 0.78f));
        params.push_back(std::make_unique<PF>(P{id::harmFormant, 1}, "Harmony Formant", NR{-6.0f, 6.0f, 0.1f}, 0.0f));
    };

    auto addPreamp = [&]
    {
        params.push_back(std::make_unique<PB>(P{id::preOn, 1}, "Preamp On", true));
        params.push_back(std::make_unique<PC>(P{id::preModel, 1}, "Preamp Model",
            juce::StringArray{"Tube 610", "Iron 73", "Punch 512", "Air 250", "FET 76", "Opto 737"}, 1));
        params.push_back(std::make_unique<PF>(P{id::preDrive, 1}, "Preamp Drive", NR{0.0f, 1.0f, 0.001f}, 0.28f));
        params.push_back(std::make_unique<PF>(P{id::preBody, 1}, "Preamp Body", NR{-1.0f, 1.0f, 0.001f}, 0.12f));
        params.push_back(std::make_unique<PF>(P{id::preBright, 1}, "Preamp Bright", NR{-1.0f, 1.0f, 0.001f}, 0.22f));
        params.push_back(std::make_unique<PF>(P{id::preOut, 1}, "Preamp Output", NR{-12.0f, 12.0f, 0.1f}, 0.0f));
        params.push_back(std::make_unique<PC>(P{id::preOS, 1}, "Preamp Oversampling", juce::StringArray{"1x (Off)", "2x HQ", "4x Ultra"}, 1));
    };

    auto addAir = [&]
    {
        params.push_back(std::make_unique<PB>(P{id::airOn, 1}, "Air On", true));
        params.push_back(std::make_unique<PC>(P{id::airFreq, 1}, "Air Frequency", juce::StringArray{"2.5k", "5k", "10k", "20k", "40k"}, 2));
        params.push_back(std::make_unique<PF>(P{id::airAmt, 1}, "Air Amount", NR{0.0f, 1.0f, 0.001f}, 0.24f));
    };

    auto addEq = [&]
    {
        params.push_back(std::make_unique<PB>(P{id::eqOn, 1}, "EQ On", true));
        params.push_back(std::make_unique<PF>(P{id::eqLowCut, 1}, "Low Cut", NR{20.0f, 400.0f, 1.0f, 0.45f}, 85.0f));
        params.push_back(std::make_unique<PF>(P{id::eqHiCut, 1}, "Hi Cut", NR{4000.0f, 20000.0f, 10.0f, 0.45f}, 18800.0f));
        params.push_back(std::make_unique<PF>(P{id::eqSub, 1}, "Sub", NR{-12.0f, 12.0f, 0.1f}, -1.5f));
        params.push_back(std::make_unique<PF>(P{id::eq40, 1}, "40 Hz", NR{-12.0f, 12.0f, 0.1f}, 0.0f));
        params.push_back(std::make_unique<PF>(P{id::eq160, 1}, "160 Hz", NR{-12.0f, 12.0f, 0.1f}, -1.0f));
        params.push_back(std::make_unique<PF>(P{id::eq650, 1}, "650 Hz", NR{-12.0f, 12.0f, 0.1f}, -1.2f));
        params.push_back(std::make_unique<PF>(P{id::eq2k5, 1}, "2.5 kHz", NR{-12.0f, 12.0f, 0.1f}, 2.0f));
        params.push_back(std::make_unique<PF>(P{id::eqTrim, 1}, "EQ Trim", NR{-12.0f, 12.0f, 0.1f}, 0.0f));

        static constexpr float kDefFreqs[8] = { 120.f, 260.f, 520.f, 1100.f, 2200.f, 4200.f, 7500.f, 12000.f };
        for (int i = 0; i < dsp::kMaxGraphicEqBands; ++i)
        {
            params.push_back(std::make_unique<PB>(P{id::gBandActive(i), 1}, "GEQ " + juce::String(i+1) + " On", false));
            params.push_back(std::make_unique<PF>(P{id::gBandFreq(i), 1}, "GEQ " + juce::String(i+1) + " Freq", NR{20.0f, 20000.0f, 1.0f, 0.25f}, kDefFreqs[i]));
            params.push_back(std::make_unique<PF>(P{id::gBandGain(i), 1}, "GEQ " + juce::String(i+1) + " Gain", NR{-15.0f, 15.0f, 0.1f}, 0.0f));
            params.push_back(std::make_unique<PF>(P{id::gBandQ(i), 1}, "GEQ " + juce::String(i+1) + " Q", NR{0.3f, 10.0f, 0.05f, 0.45f}, 1.4f));
        }
    };

    auto addDyn = [&]
    {
        params.push_back(std::make_unique<PB>(P{id::dynOn, 1}, "Dyn On", true));
        params.push_back(std::make_unique<PC>(P{id::dynChar, 1}, "Comp Character", juce::StringArray{"Z-Curve", "Punch", "Clean"}, 0));
        params.push_back(std::make_unique<PF>(P{id::dynComp, 1}, "Compression", NR{0.0f, 1.0f, 0.001f}, 0.42f));
        params.push_back(std::make_unique<PF>(P{id::dynAtt, 1}, "Attack ms", NR{0.5f, 80.0f, 0.1f, 0.45f}, 8.0f));
        params.push_back(std::make_unique<PF>(P{id::dynRel, 1}, "Release ms", NR{20.0f, 600.0f, 1.0f, 0.45f}, 110.0f));
        params.push_back(std::make_unique<PF>(P{id::dynMakeup, 1}, "Makeup dB", NR{-6.0f, 18.0f, 0.1f}, 2.2f));
        params.push_back(std::make_unique<PF>(P{id::dynTape, 1}, "Tape", NR{0.0f, 1.0f, 0.001f}, 0.20f));
        params.push_back(std::make_unique<PF>(P{id::dynColor, 1}, "Color", NR{0.0f, 1.0f, 0.001f}, 0.15f));
        params.push_back(std::make_unique<PF>(P{id::deEssAmt, 1}, "De-Esser", NR{0.0f, 1.0f, 0.001f}, 0.32f));
        params.push_back(std::make_unique<PF>(P{id::deEssFreq, 1}, "De-Ess Freq", NR{3000.0f, 8000.0f, 10.0f}, 5600.0f));
        params.push_back(std::make_unique<PF>(P{id::gateThresh, 1}, "Gate Thresh", NR{-80.0f, -20.0f, 0.5f}, -52.0f));
        params.push_back(std::make_unique<PF>(P{id::gateAmt, 1}, "Gate Amount", NR{0.0f, 1.0f, 0.001f}, 0.0f));
    };

    auto addSpace = [&]
    {
        params.push_back(std::make_unique<PB>(P{id::spaceOn, 1}, "Space On", true));
        params.push_back(std::make_unique<PC>(P{id::revType, 1}, "Reverb Type", juce::StringArray{"Hall", "Plate", "Room", "Chamber"}, 1));
        params.push_back(std::make_unique<PF>(P{id::revMix, 1}, "Reverb Mix", NR{0.0f, 1.0f, 0.001f}, 0.22f));
        params.push_back(std::make_unique<PF>(P{id::revDecay, 1}, "Reverb Decay", NR{0.0f, 1.0f, 0.001f}, 0.48f));
        params.push_back(std::make_unique<PF>(P{id::revPreDelay, 1}, "Pre-Delay ms", NR{0.0f, 120.0f, 1.0f}, 24.0f));
        params.push_back(std::make_unique<PF>(P{id::revDamp, 1}, "Reverb Damp", NR{0.0f, 1.0f, 0.001f}, 0.45f));
        params.push_back(std::make_unique<PF>(P{id::revLowCut, 1}, "Reverb Low Cut", NR{60.0f, 600.0f, 5.0f}, 220.0f));
        params.push_back(std::make_unique<PF>(P{id::delMix, 1}, "Delay Mix", NR{0.0f, 1.0f, 0.001f}, 0.16f));
        params.push_back(std::make_unique<PC>(P{id::delSync, 1}, "Delay Sync",
            juce::StringArray{"1/16", "1/8T", "1/8", "1/8D", "1/4T", "1/4", "1/4D", "1/2", "1/1"}, 2));
        params.push_back(std::make_unique<PF>(P{id::delFb, 1}, "Delay Feedback", NR{0.0f, 0.88f, 0.001f}, 0.34f));
        params.push_back(std::make_unique<PB>(P{id::delPingPong, 1}, "Ping-Pong", true));
        params.push_back(std::make_unique<PF>(P{id::duckAmt, 1}, "Smart Ducking", NR{0.0f, 1.0f, 0.001f}, 0.38f));
        params.push_back(std::make_unique<PB>(P{id::wetOnly, 1}, "Wet Only", false));
    };

    auto addFlavor = [&]
    {
        juce::StringArray fxNames;
        for (int i = 0; i < static_cast<int>(dsp::FxType::Count); ++i)
            fxNames.add(dsp::getFxName(i));

        params.push_back(std::make_unique<PB>(P{id::fxOn, 1}, "Flavor On", false));
        params.push_back(std::make_unique<PB>(P{id::fxMulti, 1}, "Multi-FX Mode", false));
        params.push_back(std::make_unique<PC>(P{id::fx1Type, 1}, "FX 1 Type", fxNames, static_cast<int>(dsp::FxType::Doubler)));
        params.push_back(std::make_unique<PF>(P{id::fx1P1, 1}, "FX 1 P1", NR{0.0f, 1.0f, 0.001f}, 0.5f));
        params.push_back(std::make_unique<PF>(P{id::fx1P2, 1}, "FX 1 P2", NR{0.0f, 1.0f, 0.001f}, 0.5f));
        params.push_back(std::make_unique<PF>(P{id::fx1Mix, 1}, "FX 1 Mix", NR{0.0f, 1.0f, 0.001f}, 0.45f));

        params.push_back(std::make_unique<PC>(P{id::fx2Type, 1}, "FX 2 Type", fxNames, 0));
        params.push_back(std::make_unique<PF>(P{id::fx2P1, 1}, "FX 2 P1", NR{0.0f, 1.0f, 0.001f}, 0.5f));
        params.push_back(std::make_unique<PF>(P{id::fx2P2, 1}, "FX 2 P2", NR{0.0f, 1.0f, 0.001f}, 0.5f));
        params.push_back(std::make_unique<PF>(P{id::fx2Mix, 1}, "FX 2 Mix", NR{0.0f, 1.0f, 0.001f}, 0.45f));

        params.push_back(std::make_unique<PC>(P{id::fx3Type, 1}, "FX 3 Type", fxNames, 0));
        params.push_back(std::make_unique<PF>(P{id::fx3P1, 1}, "FX 3 P1", NR{0.0f, 1.0f, 0.001f}, 0.5f));
        params.push_back(std::make_unique<PF>(P{id::fx3P2, 1}, "FX 3 P2", NR{0.0f, 1.0f, 0.001f}, 0.5f));
        params.push_back(std::make_unique<PF>(P{id::fx3Mix, 1}, "FX 3 Mix", NR{0.0f, 1.0f, 0.001f}, 0.45f));
    };

    addGlobal();
    switch (kind)
    {
        case SuiteModuleKind::Tune:    addTune(); break;
        case SuiteModuleKind::Harmony: addTune(); addHarmony(); break; // includes key/scale
        case SuiteModuleKind::Eq:      addEq(); addAir(); break;
        case SuiteModuleKind::Dyn:     addDyn(); addPreamp(); break;
        case SuiteModuleKind::Space:   addSpace(); break;
        case SuiteModuleKind::Flavor:  addFlavor(); break;
        case SuiteModuleKind::FullChain:
        default:
            addTune();
            addHarmony();
            addPreamp();
            addAir();
            addEq();
            addDyn();
            addSpace();
            addFlavor();
            break;
    }

    return { params.begin(), params.end() };
}

inline dsp::ChainParams readChainParams(const juce::AudioProcessorValueTreeState& apvts, double bpm = 120.0)
{
    auto getF = [&](const juce::String& pid, float def = 0.0f) -> float
    {
        if (auto* p = apvts.getRawParameterValue(pid))
            return p->load(std::memory_order_relaxed);
        return def;
    };
    auto getB = [&](const juce::String& pid, bool def = false) -> bool
    {
        return getF(pid, def ? 1.0f : 0.0f) > 0.5f;
    };
    auto getI = [&](const juce::String& pid, int def = 0) -> int
    {
        return static_cast<int>(std::round(getF(pid, static_cast<float>(def))));
    };

    dsp::ChainParams c;
    c.bypass = getB(id::bypass, false);
    c.lowLatency = getB(id::lowLat, false);
    c.inputGainDb = getF(id::inGain, 0.0f);
    c.outputGainDb = getF(id::outGain, 0.0f);
    c.softLimiter = getB(id::softLim, true);

    c.tune.enabled = getB(id::tuneOn, false);
    c.tune.mode = static_cast<dsp::TuneMode>(std::clamp(getI(id::tuneMode, 0), 0, 1));
    c.tune.voiceType = static_cast<dsp::VoiceType>(std::clamp(getI(id::voiceType, 0), 0, 3));
    c.tune.keyRoot = std::clamp(getI(id::keyRoot, 0), 0, 11);
    c.tune.scale = static_cast<dsp::ScaleType>(std::clamp(getI(id::scaleType, 2), 0, static_cast<int>(dsp::ScaleType::Count) - 1));
    c.tune.retuneSpeed = getF(id::retune, 0.72f);
    c.tune.humanize = getF(id::humanize, 0.22f);
    c.tune.flex = getF(id::flex, 0.25f);
    c.tune.vibrato = getF(id::vibrato, 0.0f);
    c.tune.formant = getF(id::tuneFormant, 0.0f);
    c.tune.mix = getF(id::tuneMix, 1.0f);
    c.tune.graphMode = getB(id::graphMode, false);
    for (int pc = 0; pc < 12; ++pc)
    {
        c.tune.noteOffsets[static_cast<size_t>(pc)] = getF(id::tuneNoteOff(pc), 0.0f);
        c.tune.noteActive[static_cast<size_t>(pc)] = getB(id::tuneNoteAct(pc), true);
    }

    c.harmony.enabled = getB(id::harmOn, false);
    c.harmony.interval = static_cast<dsp::HarmonyInterval>(std::clamp(getI(id::harmInterval, 5), 0, 5));
    c.harmony.mix = getF(id::harmMix, 0.28f);
    c.harmony.width = getF(id::harmWidth, 0.78f);
    c.harmony.formant = getF(id::harmFormant, 0.0f);

    c.preamp.enabled = getB(id::preOn, false);
    c.preamp.model = static_cast<dsp::PreampModel>(std::clamp(getI(id::preModel, 1), 0, 5));
    c.preamp.drive = getF(id::preDrive, 0.28f);
    c.preamp.body = getF(id::preBody, 0.0f);
    c.preamp.bright = getF(id::preBright, 0.0f);
    c.preamp.outputDb = getF(id::preOut, 0.0f);
    c.preamp.oversamplingMode = std::clamp(getI(id::preOS, 1), 0, 2);

    c.air.enabled = getB(id::airOn, false);
    c.air.freqIndex = std::clamp(getI(id::airFreq, 2), 0, 4);
    c.air.amount = getF(id::airAmt, 0.24f);

    c.eq.enabled = getB(id::eqOn, false);
    c.eq.lowCutHz = getF(id::eqLowCut, 85.0f);
    c.eq.hiCutHz = getF(id::eqHiCut, 18800.0f);
    c.eq.subDb = getF(id::eqSub, 0.0f);
    c.eq.b40Db = getF(id::eq40, 0.0f);
    c.eq.b160Db = getF(id::eq160, 0.0f);
    c.eq.b650Db = getF(id::eq650, 0.0f);
    c.eq.b2k5Db = getF(id::eq2k5, 0.0f);
    c.eq.trimDb = getF(id::eqTrim, 0.0f);
    for (int i = 0; i < dsp::kMaxGraphicEqBands; ++i)
    {
        auto& gb = c.eq.graphicBands[static_cast<size_t>(i)];
        gb.active = getB(id::gBandActive(i), false);
        gb.freqHz = getF(id::gBandFreq(i), 1000.0f);
        gb.gainDb = getF(id::gBandGain(i), 0.0f);
        gb.q = getF(id::gBandQ(i), 1.4f);
    }

    c.dyn.enabled = getB(id::dynOn, false);
    c.dyn.character = static_cast<dsp::CompCharacter>(std::clamp(getI(id::dynChar, 0), 0, 2));
    c.dyn.compAmount = getF(id::dynComp, 0.42f);
    c.dyn.attackMs = getF(id::dynAtt, 8.0f);
    c.dyn.releaseMs = getF(id::dynRel, 110.0f);
    c.dyn.makeupDb = getF(id::dynMakeup, 0.0f);
    c.dyn.tape = getF(id::dynTape, 0.0f);
    c.dyn.color = getF(id::dynColor, 0.0f);
    c.dyn.deEssAmount = getF(id::deEssAmt, 0.3f);
    c.dyn.deEssFreqHz = getF(id::deEssFreq, 5600.0f);
    c.dyn.gateThreshDb = getF(id::gateThresh, -52.0f);
    c.dyn.gateAmount = getF(id::gateAmt, 0.0f);

    c.space.enabled = getB(id::spaceOn, false);
    c.space.reverbType = static_cast<dsp::ReverbType>(std::clamp(getI(id::revType, 1), 0, 3));
    c.space.reverbMix = getF(id::revMix, 0.2f);
    c.space.reverbDecay = getF(id::revDecay, 0.48f);
    c.space.reverbPreDelayMs = getF(id::revPreDelay, 24.0f);
    c.space.reverbDamp = getF(id::revDamp, 0.45f);
    c.space.reverbLowCut = getF(id::revLowCut, 220.0f);
    c.space.delayMix = getF(id::delMix, 0.16f);
    c.space.delaySyncIndex = std::clamp(getI(id::delSync, 2), 0, 8);
    c.space.delayFeedback = getF(id::delFb, 0.34f);
    c.space.delayPingPong = getB(id::delPingPong, true);
    c.space.duckAmount = getF(id::duckAmt, 0.38f);
    c.space.wetOnly = getB(id::wetOnly, false);
    c.space.bpm = bpm;

    c.flavor.enabled = getB(id::fxOn, false);
    c.flavor.multiMode = getB(id::fxMulti, false);
    c.flavor.bpm = bpm;
    c.flavor.slots[0] = { static_cast<dsp::FxType>(std::clamp(getI(id::fx1Type, 0), 0, static_cast<int>(dsp::FxType::Count)-1)),
                          getF(id::fx1P1, 0.5f), getF(id::fx1P2, 0.5f), getF(id::fx1Mix, 0.45f) };
    c.flavor.slots[1] = { static_cast<dsp::FxType>(std::clamp(getI(id::fx2Type, 0), 0, static_cast<int>(dsp::FxType::Count)-1)),
                          getF(id::fx2P1, 0.5f), getF(id::fx2P2, 0.5f), getF(id::fx2Mix, 0.45f) };
    c.flavor.slots[2] = { static_cast<dsp::FxType>(std::clamp(getI(id::fx3Type, 0), 0, static_cast<int>(dsp::FxType::Count)-1)),
                          getF(id::fx3P1, 0.5f), getF(id::fx3P2, 0.5f), getF(id::fx3Mix, 0.45f) };

    return c;
}

} // namespace voxachain::core
