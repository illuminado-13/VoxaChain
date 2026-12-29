#pragma once

#include "LookAndFeel.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>

namespace voxachain::ui
{

// Machined rotary knob with label and recessed value readout pill
class LabeledKnob : public juce::Component
{
public:
    LabeledKnob(juce::AudioProcessorValueTreeState& apvts,
                const juce::String& paramId,
                const juce::String& labelText,
                juce::Colour accent = Palette::accentCyan,
                const juce::String& suffix = "")
    {
        slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 68, 15);
        slider.setColour(juce::Slider::rotarySliderFillColourId, accent);
        slider.setTextValueSuffix(suffix);
        slider.setDoubleClickReturnValue(true, 0.0);
        addAndMakeVisible(slider);

        label.setText(labelText, juce::dontSendNotification);
        label.setJustificationType(juce::Justification::centred);
        label.setFont(juce::FontOptions(10.0f, juce::Font::bold));
        label.setColour(juce::Label::textColourId, Palette::textMuted.brighter(0.1f));
        addAndMakeVisible(label);

        if (apvts.getParameter(paramId) != nullptr)
        {
            attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, paramId, slider);
            if (auto* p = apvts.getParameter(paramId))
                slider.setDoubleClickReturnValue(true, p->convertFrom0to1(p->getDefaultValue()));
        }
    }

    void setLabel(const juce::String& text)
    {
        label.setText(text, juce::dontSendNotification);
    }

    void resized() override
    {
        auto b = getLocalBounds();
        label.setBounds(b.removeFromTop(14));
        slider.setBounds(b);
    }

    juce::Slider slider;
    juce::Label label;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

// Studio vertical Dual-Ballistics meter (RMS fill + bright Peak cap + Clip LED + GR mode)
class LevelMeter : public juce::Component
{
public:
    explicit LevelMeter(const juce::String& nameText, bool isGr = false)
        : title(nameText), gainReduction(isGr) {}

    void setLevelDb(float peakDb, float rmsDb = -60.0f, bool clipped = false) noexcept
    {
        levelDb = peakDb;
        rmsLevelDb = (rmsDb > -59.5f) ? rmsDb : (peakDb - 4.0f);
        if (peakDb > peakHoldDb)
        {
            peakHoldDb = peakDb;
            holdFrames = 28;
        }
        else if (holdFrames > 0)
        {
            --holdFrames;
        }
        else
        {
            peakHoldDb = std::max(-60.0f, peakHoldDb - 0.8f);
        }
        if (clipped) clipFlashFrames = 24;
        else if (clipFlashFrames > 0) --clipFlashFrames;
        repaint();
    }

    void paint(juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat();
        auto labelArea = b.removeFromBottom(14.0f);
        g.setColour(Palette::textMuted);
        g.setFont(juce::FontOptions(9.0f, juce::Font::bold));
        g.drawText(title, labelArea, juce::Justification::centred);

        if (!gainReduction)
        {
            auto led = b.removeFromTop(6.0f).reduced(5.0f, 1.0f);
            g.setColour(clipFlashFrames > 0 ? Palette::meterClip : Palette::bgElevated);
            g.fillRoundedRectangle(led, 2.0f);
        }

        auto track = b.reduced(3.0f, 2.0f);
        g.setColour(Palette::bgDark);
        g.fillRoundedRectangle(track, 3.5f);
        g.setColour(Palette::border);
        g.drawRoundedRectangle(track, 3.5f, 1.0f);

        // Subtle scale ticks
        g.setColour(Palette::borderGlow.withAlpha(0.35f));
        for (float t : { 0.2f, 0.4f, 0.6f, 0.8f })
            g.drawHorizontalLine(static_cast<int>(track.getY() + track.getHeight() * t), track.getX() + 1.0f, track.getRight() - 1.0f);

        if (gainReduction)
        {
            const float norm = std::clamp(levelDb / 18.0f, 0.0f, 1.0f);
            if (norm > 0.01f)
            {
                auto fill = track.reduced(2.0f);
                fill.setHeight(fill.getHeight() * norm);
                juce::ColourGradient grad(Palette::accentAmber, fill.getX(), track.getY(),
                                          Palette::accentCoral, fill.getX(), track.getBottom(), false);
                g.setGradientFill(grad);
                g.fillRoundedRectangle(fill, 2.0f);
            }
        }
        else
        {
            auto inner = track.reduced(2.0f);
            const float normRms = std::clamp((rmsLevelDb + 60.0f) / 66.0f, 0.0f, 1.0f);
            const float normPk  = std::clamp((levelDb + 60.0f) / 66.0f, 0.0f, 1.0f);
            const float normHold = std::clamp((peakHoldDb + 60.0f) / 66.0f, 0.0f, 1.0f);

            // RMS body bar
            if (normRms > 0.01f)
            {
                auto fill = inner;
                const float h = inner.getHeight() * normRms;
                fill.setY(inner.getBottom() - h);
                fill.setHeight(h);
                juce::ColourGradient grad(Palette::meterGood, fill.getX(), inner.getBottom(),
                                          Palette::meterClip, fill.getX(), inner.getY(), false);
                grad.addColour(0.75, Palette::meterWarn);
                g.setGradientFill(grad);
                g.fillRoundedRectangle(fill, 2.0f);
            }
            // Bright peak overlay cap
            if (normPk > 0.01f)
            {
                const float py = inner.getBottom() - inner.getHeight() * normPk;
                g.setColour(juce::Colours::white.withAlpha(0.75f));
                g.fillRect(inner.getX(), py, inner.getWidth(), 1.8f);
            }
            // Peak-hold marker
            if (normHold > 0.02f)
            {
                const float hy = inner.getBottom() - inner.getHeight() * normHold;
                g.setColour(normHold > 0.88f ? Palette::meterClip : Palette::accentAmber);
                g.fillRect(inner.getX(), hy, inner.getWidth(), 2.0f);
            }
        }
    }

private:
    juce::String title;
    bool gainReduction = false;
    float levelDb = -60.0f;
    float rmsLevelDb = -60.0f;
    float peakHoldDb = -60.0f;
    int holdFrames = 0;
    int clipFlashFrames = 0;
};

