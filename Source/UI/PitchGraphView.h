#pragma once

#include "Core/Parameters.h"
#include "DSP/PitchTunerModule.h"
#include "LookAndFeel.h"
#include <deque>

namespace voxachain::ui
{

// Interactive Pitch Graph Mode view with piano-key styling, glowing traces, and confidence indicator
class PitchGraphView : public juce::Component, private juce::Timer
{
public:
    PitchGraphView(juce::AudioProcessorValueTreeState& state, dsp::PitchTunerModule& tunerRef)
        : apvts(state), tuner(tunerRef)
    {
        startTimerHz(30);
    }

    ~PitchGraphView() override
    {
        stopTimer();
    }

    void paint(juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        g.setColour(Palette::bgDark);
        g.fillRoundedRectangle(r, 8.0f);
        g.setColour(Palette::border);
        g.drawRoundedRectangle(r, 8.0f, 1.0f);

        const auto leftBar = r.withWidth(54.0f).reduced(4.0f, 6.0f);
        const auto plot = r.withTrimmedLeft(56.0f).reduced(6.0f, 6.0f);

        const auto p = core::readChainParams(apvts).tune;
        const auto scaleMask = dsp::getScaleMask(p.scale);
        const float laneH = plot.getHeight() / 12.0f;

        static constexpr bool kIsBlack[12] = { false, true, false, true, false, false, true, false, true, false, true, false };

        g.setFont(juce::FontOptions(9.5f, juce::Font::bold));
        for (int idx = 0; idx < 12; ++idx)
        {
            const int pc = 11 - idx;
            const float y = plot.getY() + idx * laneH;
            const bool inScale = scaleMask[static_cast<size_t>(((pc - p.keyRoot) % 12 + 12) % 12)];
            const bool active = p.noteActive[static_cast<size_t>(pc)];
            const float offset = p.noteOffsets[static_cast<size_t>(pc)];

            juce::Rectangle<float> row(plot.getX(), y, plot.getWidth(), laneH);
            const auto baseRow = kIsBlack[pc] ? Palette::bgDark : Palette::bgPanel;
            g.setColour(inScale ? baseRow.brighter(0.08f) : baseRow.darker(0.15f));
            g.fillRect(row);
            g.setColour(Palette::border.withAlpha(0.24f));
            g.drawHorizontalLine(static_cast<int>(y), plot.getX(), plot.getRight());

            // Left clickable piano key pill
            juce::Rectangle<float> keyPill(leftBar.getX(), y + 1.2f, leftBar.getWidth(), laneH - 2.4f);
            g.setColour(!active ? Palette::bgElevated.withAlpha(0.32f)
                        : inScale ? Palette::accentCyan.withAlpha(0.26f)
                        : (kIsBlack[pc] ? Palette::bgDark.brighter(0.08f) : Palette::bgElevated));
            g.fillRoundedRectangle(keyPill, 3.0f);
            g.setColour(active && inScale ? Palette::accentCyan : Palette::textMuted);
            const juce::String offTxt = std::abs(offset) > 0.04f ? (offset > 0 ? "+" : "") + juce::String(offset, 1) : "";
            g.drawText(juce::String(dsp::getNoteName(pc)) + (offTxt.isNotEmpty() ? " " + offTxt : ""),
                       keyPill, juce::Justification::centred);

            if (p.graphMode && std::abs(offset) > 0.04f)
            {
                const float midX = plot.getRight() - 48.0f;
                const float barW = offset * 18.0f;
                g.setColour(Palette::accentAmber.withAlpha(0.85f));
                g.fillRoundedRectangle(std::min(midX, midX + barW), y + laneH * 0.25f, std::abs(barW), laneH * 0.5f, 2.0f);
            }
        }

        // Subtle vertical timeline grid
        g.setColour(Palette::border.withAlpha(0.22f));
        for (int gx = 1; gx < 6; ++gx)
            g.drawVerticalLine(static_cast<int>(plot.getX() + plot.getWidth() * (gx / 6.0f)), plot.getY(), plot.getBottom());

        // Glowing pitch history trace
        if (history.size() >= 2)
        {
            juce::Path inPath, tgtPath;
            bool inStarted = false, tgtStarted = false;
            const float stepX = plot.getWidth() / static_cast<float>(kMaxFrames - 1);

            for (size_t i = 0; i < history.size(); ++i)
            {
                const auto& f = history[i];
                const float x = plot.getX() + static_cast<float>(i) * stepX;
                if (f.voiced)
                {
                    const float pcIn = std::fmod(std::fmod(f.inputMidi, 12.0f) + 12.0f, 12.0f);
                    const float pcTgt = std::fmod(std::fmod(f.targetMidi, 12.0f) + 12.0f, 12.0f);
                    const float yIn = plot.getY() + (11.5f - pcIn) * laneH;
                    const float yTgt = plot.getY() + (11.5f - pcTgt) * laneH;

                    if (!inStarted || std::abs(yIn - prevInY) > laneH * 5.0f) { inPath.startNewSubPath(x, yIn); inStarted = true; }
                    else inPath.lineTo(x, yIn);
                    prevInY = yIn;

                    if (!tgtStarted || std::abs(yTgt - prevTgtY) > laneH * 5.0f) { tgtPath.startNewSubPath(x, yTgt); tgtStarted = true; }
                    else tgtPath.lineTo(x, yTgt);
                    prevTgtY = yTgt;
                }
                else
                {
                    inStarted = false;
                    tgtStarted = false;
                }
            }
            g.setColour(Palette::accentAmber.withAlpha(0.75f));
            g.strokePath(inPath, juce::PathStrokeType(1.5f));
            g.setColour(Palette::accentCyan.withAlpha(0.28f));
            g.strokePath(tgtPath, juce::PathStrokeType(4.5f));
            g.setColour(Palette::accentCyan);
            g.strokePath(tgtPath, juce::PathStrokeType(2.1f));
        }

        // Live detected note + confidence pill
        if (tuner.isVoiced())
        {
            const float midi = tuner.getLastInputMidi();
            const int note = static_cast<int>(std::round(midi));
            const int oct = note / 12 - 1;
            const int cents = juce::roundToInt(tuner.getLastCorrectionSemitones() * 100.0f);
            const juce::String info = juce::String(dsp::getNoteName(note)) + juce::String(oct)
                + "  " + (cents >= 0 ? "+" : "") + juce::String(cents) + " ct";
            auto badge = plot.withWidth(132.0f).withHeight(20.0f).withX(plot.getRight() - 136.0f).withY(plot.getY() + 3.0f);
            g.setColour(Palette::bgCard.withAlpha(0.95f));
            g.fillRoundedRectangle(badge, 4.5f);
            g.setColour(Palette::accentCyan.withAlpha(0.8f));
            g.drawRoundedRectangle(badge, 4.5f, 1.0f);
            g.setColour(Palette::accentCyan);
            g.drawText(info, badge, juce::Justification::centred);
        }
    }

