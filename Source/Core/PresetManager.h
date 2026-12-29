#pragma once

#include "FactoryPresets.h"
#include <juce_audio_processors/juce_audio_processors.h>

namespace voxachain::core
{

class PresetManager
{
public:
    PresetManager();

    const std::vector<VocalPreset>& getVocalPresets() const { return allVocalPresets; }
    const std::vector<MultiFxRecipe>& getMultiFxRecipes() const { return allMultiFxRecipes; }

    void applyVocalPreset(juce::AudioProcessorValueTreeState& apvts, int index) const;
    void applyMultiFxRecipe(juce::AudioProcessorValueTreeState& apvts, int index) const;

    bool saveUserVocalPreset(const juce::String& name, const juce::AudioProcessorValueTreeState& apvts);
    bool deleteUserVocalPreset(int index);

    bool saveUserMultiFxRecipe(const juce::String& name, const juce::AudioProcessorValueTreeState& apvts);
    bool deleteUserMultiFxRecipe(int index);

    void reloadUserPresets();

    int getCurrentPresetIndex() const noexcept { return currentIndex; }
    void setCurrentPresetIndex(int idx) noexcept { currentIndex = idx; }

    juce::File getUserPresetDir() const;
    juce::File getUserRecipeDir() const;

private:
    std::vector<VocalPreset> allVocalPresets;
    std::vector<MultiFxRecipe> allMultiFxRecipes;
    int currentIndex = 0;
};

} // namespace voxachain::core
