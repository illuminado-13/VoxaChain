#pragma once

#include "DspUtils.h"
#include <juce_dsp/juce_dsp.h>

namespace voxachain::dsp
{

// 5 selectable air sheen frequencies matching modern vocal exciter workflow
inline double airFreqFromIndex(int idx) noexcept
{
    static constexpr double kFreqs[] = { 2500.0, 5000.0, 10000.0, 20000.0, 40000.0 };
    return kFreqs[std::clamp(idx, 0, 4)];
}

inline const char* airFreqLabel(int idx) noexcept
{
    static constexpr const char* kLabels[] = { "2.5k", "5k", "10k", "20k", "40k" };
    return kLabels[std::clamp(idx, 0, 4)];
}

struct AirParams
{
    bool enabled = true;
    int freqIndex = 2;     // 0=2.5k, 1=5k, 2=10k, 3=20k, 4=40k
    float amount = 0.22f;  // 0..1 sheen + alias-free harmonic lift
    bool lowLatency = false;
};

class AirModule
{
public:
    void prepare(double sampleRate, int maxBlockSize = 1024)
    {
        sr = std::max(8000.0, sampleRate);
        os2x = std::make_unique<juce::dsp::Oversampling<float>>(
            2, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, false);
        os2x->initProcessing(static_cast<size_t>(std::max(64, maxBlockSize)));
        amtSmooth.setTimeMs(15.0f, sr);
        excScratchL.assign(static_cast<size_t>(std::max(64, maxBlockSize)), 0.0f);
        excScratchR.assign(static_cast<size_t>(std::max(64, maxBlockSize)), 0.0f);
        reset();
    }

    void reset() noexcept
    {
        if (os2x) os2x->reset();
        shelfEq.reset();
        bandHp.reset();
        prevFreqIdx = -1;
        prevAmount = -99.0f;
        amtSmooth.reset(0.0f);
        hfEnv = 0.0f;
    }

    void process(float* L, float* R, int numSamples, const AirParams& p) noexcept
    {
        amtSmooth.setTarget(p.enabled ? clampf(p.amount, 0.0f, 1.0f) : 0.0f);
        if (!p.enabled && amtSmooth.current < 0.0005f)
            return;

        if (numSamples > static_cast<int>(excScratchL.size()))
            return;

        const double targetFreq = airFreqFromIndex(p.freqIndex);
        const double effectiveShelfFreq = std::min(targetFreq, sr * 0.43);

        if (p.freqIndex != prevFreqIdx || std::abs(p.amount - prevAmount) > 0.005f)
        {
            prevFreqIdx = p.freqIndex;
            prevAmount = p.amount;
            const double gainDb = static_cast<double>(p.amount) * (p.freqIndex >= 3 ? 11.5 : 8.5);
            const double shelfQ = p.freqIndex >= 3 ? 0.45 : 0.62;
            shelfEq.setHighShelf(sr, effectiveShelfFreq * (p.freqIndex >= 3 ? 0.62 : 1.0), gainDb, shelfQ);
            bandHp.setHighPass(sr, std::min(targetFreq * 0.55, sr * 0.35), 0.7071);
        }

        // High-band extraction for silky harmonic exciter
        for (int i = 0; i < numSamples; ++i)
        {
            excScratchL[static_cast<size_t>(i)] = bandHp.L.process(L[i]);
            excScratchR[static_cast<size_t>(i)] = bandHp.R.process(R[i]);
        }

        // 2x oversampled harmonic excitation removes digital aliasing fizz on 10k/20k/40k
        if (os2x && !p.lowLatency && numSamples <= 4096)
        {
            float* chs[2] = { excScratchL.data(), excScratchR.data() };
            juce::dsp::AudioBlock<float> blk(chs, 2, static_cast<size_t>(numSamples));
            auto osBlk = os2x->processSamplesUp(blk);
            float* oL = osBlk.getChannelPointer(0);
            float* oR = osBlk.getChannelPointer(1);
            const size_t osN = osBlk.getNumSamples();
            for (size_t i = 0; i < osN; ++i)
            {
                const float xL = oL[i];
                const float xR = oR[i];
                oL[i] = sanitize((softClipTanh(xL * 2.15f) - xL) * 0.17f);
                oR[i] = sanitize((softClipTanh(xR * 2.15f) - xR) * 0.17f);
            }
            os2x->processSamplesDown(blk);
        }
        else
        {
            for (int i = 0; i < numSamples; ++i)
            {
                const float xL = excScratchL[static_cast<size_t>(i)];
                const float xR = excScratchR[static_cast<size_t>(i)];
                excScratchL[static_cast<size_t>(i)] = sanitize((softClipTanh(xL * 2.15f) - xL) * 0.15f);
                excScratchR[static_cast<size_t>(i)] = sanitize((softClipTanh(xR * 2.15f) - xR) * 0.15f);
            }
        }

        // Dynamic sibilance ceiling keeps air silky even on bright vocal takes
        const float attC = static_cast<float>(std::exp(-1.0 / std::max(1.0, sr * 0.002)));
        const float relC = static_cast<float>(std::exp(-1.0 / std::max(1.0, sr * 0.055)));

        for (int i = 0; i < numSamples; ++i)
        {
            const float a = amtSmooth.next();
            const float eL = excScratchL[static_cast<size_t>(i)];
            const float eR = excScratchR[static_cast<size_t>(i)];
            const float det = std::max(std::abs(eL), std::abs(eR));
            const float c = det > hfEnv ? attC : relC;
            hfEnv = c * hfEnv + (1.0f - c) * det;
            const float dynCeiling = 1.0f / (1.0f + hfEnv * 4.0f);

            const float wetL = shelfEq.L.process(L[i]) + eL * a * dynCeiling;
            const float wetR = shelfEq.R.process(R[i]) + eR * a * dynCeiling;

            L[i] = sanitize(L[i] * (1.0f - a) + wetL * a);
            R[i] = sanitize(R[i] * (1.0f - a) + wetR * a);
        }
    }

private:
    double sr = 44100.0;
    std::unique_ptr<juce::dsp::Oversampling<float>> os2x;
    StereoBiquad shelfEq;
    StereoBiquad bandHp;
    SmoothedValue amtSmooth;
    std::vector<float> excScratchL, excScratchR;
    int prevFreqIdx = -1;
    float prevAmount = -99.0f;
    float hfEnv = 0.0f;
};

} // namespace voxachain::dsp