// Sleek horizontal micro-meter (used for live Smart Ducking dB, De-Ess GR, Pitch confidence)
class HorizontalMeterBar : public juce::Component
{
public:
    HorizontalMeterBar(const juce::String& labelText, float maxVal, juce::Colour col)
        : label(labelText), maxValue(std::max(0.01f, maxVal)), barCol(col) {}

    void setValue(float v, const juce::String& readout = "") noexcept
    {
        value = std::clamp(v, 0.0f, maxValue);
        valueText = readout;
        repaint();
    }

    void paint(juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat();
        auto txtArea = b.removeFromLeft(56.0f);
        g.setColour(Palette::textMuted);
        g.setFont(juce::FontOptions(9.5f, juce::Font::bold));
        g.drawText(label, txtArea, juce::Justification::centredLeft);

        auto valArea = b.removeFromRight(46.0f);
        g.setColour(value > 0.05f ? barCol.brighter(0.25f) : Palette::textMuted);
        g.drawText(valueText.isNotEmpty() ? valueText : juce::String(value, 1), valArea, juce::Justification::centredRight);

        auto track = b.reduced(2.0f, 5.0f);
        g.setColour(Palette::bgDark);
        g.fillRoundedRectangle(track, 3.0f);
        g.setColour(Palette::border);
        g.drawRoundedRectangle(track, 3.0f, 0.8f);

        const float norm = std::clamp(value / maxValue, 0.0f, 1.0f);
        if (norm > 0.01f)
        {
            auto fill = track.reduced(1.0f);
            fill.setWidth(fill.getWidth() * norm);
            g.setColour(barCol);
            g.fillRoundedRectangle(fill, 2.5f);
        }
    }

private:
    juce::String label;
    float maxValue = 12.0f;
    float value = 0.0f;
    juce::String valueText;
    juce::Colour barCol;
};

// Interactive signal-flow chain indicator strip (click any chip to jump to its tab)
class SignalFlowBar : public juce::Component
{
public:
    explicit SignalFlowBar(std::function<void(int)> onSelectTab)
        : tabCallback(std::move(onSelectTab)) {}

    void setModuleStates(const std::array<bool, 8>& states, int activeTabIdx)
    {
        enabled = states;
        activeTab = activeTabIdx;
        repaint();
    }

