#include "PresetManager.h"
#include "Parameters.h"

namespace voxachain::core
{

PresetManager::PresetManager()
{
    reloadUserPresets();
}

juce::File PresetManager::getUserPresetDir() const
{
    auto dir = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
                   .getChildFile("VoxaChain")
                   .getChildFile("Presets")
                   .getChildFile("User");
    dir.createDirectory();
    return dir;
}

juce::File PresetManager::getUserRecipeDir() const
{
    auto dir = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
                   .getChildFile("VoxaChain")
                   .getChildFile("MultiFX")
                   .getChildFile("User");
    dir.createDirectory();
    return dir;
}

void PresetManager::reloadUserPresets()
{
    allVocalPresets = getFactoryVocalPresets();
    allMultiFxRecipes = getFactoryMultiFxRecipes();

    // Load user vocal presets from JSON
    for (const auto& f : getUserPresetDir().findChildFiles(juce::File::findFiles, false, "*.json"))
    {
        auto parsed = juce::JSON::parse(f);
        if (auto* obj = parsed.getDynamicObject())
        {
            VocalPreset p;
            p.name = obj->getProperty("name").toString();
            if (p.name.isEmpty()) p.name = f.getFileNameWithoutExtension();
            p.category = "USER";
            p.genre = obj->getProperty("genre").toString();
            p.isFactory = false;
            if (auto* pObj = obj->getProperty("params").getDynamicObject())
            {
                for (const auto& prop : pObj->getProperties())
                    p.params[prop.name.toString()] = static_cast<float>(prop.value);
            }
            allVocalPresets.push_back(std::move(p));
        }
    }

    // Load user Multi-FX recipes from JSON
    for (const auto& f : getUserRecipeDir().findChildFiles(juce::File::findFiles, false, "*.json"))
    {
        auto parsed = juce::JSON::parse(f);
        if (auto* obj = parsed.getDynamicObject())
        {
            MultiFxRecipe r;
            r.name = obj->getProperty("name").toString();
            if (r.name.isEmpty()) r.name = f.getFileNameWithoutExtension();
            r.tag = "User";
            r.isFactory = false;
            if (auto* arr = obj->getProperty("slots").getArray())
            {
                for (int i = 0; i < std::min(3, arr->size()); ++i)
                {
                    if (auto* sObj = (*arr)[i].getDynamicObject())
                    {
                        r.slots[static_cast<size_t>(i)] = {
                            static_cast<dsp::FxType>(static_cast<int>(sObj->getProperty("type"))),
                            static_cast<float>(sObj->getProperty("p1")),
                            static_cast<float>(sObj->getProperty("p2")),
                            static_cast<float>(sObj->getProperty("mix"))
                        };
                    }
                }
            }
            allMultiFxRecipes.push_back(std::move(r));
        }
    }
}

void PresetManager::applyVocalPreset(juce::AudioProcessorValueTreeState& apvts, int index) const
{
    if (index < 0 || index >= static_cast<int>(allVocalPresets.size()))
        return;

    const auto& preset = allVocalPresets[static_cast<size_t>(index)];
    for (const auto& kv : preset.params)
    {
        if (auto* param = apvts.getParameter(kv.first))
        {
            const float norm = param->convertTo0to1(kv.second);
            param->setValueNotifyingHost(std::clamp(norm, 0.0f, 1.0f));
        }
    }
}

void PresetManager::applyMultiFxRecipe(juce::AudioProcessorValueTreeState& apvts, int index) const
{
    if (index < 0 || index >= static_cast<int>(allMultiFxRecipes.size()))
        return;

    const auto& r = allMultiFxRecipes[static_cast<size_t>(index)];
    auto setVal = [&](const char* pid, float val)
    {
        if (auto* param = apvts.getParameter(pid))
            param->setValueNotifyingHost(std::clamp(param->convertTo0to1(val), 0.0f, 1.0f));
    };

    setVal(id::fxOn, 1.0f);
    setVal(id::fxMulti, 1.0f);
    setVal(id::fx1Type, static_cast<float>(r.slots[0].type));
    setVal(id::fx1P1, r.slots[0].p1); setVal(id::fx1P2, r.slots[0].p2); setVal(id::fx1Mix, r.slots[0].mix);
    setVal(id::fx2Type, static_cast<float>(r.slots[1].type));
    setVal(id::fx2P1, r.slots[1].p1); setVal(id::fx2P2, r.slots[1].p2); setVal(id::fx2Mix, r.slots[1].mix);
    setVal(id::fx3Type, static_cast<float>(r.slots[2].type));
    setVal(id::fx3P1, r.slots[2].p1); setVal(id::fx3P2, r.slots[2].p2); setVal(id::fx3Mix, r.slots[2].mix);
}

bool PresetManager::saveUserVocalPreset(const juce::String& name, const juce::AudioProcessorValueTreeState& apvts)
{
    if (name.trim().isEmpty())
        return false;

    auto root = std::make_unique<juce::DynamicObject>();
    root->setProperty("name", name.trim());
    root->setProperty("category", "USER");
    root->setProperty("genre", "Custom");

    auto paramsObj = std::make_unique<juce::DynamicObject>();
    for (auto* p : apvts.processor.getParameters())
    {
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*>(p))
            paramsObj->setProperty(rp->paramID, rp->convertFrom0to1(rp->getValue()));
    }
    root->setProperty("params", juce::var(paramsObj.release()));

