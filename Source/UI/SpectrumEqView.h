#pragma once

#include "Core/Parameters.h"
#include "DSP/VoxEQModule.h"
#include "LookAndFeel.h"
#include <juce_dsp/juce_dsp.h>
#include <array>

namespace voxachain::ui
{

// Interactive Graphic EQ overlaid on real-time FFT spectrum analyzer:
// - Click empty space: add band (up to 8)
// - Drag node: adjust Hz & dB
// - Mouse wheel over node: adjust Q width
// - Right-click & hold node: solo/audition exact frequency band!
// - Double-click node: remove band
class SpectrumEqView : public juce::Component, private juce::Timer
{
public:
    SpectrumEqView(juce::AudioProcessorValueTreeState& state, dsp::VoxEQModule& eqRef)
        : apvts(state), eqModule(eqRef), fft(kFftOrder),
          window(kFftSize, juce::dsp::WindowingFunction<float>::hann)
    {
        startTimerHz(30);
    }

    ~SpectrumEqView() override
    {
        eqModule.setSoloBand(-1);
        stopTimer();
    }

    void paint(juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        juce::ColourGradient bg(Palette::bgDark.brighter(0.03f), r.getX(), r.getY(),
                                Palette::bgDark, r.getX(), r.getBottom(), false);
        g.setGradientFill(bg);
        g.fillRoundedRectangle(r, 8.0f);
        g.setColour(Palette::border);
        g.drawRoundedRectangle(r, 8.0f, 1.0f);

        const auto plot = r.reduced(10.0f, 10.0f);
        const double sr = std::max(8000.0, eqModule.getSampleRate());

        // Frequency grid (log scale 20 Hz - 20 kHz)
        static constexpr float kGridFreqs[] = { 30.f, 60.f, 120.f, 250.f, 500.f, 1000.f, 2000.f, 4000.f, 8000.f, 16000.f };
        g.setFont(juce::FontOptions(9.0f));
        for (float f : kGridFreqs)
        {
            const float x = freqToX(f, plot);
            g.setColour(Palette::border.withAlpha(0.32f));
            g.drawVerticalLine(static_cast<int>(x), plot.getY(), plot.getBottom());
            g.setColour(Palette::textMuted.withAlpha(0.68f));
            const juce::String lbl = f >= 1000.f ? (juce::String(static_cast<int>(f / 1000.f)) + "k") : juce::String(static_cast<int>(f));
            g.drawText(lbl, static_cast<int>(x) - 16, static_cast<int>(plot.getBottom()) - 12, 32, 11, juce::Justification::centred);
        }

        static constexpr float kGridDb[] = { -12.f, -6.f, 0.f, 6.f, 12.f };
        for (float db : kGridDb)
        {
            const float y = dbToY(db, plot);
            g.setColour(db == 0.f ? Palette::borderGlow.withAlpha(0.7f) : Palette::border.withAlpha(0.24f));
            g.drawHorizontalLine(static_cast<int>(y), plot.getX(), plot.getRight());
        }

        // 1) Multi-stop gradient live FFT Spectrum using real sample rate
        juce::Path specPath;
        specPath.startNewSubPath(plot.getX(), plot.getBottom());
        constexpr int numBins = kFftSize / 2;
        for (int i = 1; i < numBins; ++i)
        {
            const float f = (static_cast<float>(i) * static_cast<float>(sr)) / static_cast<float>(kFftSize);
            if (f < 20.0f || f > 20000.0f) continue;
            const float x = freqToX(f, plot);
            const float normMag = std::clamp((smoothedSpec[static_cast<size_t>(i)] + 84.0f) / 84.0f, 0.0f, 1.0f);
            specPath.lineTo(x, plot.getBottom() - normMag * plot.getHeight());
        }
        specPath.lineTo(plot.getRight(), plot.getBottom());
        specPath.closeSubPath();

        juce::ColourGradient specGrad(Palette::accentBlue.withAlpha(0.32f), plot.getX(), plot.getY(),
                                      Palette::accentCyan.withAlpha(0.03f), plot.getX(), plot.getBottom(), false);
        g.setGradientFill(specGrad);
        g.fillPath(specPath);
        g.setColour(Palette::accentBlue.withAlpha(0.55f));
        g.strokePath(specPath, juce::PathStrokeType(1.1f));

        // 2) Combined EQ magnitude curve with subtle glow halo
        const auto eqParams = core::readChainParams(apvts).eq;
        juce::Path eqPath, eqFill;
        const int steps = std::max(64, static_cast<int>(plot.getWidth()));
        for (int i = 0; i <= steps; ++i)
        {
            const float x = plot.getX() + (static_cast<float>(i) / static_cast<float>(steps)) * plot.getWidth();
            const float f = xToFreq(x, plot);
            const float db = dsp::VoxEQModule::computeTotalMagnitudeDb(eqParams, f, sr);
            const float y = dbToY(std::clamp(db, -15.0f, 15.0f), plot);
            if (i == 0)
            {
                eqPath.startNewSubPath(x, y);
                eqFill.startNewSubPath(x, dbToY(0.0f, plot));
                eqFill.lineTo(x, y);
            }
            else
            {
                eqPath.lineTo(x, y);
                eqFill.lineTo(x, y);
            }
        }
        eqFill.lineTo(plot.getRight(), dbToY(0.0f, plot));
        eqFill.closeSubPath();
        g.setColour(Palette::accentCyan.withAlpha(0.12f));
        g.fillPath(eqFill);
        g.setColour(Palette::accentCyan.withAlpha(0.26f));
        g.strokePath(eqPath, juce::PathStrokeType(4.5f));
        g.setColour(Palette::accentCyan);
        g.strokePath(eqPath, juce::PathStrokeType(2.0f));

        // 3) Graphic EQ nodes (highlighting solo'd band in amber glow)
        const int soloIdx = eqModule.getSoloBand();
        for (int i = 0; i < dsp::kMaxGraphicEqBands; ++i)
        {
            const auto& gb = eqParams.graphicBands[static_cast<size_t>(i)];
            if (!gb.active) continue;
            const float x = freqToX(gb.freqHz, plot);
            const float y = dbToY(gb.gainDb, plot);
            const bool isSolo = (i == soloIdx);
            const bool hot = (i == dragBand || i == hoverBand || isSolo);
            const float rad = hot ? 7.5f : 5.5f;

            if (hot)
            {
                g.setColour((isSolo ? Palette::accentCoral : Palette::accentAmber).withAlpha(0.28f));
                g.fillEllipse(x - rad * 2.0f, y - rad * 2.0f, rad * 4.0f, rad * 4.0f);
            }
            g.setColour(isSolo ? Palette::accentCoral : (hot ? Palette::accentAmber : Palette::accentCyan));
            g.fillEllipse(x - rad, y - rad, rad * 2.0f, rad * 2.0f);
            g.setColour(Palette::bgDark);
            g.drawEllipse(x - rad, y - rad, rad * 2.0f, rad * 2.0f, 1.5f);
        }

        // 4) Hover / Solo readout badge
        if (hoverBand >= 0 && hoverBand < dsp::kMaxGraphicEqBands && eqParams.graphicBands[static_cast<size_t>(hoverBand)].active)
        {
            const auto& gb = eqParams.graphicBands[static_cast<size_t>(hoverBand)];
            const juce::String prefix = (soloIdx == hoverBand) ? "SOLO  " : "";
            const juce::String txt = prefix + juce::String(juce::roundToInt(gb.freqHz)) + " Hz  |  "
                + juce::String(gb.gainDb, 1) + " dB  |  Q " + juce::String(gb.q, 2);
            const auto badge = plot.withWidth(220.0f).withHeight(20.0f).withX(plot.getRight() - 224.0f).withY(plot.getY() + 2.0f);
            g.setColour(Palette::bgCard.withAlpha(0.95f));
            g.fillRoundedRectangle(badge, 4.5f);
            g.setColour(soloIdx == hoverBand ? Palette::accentCoral : Palette::borderGlow);
            g.drawRoundedRectangle(badge, 4.5f, 1.0f);
            g.setColour(Palette::textPrimary);
            g.setFont(juce::FontOptions(10.0f, juce::Font::bold));
            g.drawText(txt, badge, juce::Justification::centred);
        }
        else
        {
            g.setColour(Palette::textMuted.withAlpha(0.62f));
            g.setFont(juce::FontOptions(9.0f));
            g.drawText("Click: +Band  |  Right-hold: Solo  |  Wheel: Q  |  Dbl-click: Remove", plot.withHeight(13.0f), juce::Justification::centredLeft);
        }
    }

