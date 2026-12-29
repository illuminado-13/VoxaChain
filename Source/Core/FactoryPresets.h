#pragma once

#include "DSP/FlavorModule.h"
#include <juce_core/juce_core.h>
#include <map>
#include <vector>

namespace voxachain::core
{

struct VocalPreset
{
    juce::String name;
    juce::String category; // "LEAD", "DUBS / BACKS", "VOCAL FX", "USER"
    juce::String genre;    // Reggaeton, Trap, R&B, Pop, Drill, Afro, Dembow, Dancehall, Rap, Corrido, Bachata
    bool isFactory = true;
    std::map<juce::String, float> params;
};

struct MultiFxRecipe
{
    juce::String name;
    juce::String tag; // Adlib, Intro, Outro, Radio, Space, Backs
    bool isFactory = true;
    std::array<dsp::FxSlotParams, 3> slots {};
};

const std::vector<VocalPreset>& getFactoryVocalPresets();       // 88 presets: 40 LEAD, 20 DUBS/BACKS, 28 VOCAL FX
const std::vector<MultiFxRecipe>& getFactoryMultiFxRecipes();   // 50 creative Multi-FX recipes

} // namespace voxachain::core
