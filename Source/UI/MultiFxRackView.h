#pragma once

#include "Controls.h"
#include "Core/Parameters.h"
#include "Core/PresetManager.h"

namespace voxachain::ui
{

// Single FX Slot card with Drag-and-Drop reordering and dynamic context-aware knob labels
class FxSlotCard : public juce::Component,
                   public juce::DragAndDropTarget
{
public:
    FxSlotCard(juce::AudioProcessorValueTreeState& state, int slotIdx,
               std::function<void(int, int)> onSwap)
        : apvts(state), index(slotIdx), swapCallback(std::move(onSwap))
    {
        const char* typeIds[3] = { core::id::fx1Type, core::id::fx2Type, core::id::fx3Type };
        const char* p1Ids[3]   = { core::id::fx1P1,   core::id::fx2P1,   core::id::fx3P1 };
        const char* p2Ids[3]   = { core::id::fx1P2,   core::id::fx2P2,   core::id::fx3P2 };
        const char* mixIds[3]  = { core::id::fx1Mix,  core::id::fx2Mix,  core::id::fx3Mix };

        dragHandle.setText(":: SLOT " + juce::String(slotIdx + 1), juce::dontSendNotification);
        dragHandle.setFont(juce::FontOptions(10.0f, juce::Font::bold));
        dragHandle.setColour(juce::Label::textColourId, Palette::accentAmber);
        dragHandle.setInterceptsMouseClicks(false, false);
        addAndMakeVisible(dragHandle);

        for (int i = 0; i < static_cast<int>(dsp::FxType::Count); ++i)
            typeBox.addItem(dsp::getFxName(i), i + 1);
        typeBox.onChange = [this] { updateLabels(); repaint(); };
        addAndMakeVisible(typeBox);
        typeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts, typeIds[slotIdx], typeBox);

        k1 = std::make_unique<LabeledKnob>(apvts, p1Ids[slotIdx], "TONE", Palette::accentAmber);
        k2 = std::make_unique<LabeledKnob>(apvts, p2Ids[slotIdx], "DEPTH", Palette::accentBlue);
        kMix = std::make_unique<LabeledKnob>(apvts, mixIds[slotIdx], "MIX", Palette::accentCyan);
        addAndMakeVisible(*k1);
        addAndMakeVisible(*k2);
        addAndMakeVisible(*kMix);
        updateLabels();
    }

    void updateLabels()
    {
        // Guard against being invoked (e.g. by the ComboBox attachment's initial
        // update, or by the typeBox onChange) before the knobs have been created.
        if (k1 == nullptr || k2 == nullptr)
            return;

        const int typeIdx = std::max(0, typeBox.getSelectedId() - 1);
        const auto labels = dsp::getFxKnobLabels(static_cast<dsp::FxType>(typeIdx));
        k1->setLabel(labels[0]);
        k2->setLabel(labels[1]);
    }

    void paint(juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().reduced(1.0f);
        const bool active = (typeBox.getSelectedId() > 1);

        juce::ColourGradient grad(dragHover ? Palette::bgElevated : Palette::bgCard.brighter(0.05f), r.getX(), r.getY(),
                                  Palette::bgDark.brighter(0.04f), r.getX(), r.getBottom(), false);
        g.setGradientFill(grad);
        g.fillRoundedRectangle(r, 8.0f);

        if (active)
        {
            juce::ColourGradient glow(Palette::accentAmber.withAlpha(0.10f), r.getX(), r.getY(),
                                      juce::Colours::transparentBlack, r.getRight(), r.getBottom(), false);
            g.setGradientFill(glow);
            g.fillRoundedRectangle(r, 8.0f);
        }

        g.setColour(dragHover ? Palette::accentAmber : (active ? Palette::accentAmber.withAlpha(0.45f) : Palette::border));
        g.drawRoundedRectangle(r, 8.0f, dragHover ? 1.8f : 1.0f);
    }

    void resized() override
    {
        auto b = getLocalBounds().reduced(8);
        auto top = b.removeFromTop(24);
        dragHandle.setBounds(top.removeFromLeft(66));
        typeBox.setBounds(top);
        b.removeFromTop(6);
        const int kw = b.getWidth() / 3;
        k1->setBounds(b.removeFromLeft(kw));
        k2->setBounds(b.removeFromLeft(kw));
        kMix->setBounds(b);
    }

    void mouseDrag(const juce::MouseEvent&) override
    {
        if (auto* dnd = juce::DragAndDropContainer::findParentDragContainerFor(this))
            dnd->startDragging(juce::var(index), this);
    }

    bool isInterestedInDragSource(const SourceDetails& src) override
    {
        return src.description.isInt() && static_cast<int>(src.description) != index;
    }

    void itemDragEnter(const SourceDetails&) override { dragHover = true; repaint(); }
    void itemDragExit(const SourceDetails&) override  { dragHover = false; repaint(); }
    void itemDropped(const SourceDetails& src) override
    {
        dragHover = false;
        if (swapCallback && src.description.isInt())
            swapCallback(static_cast<int>(src.description), index);
        updateLabels();
        repaint();
    }

private:
    juce::AudioProcessorValueTreeState& apvts;
    int index = 0;
    bool dragHover = false;
    std::function<void(int, int)> swapCallback;
    juce::Label dragHandle;
    juce::ComboBox typeBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> typeAtt;
    std::unique_ptr<LabeledKnob> k1, k2, kMix;
};