    void paint(juce::Graphics& g) override
    {
        static constexpr const char* kNames[8] = { "TUNE", "HARM", "PRE", "EQ", "DYN", "AIR", "FX", "SPACE" };
        static constexpr int kTabMap[8]        = { 1,      1,      3,     2,    3,     3,     5,    4 };
        const juce::Colour kCols[8] = {
            Palette::accentCyan, Palette::accentViolet, Palette::accentAmber, Palette::accentCyan,
            Palette::accentCoral, Palette::accentCyan, Palette::accentAmber, Palette::accentBlue
        };

        auto b = getLocalBounds().toFloat().reduced(2.0f, 2.0f);
        const float gap = 14.0f;
        const float chipW = (b.getWidth() - gap * 7.0f) / 8.0f;

        for (int i = 0; i < 8; ++i)
        {
            juce::Rectangle<float> chip(b.getX() + i * (chipW + gap), b.getY(), chipW, b.getHeight());
            const bool on = enabled[static_cast<size_t>(i)];
            const bool isCurrent = (activeTab == kTabMap[i]);

            g.setColour(on ? kCols[i].withAlpha(isCurrent ? 0.25f : 0.12f) : Palette::bgDark.brighter(0.05f));
            g.fillRoundedRectangle(chip, 4.5f);
            g.setColour(on ? kCols[i].withAlpha(isCurrent ? 0.95f : 0.50f) : Palette::border);
            g.drawRoundedRectangle(chip, 4.5f, isCurrent ? 1.4f : 0.9f);

            // LED indicator
            g.setColour(on ? kCols[i].brighter(0.25f) : Palette::borderGlow);
            g.fillEllipse(chip.getX() + 6.0f, chip.getCentreY() - 2.4f, 4.8f, 4.8f);

            g.setColour(on ? Palette::textPrimary : Palette::textMuted);
            g.setFont(juce::FontOptions(9.5f, juce::Font::bold));
            g.drawText(kNames[i], chip.withTrimmedLeft(10.0f), juce::Justification::centred);

            if (i < 7)
            {
                const float ax = chip.getRight() + gap * 0.5f;
                const float ay = chip.getCentreY();
                g.setColour(Palette::borderGlow);
                g.drawLine(ax - 3.5f, ay, ax + 3.0f, ay, 1.2f);
                g.drawLine(ax + 0.5f, ay - 2.5f, ax + 3.5f, ay, 1.2f);
                g.drawLine(ax + 0.5f, ay + 2.5f, ax + 3.5f, ay, 1.2f);
            }
        }
    }

    void mouseDown(const juce::MouseEvent& e) override
    {
        static constexpr int kTabMap[8] = { 1, 1, 3, 2, 3, 3, 5, 4 };
        auto b = getLocalBounds().toFloat().reduced(2.0f, 2.0f);
        const float gap = 14.0f;
        const float chipW = (b.getWidth() - gap * 7.0f) / 8.0f;
        const int idx = std::clamp(static_cast<int>((e.position.x - b.getX()) / (chipW + gap)), 0, 7);
        if (tabCallback)
            tabCallback(kTabMap[idx]);
    }

private:
    std::array<bool, 8> enabled { {true,false,true,true,true,true,false,true} };
    int activeTab = 0;
    std::function<void(int)> tabCallback;
};

// Elevated studio console card with specular bevel & subtle ambient accent header tint
inline void drawCard(juce::Graphics& g, juce::Rectangle<int> bounds, const juce::String& title = "",
                     juce::Colour accent = Palette::accentCyan, bool highlighted = true)
{
    auto r = bounds.toFloat().reduced(1.0f);

    juce::ColourGradient cardGrad(Palette::bgCard.brighter(0.06f), r.getX(), r.getY(),
                                  Palette::bgPanel, r.getX(), r.getBottom(), false);
    g.setGradientFill(cardGrad);
    g.fillRoundedRectangle(r, 9.0f);

    // Subtle colored ambient wash in header corner
    if (highlighted)
    {
        juce::ColourGradient glow(accent.withAlpha(0.11f), r.getX(), r.getY(),
                                  juce::Colours::transparentBlack, r.getX() + 180.0f, r.getY() + 70.0f, true);
        g.setGradientFill(glow);
        g.fillRoundedRectangle(r, 9.0f);
    }

    // Crisp specular top highlight + border
    g.setColour(Palette::border);
    g.drawRoundedRectangle(r, 9.0f, 1.0f);
    g.setColour(juce::Colours::white.withAlpha(0.055f));
    g.drawHorizontalLine(static_cast<int>(r.getY()) + 1, r.getX() + 10.0f, r.getRight() - 10.0f);

    if (title.isNotEmpty())
    {
        g.setColour(accent);
        g.fillRoundedRectangle(r.getX() + 11.0f, r.getY() + 10.0f, 3.0f, 12.0f, 1.5f);
        g.setColour(Palette::textPrimary);
        g.setFont(juce::FontOptions(11.0f, juce::Font::bold));
        g.drawText(title, bounds.withTrimmedLeft(19).removeFromTop(30), juce::Justification::centredLeft);
    }
}

} // namespace voxachain::ui
