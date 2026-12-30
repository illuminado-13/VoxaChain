#pragma once

#include "DspUtils.h"
#include <juce_dsp/juce_dsp.h>
#include <array>

namespace voxachain::dsp
{

// 6 original analog-inspired vocal preamp color models
enum class PreampModel : int
{
    Tube610 = 0, // Warm even-harmonic tube richness
    Iron73,      // Classic transformer punch + warm low-mids
    Punch512,    // Fast crisp midrange forwardness
    Air250,      // Silky modern tube sheen
    FET76,       // Aggressive odd-harmonic edge
    Opto737,     // Smooth velvet vocal polish
    Count
};

inline const char* getPreampModelName(int idx) noexcept
{
    static constexpr const char* kNames[] = {
        "Tube 610", "Iron 73", "Punch 512", "Air 250", "FET 76", "Opto 737"
    };
    return kNames[std::clamp(idx, 0, static_cast<int>(PreampModel::Count) - 1)];
}

struct PreampParams
{
    bool enabled = true;
    PreampModel model = PreampModel::Iron73;
    float drive = 0.28f;      // 0..1
    float body = 0.0f;        // -1..+1 low-mid weight
    float bright = 0.0f;      // -1..+1 upper presence/air
    float outputDb = 0.0f;    // -12..+12 dB
    int oversamplingMode = 1; // 0 = 1x (Off), 1 = 2x, 2 = 4x (auto-forced to 1x in Low-Latency)
    bool lowLatency = false;
};

class PreampModule
{
public:
    void prepare(double sampleRate, int maxBlockSize = 1024)
    {
        sr = std::max(8000.0, sampleRate);
        const auto block = static_cast<size_t>(std::max(64, maxBlockSize));

        // Real-time polyphase IIR oversamplers (2x and 4x) for alias-free harmonic saturation
        os2x = std::make_unique<juce::dsp::Oversampling<float>>(
            2, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, false);
        os4x = std::make_unique<juce::dsp::Oversampling<float>>(
            2, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, false);
        os2x->initProcessing(block);
        os4x->initProcessing(block);

        dcL.prepare(sr);
        dcR.prepare(sr);
        driveSmooth.setTimeMs(12.0f, sr);
        bodySmooth.setTimeMs(15.0f, sr);
        brightSmooth.setTimeMs(15.0f, sr);
        outGainSmooth.setTimeMs(12.0f, sr);
        reset();
    }

    void reset() noexcept
    {
        if (os2x) os2x->reset();
        if (os4x) os4x->reset();
        dcL.reset();
        dcR.reset();
        bodyEq.reset();
        brightEq.reset();
        voicingEq.reset();
        prevModel = -1;
        prevBody = -99.0f;
        prevBright = -99.0f;
    }

    int getLatencySamples(const PreampParams& p) const noexcept
    {
        if (!p.enabled || p.lowLatency || p.oversamplingMode <= 0)
            return 0;
        if (p.oversamplingMode == 1 && os2x)
            return static_cast<int>(std::round(os2x->getLatencyInSamples()));
        if (p.oversamplingMode >= 2 && os4x)
            return static_cast<int>(std::round(os4x->getLatencyInSamples()));
        return 0;
    }