    void mouseDown(const juce::MouseEvent& e) override
    {
        const auto plot = getLocalBounds().toFloat().reduced(10.0f, 10.0f);
        const int hit = findBandAt(e.position, plot);
        if (hit >= 0)
        {
            hoverBand = hit;
            if (e.mods.isRightButtonDown())
            {
                eqModule.setSoloBand(hit);
                repaint();
                return;
            }
            dragBand = hit;
            return;
        }

        if (e.mods.isRightButtonDown())
            return;

        const auto eqParams = core::readChainParams(apvts).eq;
        for (int i = 0; i < dsp::kMaxGraphicEqBands; ++i)
        {
            if (!eqParams.graphicBands[static_cast<size_t>(i)].active)
            {
                setParamValue(core::id::gBandActive(i), 1.0f);
                setParamValue(core::id::gBandFreq(i), std::clamp(xToFreq(e.position.x, plot), 20.0f, 20000.0f));
                setParamValue(core::id::gBandGain(i), std::clamp(yToDb(e.position.y, plot), -15.0f, 15.0f));
                setParamValue(core::id::gBandQ(i), 1.4f);
                dragBand = i;
                hoverBand = i;
                repaint();
                break;
            }
        }
    }

    void mouseDrag(const juce::MouseEvent& e) override
    {
        if (dragBand < 0) return;
        const auto plot = getLocalBounds().toFloat().reduced(10.0f, 10.0f);
        setParamValue(core::id::gBandFreq(dragBand), std::clamp(xToFreq(e.position.x, plot), 20.0f, 20000.0f));
        setParamValue(core::id::gBandGain(dragBand), std::clamp(yToDb(e.position.y, plot), -15.0f, 15.0f));
        repaint();
    }

