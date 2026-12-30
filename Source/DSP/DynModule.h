#pragma once

#include "DspUtils.h"
#include <juce_dsp/juce_dsp.h>
#include <atomic>

namespace voxachain::dsp
{

enum class CompCharacter : int
{
    ZCurve = 0, // Balanced urban vocal glue (hybrid RMS/Peak + auto-release)
    Punch,      // Fast FET-like peak smack
    Clean,      // Smooth transparent RMS leveling + auto-release
    Count
};

inline const char* getCompCharacterName(int idx) noexcept
{
    static constexpr const char* kNames[] = { "Z-Curve", "Punch", "Clean" };
    return kNames[std::clamp(idx, 0, 2)];
}

struct DynParams
{
    bool enabled = true;
    CompCharacter character = CompCharacter::ZCurve;
    float compAmount = 0.42f;
    float attackMs = 8.0f;
    float releaseMs = 110.0f;
    float makeupDb = 2.0f;
    float tape = 0.18f;
    float color = 0.12f;
    float deEssAmount = 0.30f;
    float deEssFreqHz = 5600.0f;
    float gateThreshDb = -52.0f;
    float gateAmount = 0.0f;
    bool lowLatency = false;
};

class DynModule
{
public:
    void prepare(double sampleRate, int maxBlockSize = 1024)
    {
        sr = std::max(8000.0, sampleRate);
        tapeOs = std::make_unique<juce::dsp::Oversampling<float>>(
            2, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, false);
        tapeOs->initProcessing(static_cast<size_t>(std::max(64, maxBlockSize)));
        makeupSmooth.setTimeMs(12.0f, sr);
        reset();
    }

    void reset() noexcept
    {
        if (tapeOs) tapeOs->reset();
        compEnv = 0.0f;
        rmsEnvSq = 0.0f;
        deEssEnv = 0.0f;
        gateEnv = 0.0f;
        gateGain = 1.0f;
        deEssBand.reset();
        tapeLp.reset();
        colorTilt.reset();
        grDbAtomic.store(0.0f, std::memory_order_relaxed);
        deEssGrAtomic.store(0.0f, std::memory_order_relaxed);
        gateClosedAtomic.store(false, std::memory_order_relaxed);
    }