    void mouseDown(const juce::MouseEvent& e) override
    {
        const auto plot = getLocalBounds().toFloat().reduced(6.0f, 6.0f);
        const float laneH = plot.getHeight() / 12.0f;
        const int idx = std::clamp(static_cast<int>((e.position.y - plot.getY()) / laneH), 0, 11);
        const int pc = 11 - idx;

        if (e.position.x < 58.0f)
        {
            if (auto* param = apvts.getParameter(core::id::tuneNoteAct(pc)))
                param->setValueNotifyingHost(param->getValue() > 0.5f ? 0.0f : 1.0f);
            repaint();
        }
        else
        {
            dragPc = pc;
            dragStartX = e.position.x;
            if (auto* p = apvts.getRawParameterValue(core::id::tuneNoteOff(pc)))
                dragStartOffset = p->load();
            if (auto* gm = apvts.getParameter(core::id::graphMode))
                gm->setValueNotifyingHost(1.0f);
        }
    }

    void mouseDrag(const juce::MouseEvent& e) override
    {
        if (dragPc < 0) return;
        const float newOff = std::clamp(dragStartOffset + (e.position.x - dragStartX) / 60.0f, -2.0f, 2.0f);
        if (auto* p = apvts.getParameter(core::id::tuneNoteOff(dragPc)))
            p->setValueNotifyingHost(std::clamp(p->convertTo0to1(newOff), 0.0f, 1.0f));
        repaint();
    }

    void mouseDoubleClick(const juce::MouseEvent& e) override
    {
        const auto plot = getLocalBounds().toFloat().reduced(6.0f, 6.0f);
        const float laneH = plot.getHeight() / 12.0f;
        const int idx = std::clamp(static_cast<int>((e.position.y - plot.getY()) / laneH), 0, 11);
        const int pc = 11 - idx;
        if (auto* p = apvts.getParameter(core::id::tuneNoteOff(pc)))
            p->setValueNotifyingHost(p->convertTo0to1(0.0f));
        repaint();
    }

    void mouseUp(const juce::MouseEvent&) override { dragPc = -1; }

private:
    static constexpr size_t kMaxFrames = 140;

    void timerCallback() override
    {
        dsp::PitchFrame frame;
        bool updated = false;
        while (tuner.popPitchFrame(frame))
        {
            history.push_back(frame);
            if (history.size() > kMaxFrames) history.pop_front();
            updated = true;
        }
        if (updated) repaint();
    }

    juce::AudioProcessorValueTreeState& apvts;
    dsp::PitchTunerModule& tuner;
    std::deque<dsp::PitchFrame> history;
    float prevInY = 0.0f, prevTgtY = 0.0f;
    int dragPc = -1;
    float dragStartX = 0.0f;
    float dragStartOffset = 0.0f;
};

} // namespace voxachain::ui