    void mouseUp(const juce::MouseEvent&) override
    {
        dragBand = -1;
        eqModule.setSoloBand(-1);
        repaint();
    }

    void mouseMove(const juce::MouseEvent& e) override
    {
        const auto plot = getLocalBounds().toFloat().reduced(10.0f, 10.0f);
        const int prev = hoverBand;
        hoverBand = findBandAt(e.position, plot);
        if (hoverBand != prev)
            repaint();
    }

    void mouseDoubleClick(const juce::MouseEvent& e) override
    {
        const auto plot = getLocalBounds().toFloat().reduced(10.0f, 10.0f);
        const int hit = findBandAt(e.position, plot);
        if (hit >= 0)
        {
            setParamValue(core::id::gBandActive(hit), 0.0f);
            setParamValue(core::id::gBandGain(hit), 0.0f);
            dragBand = -1;
            hoverBand = -1;
            eqModule.setSoloBand(-1);
            repaint();
        }
    }

    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override
    {
        const auto plot = getLocalBounds().toFloat().reduced(10.0f, 10.0f);
        const int hit = findBandAt(e.position, plot);
        if (hit >= 0)
        {
            const auto eqParams = core::readChainParams(apvts).eq;
            const float curQ = eqParams.graphicBands[static_cast<size_t>(hit)].q;
            setParamValue(core::id::gBandQ(hit), std::clamp(curQ + wheel.deltaY * 1.4f, 0.3f, 10.0f));
            hoverBand = hit;
            repaint();
        }
    }

private:
    static constexpr int kFftOrder = 10;
    static constexpr int kFftSize = 1 << kFftOrder;

    void timerCallback() override
    {
        std::array<float, kFftSize> timeBuf {};
        eqModule.copySpectrumWindow(timeBuf.data(), kFftSize);
        window.multiplyWithWindowingTable(timeBuf.data(), kFftSize);

        std::array<float, kFftSize * 2> fftData {};
        for (int i = 0; i < kFftSize; ++i)
            fftData[static_cast<size_t>(i)] = timeBuf[static_cast<size_t>(i)];

        fft.performFrequencyOnlyForwardTransform(fftData.data());

        for (int i = 0; i < kFftSize / 2; ++i)
        {
            const float mag = fftData[static_cast<size_t>(i)] / static_cast<float>(kFftSize * 0.5f);
            const float db = dsp::clampf(dsp::gainToDb(mag), -90.0f, 0.0f);
            auto& s = smoothedSpec[static_cast<size_t>(i)];
            s = db > s ? (s * 0.45f + db * 0.55f) : (s * 0.84f + db * 0.16f);
        }
        repaint();
    }

    int findBandAt(juce::Point<float> pt, juce::Rectangle<float> plot) const
    {
        const auto eqParams = core::readChainParams(apvts).eq;
        int best = -1;
        float bestDist = 14.0f;
        for (int i = 0; i < dsp::kMaxGraphicEqBands; ++i)
        {
            const auto& gb = eqParams.graphicBands[static_cast<size_t>(i)];
            if (!gb.active) continue;
            const float d = pt.getDistanceFrom({ freqToX(gb.freqHz, plot), dbToY(gb.gainDb, plot) });
            if (d < bestDist) { bestDist = d; best = i; }
        }
        return best;
    }

    void setParamValue(const juce::String& pid, float value)
    {
        if (auto* p = apvts.getParameter(pid))
            p->setValueNotifyingHost(std::clamp(p->convertTo0to1(value), 0.0f, 1.0f));
    }

    static float freqToX(float freqHz, juce::Rectangle<float> plot) noexcept
    {
        return plot.getX() + (std::log10(std::clamp(freqHz, 20.0f, 20000.0f) / 20.0f) / 3.0f) * plot.getWidth();
    }
    static float xToFreq(float x, juce::Rectangle<float> plot) noexcept
    {
        return 20.0f * std::pow(10.0f, std::clamp((x - plot.getX()) / std::max(1.0f, plot.getWidth()), 0.0f, 1.0f) * 3.0f);
    }
    static float dbToY(float db, juce::Rectangle<float> plot) noexcept
    {
        return plot.getBottom() - ((std::clamp(db, -15.0f, 15.0f) + 15.0f) / 30.0f) * plot.getHeight();
    }
    static float yToDb(float y, juce::Rectangle<float> plot) noexcept
    {
        return std::clamp((plot.getBottom() - y) / std::max(1.0f, plot.getHeight()), 0.0f, 1.0f) * 30.0f - 15.0f;
    }

    juce::AudioProcessorValueTreeState& apvts;
    dsp::VoxEQModule& eqModule;
    juce::dsp::FFT fft;
    juce::dsp::WindowingFunction<float> window;
    std::array<float, kFftSize / 2> smoothedSpec {};
    int dragBand = -1;
    int hoverBand = -1;
};

} // namespace voxachain::ui