    const auto fileName = juce::File::createLegalFileName(name.trim()) + ".json";
    const auto outFile = getUserPresetDir().getChildFile(fileName);
    const bool ok = outFile.replaceWithText(juce::JSON::toString(juce::var(root.release()), true));
    if (ok)
        reloadUserPresets();
    return ok;
}

bool PresetManager::deleteUserVocalPreset(int index)
{
    if (index < 0 || index >= static_cast<int>(allVocalPresets.size()))
        return false;
    const auto& p = allVocalPresets[static_cast<size_t>(index)];
    if (p.isFactory)
        return false;
    const auto f = getUserPresetDir().getChildFile(juce::File::createLegalFileName(p.name) + ".json");
    const bool ok = f.deleteFile();
    reloadUserPresets();
    return ok;
}

bool PresetManager::saveUserMultiFxRecipe(const juce::String& name, const juce::AudioProcessorValueTreeState& apvts)
{
    if (name.trim().isEmpty())
        return false;

    auto getF = [&](const char* pid) -> float
    {
        if (auto* p = apvts.getRawParameterValue(pid))
            return p->load();
        return 0.0f;
    };

    auto root = std::make_unique<juce::DynamicObject>();
    root->setProperty("name", name.trim());
    root->setProperty("tag", "User");

    juce::Array<juce::var> slotsArr;
    const char* types[3] = { id::fx1Type, id::fx2Type, id::fx3Type };
    const char* p1s[3]   = { id::fx1P1, id::fx2P1, id::fx3P1 };
    const char* p2s[3]   = { id::fx1P2, id::fx2P2, id::fx3P2 };
    const char* mixs[3]  = { id::fx1Mix, id::fx2Mix, id::fx3Mix };
    for (int i = 0; i < 3; ++i)
    {
        auto s = std::make_unique<juce::DynamicObject>();
        s->setProperty("type", static_cast<int>(std::round(getF(types[i]))));
        s->setProperty("p1", getF(p1s[i]));
        s->setProperty("p2", getF(p2s[i]));
        s->setProperty("mix", getF(mixs[i]));
        slotsArr.add(juce::var(s.release()));
    }
    root->setProperty("slots", slotsArr);

    const auto outFile = getUserRecipeDir().getChildFile(juce::File::createLegalFileName(name.trim()) + ".json");
    const bool ok = outFile.replaceWithText(juce::JSON::toString(juce::var(root.release()), true));
    if (ok)
        reloadUserPresets();
    return ok;
}

bool PresetManager::deleteUserMultiFxRecipe(int index)
{
    if (index < 0 || index >= static_cast<int>(allMultiFxRecipes.size()))
        return false;
    const auto& r = allMultiFxRecipes[static_cast<size_t>(index)];
    if (r.isFactory)
        return false;
    const auto f = getUserRecipeDir().getChildFile(juce::File::createLegalFileName(r.name) + ".json");
    const bool ok = f.deleteFile();
    reloadUserPresets();
    return ok;
}

} // namespace voxachain::core