// Full Z FLAVOR / Multi-FX View with Simple/Multi toggle, 50 recipes, Save User, arrows, and 3 draggable slots
class MultiFxRackView : public juce::Component
{
public:
    MultiFxRackView(juce::AudioProcessorValueTreeState& state, core::PresetManager& pm)
        : apvts(state), presetMgr(pm)
    {
        multiBtn.setClickingTogglesState(true);
        multiBtn.setColour(juce::TextButton::buttonOnColourId, Palette::accentAmber);
        addAndMakeVisible(multiBtn);
        multiAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts, core::id::fxMulti, multiBtn);

        refreshRecipes();
        recipeBox.setTextWhenNothingSelected("50 Multi-FX Recipes...");
        recipeBox.onChange = [this]
        {
            const int id = recipeBox.getSelectedId();
            if (id > 0)
            {
                presetMgr.applyMultiFxRecipe(apvts, id - 1);
                for (auto& s : slots) if (s) { s->updateLabels(); s->repaint(); }
            }
        };
        addAndMakeVisible(recipeBox);

        saveRecipeBtn.onClick = [this]
        {
            auto* w = new juce::AlertWindow("Save Multi-FX Recipe", "Name your 3-slot FX chain:", juce::MessageBoxIconType::NoIcon);
            w->addTextEditor("name", "My FX Chain");
            w->addButton("Save", 1);
            w->addButton("Cancel", 0);
            w->enterModalState(true, juce::ModalCallbackFunction::create([this, w](int result)
            {
                if (result == 1 && presetMgr.saveUserMultiFxRecipe(w->getTextEditorContents("name"), apvts))
                    refreshRecipes();
            }), true);
        };
        addAndMakeVisible(saveRecipeBtn);

        auto onSwap = [this](int a, int b) { swapSlots(a, b); };
        for (int i = 0; i < 3; ++i)
        {
            slots[static_cast<size_t>(i)] = std::make_unique<FxSlotCard>(apvts, i, onSwap);
            addAndMakeVisible(*slots[static_cast<size_t>(i)]);
        }

        hint.setText("Drag slot header to reorder signal flow  |  13 FX  |  Labels adapt per effect", juce::dontSendNotification);
        hint.setFont(juce::FontOptions(9.5f));
        hint.setColour(juce::Label::textColourId, Palette::textMuted);
        addAndMakeVisible(hint);
    }

    void refreshRecipes()
    {
        recipeBox.clear(juce::dontSendNotification);
        const auto& recs = presetMgr.getMultiFxRecipes();
        for (int i = 0; i < static_cast<int>(recs.size()); ++i)
            recipeBox.addItem("[" + recs[static_cast<size_t>(i)].tag + "] " + recs[static_cast<size_t>(i)].name, i + 1);
    }

    void paint(juce::Graphics& g) override
    {
        // Draw glowing signal-flow arrows between FX slots
        for (int i = 0; i < 2; ++i)
        {
            if (!slots[static_cast<size_t>(i)] || !slots[static_cast<size_t>(i + 1)]) continue;
            const auto a = slots[static_cast<size_t>(i)]->getBounds().toFloat();
            const auto c = slots[static_cast<size_t>(i + 1)]->getBounds().toFloat();
            const float mx = (a.getRight() + c.getX()) * 0.5f;
            const float my = a.getCentreY();
            g.setColour(Palette::accentAmber.withAlpha(0.7f));
            g.drawLine(mx - 4.5f, my, mx + 3.5f, my, 1.8f);
            g.drawLine(mx + 0.5f, my - 3.5f, mx + 4.5f, my, 1.8f);
            g.drawLine(mx + 0.5f, my + 3.5f, mx + 4.5f, my, 1.8f);
        }
    }

    void resized() override
    {
        auto b = getLocalBounds();
        auto bar = b.removeFromTop(26);
        multiBtn.setBounds(bar.removeFromLeft(116));
        bar.removeFromLeft(8);
        saveRecipeBtn.setBounds(bar.removeFromRight(62));
        bar.removeFromRight(6);
        recipeBox.setBounds(bar);

        b.removeFromTop(8);
        hint.setBounds(b.removeFromBottom(16));
        b.removeFromBottom(4);

        const int gap = 16;
        const int slotW = (b.getWidth() - gap * 2) / 3;
        for (int i = 0; i < 3; ++i)
        {
            slots[static_cast<size_t>(i)]->setBounds(b.removeFromLeft(slotW));
            if (i < 2) b.removeFromLeft(gap);
        }
    }

private:
    void swapSlots(int a, int b)
    {
        if (a < 0 || a > 2 || b < 0 || b > 2 || a == b) return;
        const char* keys[3][4] = {
            { core::id::fx1Type, core::id::fx1P1, core::id::fx1P2, core::id::fx1Mix },
            { core::id::fx2Type, core::id::fx2P1, core::id::fx2P2, core::id::fx2Mix },
            { core::id::fx3Type, core::id::fx3P1, core::id::fx3P2, core::id::fx3Mix }
        };
        for (int k = 0; k < 4; ++k)
        {
            auto* pa = apvts.getParameter(keys[a][k]);
            auto* pb = apvts.getParameter(keys[b][k]);
            if (pa && pb)
            {
                const float va = pa->getValue();
                const float vb = pb->getValue();
                pa->setValueNotifyingHost(vb);
                pb->setValueNotifyingHost(va);
            }
        }
        for (auto& s : slots) if (s) { s->updateLabels(); s->repaint(); }
    }

    juce::AudioProcessorValueTreeState& apvts;
    core::PresetManager& presetMgr;
    juce::TextButton multiBtn { "MULTI-FX 3x" };
    juce::ComboBox recipeBox;
    juce::TextButton saveRecipeBtn { "SAVE" };
    juce::Label hint;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> multiAtt;
    std::array<std::unique_ptr<FxSlotCard>, 3> slots;
};

} // namespace voxachain::ui