    void process(float* L, float* R, int numSamples, const PreampParams& p) noexcept
    {
        if (!p.enabled || numSamples <= 0)
            return;

        driveSmooth.setTarget(clampf(p.drive, 0.0f, 1.0f));
        bodySmooth.setTarget(clampf(p.body, -1.0f, 1.0f));
        brightSmooth.setTarget(clampf(p.bright, -1.0f, 1.0f));
        outGainSmooth.setTarget(dbToGain(clampf(p.outputDb, -12.0f, 12.0f)));

        const int modelIdx = static_cast<int>(p.model);
        if (modelIdx != prevModel)
        {
            prevModel = modelIdx;
            switch (p.model)
            {
                case PreampModel::Tube610:  voicingEq.setLowShelf(sr, 180.0, 1.4, 0.68); break;
                case PreampModel::Iron73:   voicingEq.setPeak(sr, 1550.0, 0.85, 1.1); break;
                case PreampModel::Punch512: voicingEq.setPeak(sr, 2850.0, 1.15, 1.3); break;
                case PreampModel::Air250:   voicingEq.setHighShelf(sr, 8800.0, 1.5, 0.68); break;
                case PreampModel::FET76:    voicingEq.setPeak(sr, 3800.0, 1.0, 1.4); break;
                case PreampModel::Opto737:  voicingEq.setPeak(sr, 430.0, 0.72, 0.8); break;
                default:                    voicingEq.setBypass(); break;
            }
        }

        if (std::abs(p.body - prevBody) > 0.002f)
        {
            prevBody = p.body;
            bodyEq.setLowShelf(sr, 210.0, p.body * 6.5, 0.72);
        }
        if (std::abs(p.bright - prevBright) > 0.002f)
        {
            prevBright = p.bright;
            brightEq.setHighShelf(sr, 6200.0, p.bright * 7.0, 0.70);
        }

        // Choose active oversampler (auto-bypass to 1x in Low-Latency tracking mode)
        const int effectiveOs = p.lowLatency ? 0 : std::clamp(p.oversamplingMode, 0, 2);
        juce::dsp::Oversampling<float>* activeOs =
            (effectiveOs == 1) ? os2x.get() : (effectiveOs == 2 ? os4x.get() : nullptr);

        // 1) Run non-linear saturation stage (oversampled when active)
        const float blockDrive = driveSmooth.target;
        const float driveGain = 1.0f + blockDrive * 4.8f;
        const float driveComp = 1.0f / std::sqrt(1.0f + blockDrive * 2.25f);

        if (activeOs != nullptr && numSamples <= 4096)
        {
            float* channels[2] = { L, R };
            juce::dsp::AudioBlock<float> block(channels, 2, static_cast<size_t>(numSamples));
            auto osBlock = activeOs->processSamplesUp(block);
            const size_t osN = osBlock.getNumSamples();
            float* osL = osBlock.getChannelPointer(0);
            float* osR = osBlock.getChannelPointer(1);

            for (size_t i = 0; i < osN; ++i)
            {
                osL[i] = sanitize(saturate(osL[i] * driveGain, p.model, blockDrive) * driveComp);
                osR[i] = sanitize(saturate(osR[i] * driveGain, p.model, blockDrive) * driveComp);
            }
            activeOs->processSamplesDown(block);
        }
        else
        {
            for (int i = 0; i < numSamples; ++i)
            {
                const float d = driveSmooth.next();
                const float g = 1.0f + d * 4.8f;
                const float comp = 1.0f / std::sqrt(1.0f + d * 2.25f);
                L[i] = sanitize(saturate(L[i] * g, p.model, d) * comp);
                R[i] = sanitize(saturate(R[i] * g, p.model, d) * comp);
            }
        }

        // Advance smoother if oversampling ran on target
        if (activeOs != nullptr)
        {
            for (int i = 0; i < numSamples; ++i)
                driveSmooth.next();
        }

        // 2) DC removal + voicing + BODY/BRIGHT tone + output trim
        for (int i = 0; i < numSamples; ++i)
        {
            const float outG = outGainSmooth.next();
            float sL = dcL.process(L[i]);
            float sR = dcR.process(R[i]);

            sL = brightEq.L.process(bodyEq.L.process(voicingEq.L.process(sL))) * outG;
            sR = brightEq.R.process(bodyEq.R.process(voicingEq.R.process(sR))) * outG;

            L[i] = sanitize(sL);
            R[i] = sanitize(sR);
        }
    }

private:
    static float saturate(float x, PreampModel model, float drive) noexcept
    {
        switch (model)
        {
            case PreampModel::Tube610:
            {
                // Asymmetric tube transfer (warm 2nd harmonic emphasis)
                const float bias = 0.16f * drive;
                return softClipTanh(x + bias) - std::tanh(bias);
            }
            case PreampModel::Iron73:
            {
                // Transformer core soft saturation with subtle even bump
                const float y = x * 1.08f;
                return softClipPade(y + 0.05f * drive * y * y) * 0.94f;
            }
            case PreampModel::Punch512:
            {
                // Tight op-amp punch
                const float k = 1.18f + drive * 0.55f;
                return std::atan(x * k) * (0.68f / std::max(0.6f, std::atan(k)));
            }
            case PreampModel::Air250:
            {
                // Gentle tube + harmonic shimmer
                const float bias = 0.09f * drive;
                const float s = softClipTanh(x * 0.92f + bias) - std::tanh(bias);
                return s + 0.05f * drive * (s * s * s);
            }
            case PreampModel::FET76:
            {
                // Grittier odd-harmonic FET edge
                const float y = clampf(x * 1.25f, -1.8f, 1.8f);
                return softClipTanh(y + 0.16f * y * y * y);
            }
            case PreampModel::Opto737:
            default:
            {
                // Smooth symmetric velvet curve
                return x / std::sqrt(1.0f + 0.55f * x * x);
            }
        }
    }

    double sr = 44100.0;
    std::unique_ptr<juce::dsp::Oversampling<float>> os2x;
    std::unique_ptr<juce::dsp::Oversampling<float>> os4x;
    DcBlocker dcL, dcR;
    StereoBiquad voicingEq, bodyEq, brightEq;
    SmoothedValue driveSmooth, bodySmooth, brightSmooth, outGainSmooth;
    int prevModel = -1;
    float prevBody = -99.0f;
    float prevBright = -99.0f;
};

} // namespace voxachain::dsp