    void process(float* L, float* R, int numSamples, const DynParams& p) noexcept
    {
        if (!p.enabled || numSamples <= 0)
        {
            grDbAtomic.store(0.0f, std::memory_order_relaxed);
            deEssGrAtomic.store(0.0f, std::memory_order_relaxed);
            gateClosedAtomic.store(false, std::memory_order_relaxed);
            return;
        }

        float threshDb = -10.0f - p.compAmount * 24.0f;
        float ratio = 2.0f + p.compAmount * 5.0f;
        float kneeDb = 6.0f;
        float attMs = p.attackMs;
        float baseRelMs = p.releaseMs;
        float rmsBlend = 0.35f; // 0 = pure peak, 1 = pure RMS
        bool autoRelease = false;

        switch (p.character)
        {
            case CompCharacter::Punch:
                ratio = 3.6f + p.compAmount * 6.4f;
                kneeDb = 2.2f;
                attMs = std::max(0.5f, p.attackMs * 0.6f);
                baseRelMs = std::max(25.0f, p.releaseMs * 0.72f);
                rmsBlend = 0.10f;
                break;
            case CompCharacter::Clean:
                ratio = 1.6f + p.compAmount * 3.0f;
                kneeDb = 10.5f;
                rmsBlend = 0.68f;
                autoRelease = true;
                break;
            case CompCharacter::ZCurve:
            default:
                ratio = 2.5f + p.compAmount * 4.5f;
                kneeDb = 6.5f;
                rmsBlend = 0.38f;
                autoRelease = true;
                break;
        }

        const float attC = static_cast<float>(std::exp(-1.0 / std::max(1.0, sr * attMs * 0.001)));
        const float rmsC = static_cast<float>(std::exp(-1.0 / std::max(1.0, sr * 0.014)));
        const float deAttC = static_cast<float>(std::exp(-1.0 / std::max(1.0, sr * 0.0012)));
        const float deRelC = static_cast<float>(std::exp(-1.0 / std::max(1.0, sr * 0.045)));
        const float gateAttC = static_cast<float>(std::exp(-1.0 / std::max(1.0, sr * 0.002)));
        const float gateRelC = static_cast<float>(std::exp(-1.0 / std::max(1.0, sr * 0.095)));

        deEssBand.setBandPass(sr, clampf(p.deEssFreqHz, 3000.0f, 8000.0f), 2.1);
        tapeLp.setLowPass(sr, 16800.0 - p.tape * 4400.0, 0.7);
        colorTilt.setPeak(sr, 1950.0, 0.7, p.color * 3.4);
        makeupSmooth.setTarget(dbToGain(clampf(p.makeupDb, -6.0f, 18.0f)));

        float maxGrDb = 0.0f;
        float maxDeGrDb = 0.0f;
        float minGateGain = 1.0f;

        for (int i = 0; i < numSamples; ++i)
        {
            float sL = L[i];
            float sR = R[i];

            // 1) Vocal Gate with smooth hysteresis
            if (p.gateAmount > 0.01f)
            {
                const float det = std::max(std::abs(sL), std::abs(sR));
                const float gc = det > gateEnv ? gateAttC : gateRelC;
                gateEnv = gc * gateEnv + (1.0f - gc) * det;
                const float envDb = gainToDb(gateEnv);
                const float openTarget = envDb >= p.gateThreshDb
                    ? 1.0f
                    : dbToGain(std::max(-38.0f, (envDb - p.gateThreshDb) * (1.5f + p.gateAmount * 2.5f)));
                const float gg = openTarget > gateGain ? gateAttC : gateRelC;
                gateGain = gg * gateGain + (1.0f - gg) * openTarget;
                const float effGate = 1.0f - p.gateAmount * (1.0f - gateGain);
                sL *= effGate;
                sR *= effGate;
                minGateGain = std::min(minGateGain, effGate);
            }

            // 2) Hybrid RMS + Peak Soft-Knee Compressor with optional auto-release
            const float peakDet = std::max(std::abs(sL), std::abs(sR));
            const float sq = 0.5f * (sL * sL + sR * sR);
            rmsEnvSq = rmsC * rmsEnvSq + (1.0f - rmsC) * sq;
            const float rmsDet = std::sqrt(std::max(rmsEnvSq, 0.0f));
            const float detMix = peakDet * (1.0f - rmsBlend) + rmsDet * rmsBlend;

            float effRelMs = baseRelMs;
            if (autoRelease)
            {
                const float crest = clampf((compEnv - rmsDet) * 3.0f, 0.0f, 1.0f);
                effRelMs = baseRelMs * (1.35f - 0.65f * crest); // faster recovery on transients, smooth on sustained notes
            }
            const float relC = static_cast<float>(std::exp(-1.0 / std::max(1.0, sr * effRelMs * 0.001)));
            const float cCoeff = detMix > compEnv ? attC : relC;
            compEnv = cCoeff * compEnv + (1.0f - cCoeff) * detMix;

            float grDb = 0.0f;
            if (p.compAmount > 0.005f)
            {
                const float inDb = gainToDb(compEnv);
                const float over = inDb - threshDb;
                if (2.0f * over > kneeDb)
                    grDb = over * (1.0f - 1.0f / ratio);
                else if (2.0f * std::abs(over) <= kneeDb)
                {
                    const float x = over + kneeDb * 0.5f;
                    grDb = (1.0f - 1.0f / ratio) * (x * x) / (2.0f * kneeDb);
                }
                const float g = dbToGain(-grDb);
                sL *= g;
                sR *= g;
                maxGrDb = std::max(maxGrDb, grDb);
            }

            // 3) Split-band De-Esser (3 kHz - 8 kHz)
            if (p.deEssAmount > 0.01f)
            {
                const float sibL = deEssBand.L.process(sL);
                const float sibR = deEssBand.R.process(sR);
                const float sibDet = std::max(std::abs(sibL), std::abs(sibR));
                const float dc = sibDet > deEssEnv ? deAttC : deRelC;
                deEssEnv = dc * deEssEnv + (1.0f - dc) * sibDet;
                const float sibDb = gainToDb(deEssEnv);
                const float deThresh = -16.0f - p.deEssAmount * 22.0f;
                if (sibDb > deThresh)
                {
                    const float duckDb = std::min(12.0f, (sibDb - deThresh) * (0.45f + p.deEssAmount * 0.45f));
                    const float duckG = dbToGain(-duckDb);
                    sL = (sL - sibL) + sibL * duckG;
                    sR = (sR - sibR) + sibR * duckG;
                    maxDeGrDb = std::max(maxDeGrDb, duckDb);
                }
            }

            L[i] = sanitize(sL);
            R[i] = sanitize(sR);
        }

        // 4) 2x Oversampled Z-Tape Saturation (warm, zero digital hash)
        if (p.tape > 0.01f)
        {
            const float drive = 1.0f + p.tape * 2.25f;
            const float compG = 1.0f / std::sqrt(drive);
            if (tapeOs && !p.lowLatency && numSamples <= 4096)
            {
                float* chs[2] = { L, R };
                juce::dsp::AudioBlock<float> blk(chs, 2, static_cast<size_t>(numSamples));
                auto osBlk = tapeOs->processSamplesUp(blk);
                float* oL = osBlk.getChannelPointer(0);
                float* oR = osBlk.getChannelPointer(1);
                const size_t osN = osBlk.getNumSamples();
                for (size_t i = 0; i < osN; ++i)
                {
                    oL[i] = sanitize(softClipPade(oL[i] * drive) * compG);
                    oR[i] = sanitize(softClipPade(oR[i] * drive) * compG);
                }
                tapeOs->processSamplesDown(blk);
            }
            else
            {
                for (int i = 0; i < numSamples; ++i)
                {
                    L[i] = sanitize(softClipPade(L[i] * drive) * compG);
                    R[i] = sanitize(softClipPade(R[i] * drive) * compG);
                }
            }
            for (int i = 0; i < numSamples; ++i)
            {
                L[i] = tapeLp.L.process(L[i]);
                R[i] = tapeLp.R.process(R[i]);
            }
        }

        // 5) Harmonic Color Tilt + Makeup Gain
        for (int i = 0; i < numSamples; ++i)
        {
            float sL = L[i];
            float sR = R[i];
            if (p.color > 0.01f)
            {
                sL = colorTilt.L.process(sL);
                sR = colorTilt.R.process(sR);
            }
            const float mu = makeupSmooth.next();
            L[i] = sanitize(sL * mu);
            R[i] = sanitize(sR * mu);
        }

        const float prevGr = grDbAtomic.load(std::memory_order_relaxed);
        grDbAtomic.store(maxGrDb > prevGr ? maxGrDb : prevGr * 0.85f + maxGrDb * 0.15f, std::memory_order_relaxed);
        const float prevDe = deEssGrAtomic.load(std::memory_order_relaxed);
        deEssGrAtomic.store(maxDeGrDb > prevDe ? maxDeGrDb : prevDe * 0.82f + maxDeGrDb * 0.18f, std::memory_order_relaxed);
        gateClosedAtomic.store(p.gateAmount > 0.01f && minGateGain < 0.72f, std::memory_order_relaxed);
    }

    float getGainReductionDb() const noexcept { return grDbAtomic.load(std::memory_order_relaxed); }
    float getDeEssReductionDb() const noexcept { return deEssGrAtomic.load(std::memory_order_relaxed); }
    bool isGateClosed() const noexcept { return gateClosedAtomic.load(std::memory_order_relaxed); }

private:
    double sr = 44100.0;
    std::unique_ptr<juce::dsp::Oversampling<float>> tapeOs;
    float compEnv = 0.0f;
    float rmsEnvSq = 0.0f;
    float deEssEnv = 0.0f;
    float gateEnv = 0.0f;
    float gateGain = 1.0f;
    StereoBiquad deEssBand, tapeLp, colorTilt;
    SmoothedValue makeupSmooth;
    std::atomic<float> grDbAtomic { 0.0f };
    std::atomic<float> deEssGrAtomic { 0.0f };
    std::atomic<bool> gateClosedAtomic { false };
};

} // namespace voxachain::dsp
