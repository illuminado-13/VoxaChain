#pragma once

#include "AirModule.h"
#include "DynModule.h"
#include "FlavorModule.h"
#include "HarmonyModule.h"
#include "PitchTunerModule.h"
#include "PreampModule.h"
#include "SpaceModule.h"
#include "VoxEQModule.h"
#include <atomic>

namespace voxachain::dsp
{

struct ChainParams
{
    bool bypass = false;
    bool lowLatency = false;
    float inputGainDb = 0.0f;
    float outputGainDb = 0.0f;
    bool softLimiter = true;

    PitchTunerParams tune;
    HarmonyParams harmony;
    PreampParams preamp;
    AirParams air;
    VoxEqParams eq;
    DynParams dyn;
    FlavorParams flavor;
    SpaceParams space;
};

class VocalChainEngine
{
public:
    void prepare(double sampleRate, int maxBlockSize)
    {
        sr = std::max(8000.0, sampleRate);
        const int sz = std::max(64, maxBlockSize);
        tuner.prepare(sr, sz);
        tuner.reserveScratch(sz);
        harmony.prepare(sr, sz);
        preamp.prepare(sr, sz);
        air.prepare(sr, sz);
        eq.prepare(sr);
        dyn.prepare(sr, sz);
        flavor.prepare(sr, sz);
        space.prepare(sr);
        inGainSmooth.setTimeMs(8.0f, sr);
        outGainSmooth.setTimeMs(8.0f, sr);
        reset();
    }

    void reset() noexcept
    {
        tuner.reset();
        harmony.reset();
        preamp.reset();
        air.reset();
        eq.reset();
        dyn.reset();
        flavor.reset();
        space.reset();
        inPeakDb.store(-60.0f, std::memory_order_relaxed);
        inRmsDb.store(-60.0f, std::memory_order_relaxed);
        outPeakDb.store(-60.0f, std::memory_order_relaxed);
        outRmsDb.store(-60.0f, std::memory_order_relaxed);
        clippedFlag.store(false, std::memory_order_relaxed);
    }

    int getLatencySamples(const ChainParams& p) const noexcept
    {
        if (p.bypass)
            return 0;
        const bool ll = p.lowLatency || p.tune.lowLatency;
        int total = 0;
        if (p.tune.enabled)
            total += tuner.getLatencySamples(ll);
        if (p.preamp.enabled)
        {
            PreampParams pp = p.preamp;
            pp.lowLatency = ll;
            total += preamp.getLatencySamples(pp);
        }
        return total;
    }

    double getSampleRate() const noexcept { return sr; }

    void processBlock(float* L, float* R, int numSamples, const ChainParams& p) noexcept
    {
        if (numSamples <= 0)
            return;

        // Input gain + Peak/RMS metering
        inGainSmooth.setTarget(dbToGain(clampf(p.inputGainDb, -24.0f, 24.0f)));
        float inPeak = 0.0f;
        double inSq = 0.0;
        for (int i = 0; i < numSamples; ++i)
        {
            const float g = inGainSmooth.next();
            L[i] = sanitize(L[i] * g);
            R[i] = sanitize(R[i] * g);
            const float pk = std::max(std::abs(L[i]), std::abs(R[i]));
            inPeak = std::max(inPeak, pk);
            inSq += 0.5 * (L[i] * L[i] + R[i] * R[i]);
        }
        updateDb(inPeakDb, inPeak);
        updateDb(inRmsDb, static_cast<float>(std::sqrt(inSq / std::max(1, numSamples))));

        if (p.bypass)
        {
            updateDb(outPeakDb, inPeak);
            updateDb(outRmsDb, static_cast<float>(std::sqrt(inSq / std::max(1, numSamples))));
            return;
        }

        const bool masterLL = p.lowLatency || p.tune.lowLatency;

        // Step 0: Pre-FX pitch analysis (immune to preamp/EQ tone changes)
        tuner.analyzePreFx(L, R, numSamples, p.tune.voiceType);

        PitchTunerParams tuneP = p.tune;
        tuneP.lowLatency = masterLL;
        HarmonyParams harmP = p.harmony;
        harmP.lowLatency = masterLL;
        harmP.keyRoot = p.tune.keyRoot;
        harmP.scale = p.tune.scale;
        PreampParams preP = p.preamp;
        preP.lowLatency = masterLL;
        AirParams airP = p.air;
        airP.lowLatency = masterLL;
        DynParams dynP = p.dyn;
        dynP.lowLatency = masterLL;

        // Step 1: Real-time Pitch Correction (crossfaded Studio / LOW LAT)
        tuner.process(L, R, numSamples, tuneP);

        // Step 2: Automatic Diatonic Harmonies w/ Haas spread & drift
        harmony.process(L, R, numSamples, harmP, tuner.getDetectedFreqHz(), tuner.isVoiced());

        // Step 3: Oversampled Analog-Inspired Preamp (6 models, 1x/2x/4x)
        preamp.process(L, R, numSamples, preP);

        // Step 4: Vocal & Interactive Graphic EQ (cached biquads + live spectrum)
        eq.process(L, R, numSamples, p.eq);

        // Step 5: Dynamics (RMS/Peak hybrid + Auto-Release + 2x Tape + De-Esser + Gate)
        dyn.process(L, R, numSamples, dynP);

        // Step 6: 2x Oversampled Air Sheen Exciter (dynamic sibilance ceiling)
        air.process(L, R, numSamples, airP);

        // Step 7: Creative FX & 3-Slot Multi-FX (anti-click crossfaded)
        flavor.process(L, R, numSamples, p.flavor);

        // Step 8: Modulated Reverb & Tape Delay Sends w/ Smart Ducking
        space.process(L, R, numSamples, p.space);

        // Output Gain + transparent safety soft limiter + Peak/RMS metering
        outGainSmooth.setTarget(dbToGain(clampf(p.outputGainDb, -24.0f, 24.0f)));
        float outPeak = 0.0f;
        double outSq = 0.0;
        bool clip = false;
        for (int i = 0; i < numSamples; ++i)
        {
            const float g = outGainSmooth.next();
            float sL = L[i] * g;
            float sR = R[i] * g;
            if (p.softLimiter)
            {
                if (std::abs(sL) > 0.89f) sL = 0.89f * (sL > 0 ? 1.0f : -1.0f) + 0.11f * std::tanh((sL - (sL > 0 ? 0.89f : -0.89f)) * 4.0f);
                if (std::abs(sR) > 0.89f) sR = 0.89f * (sR > 0 ? 1.0f : -1.0f) + 0.11f * std::tanh((sR - (sR > 0 ? 0.89f : -0.89f)) * 4.0f);
            }
            if (std::abs(sL) >= 0.995f || std::abs(sR) >= 0.995f)
                clip = true;
            L[i] = sanitize(sL);
            R[i] = sanitize(sR);
            outPeak = std::max(outPeak, std::max(std::abs(L[i]), std::abs(R[i])));
            outSq += 0.5 * (L[i] * L[i] + R[i] * R[i]);
        }
        updateDb(outPeakDb, outPeak);
        updateDb(outRmsDb, static_cast<float>(std::sqrt(outSq / std::max(1, numSamples))));
        if (clip) clippedFlag.store(true, std::memory_order_relaxed);
    }

    float getInPeakDb() const noexcept { return inPeakDb.load(std::memory_order_relaxed); }
    float getInRmsDb() const noexcept { return inRmsDb.load(std::memory_order_relaxed); }
    float getOutPeakDb() const noexcept { return outPeakDb.load(std::memory_order_relaxed); }
    float getOutRmsDb() const noexcept { return outRmsDb.load(std::memory_order_relaxed); }
    float getGainReductionDb() const noexcept { return dyn.getGainReductionDb(); }
    float getDeEssReductionDb() const noexcept { return dyn.getDeEssReductionDb(); }
    float getDuckAmountDb() const noexcept { return space.getDuckAmountDb(); }
    bool consumeClipFlag() noexcept { return clippedFlag.exchange(false, std::memory_order_relaxed); }

    PitchTunerModule& getTuner() noexcept { return tuner; }
    VoxEQModule& getEq() noexcept { return eq; }
    DynModule& getDyn() noexcept { return dyn; }
    SpaceModule& getSpace() noexcept { return space; }

private:
    static void updateDb(std::atomic<float>& target, float linear) noexcept
    {
        const float db = clampf(gainToDb(linear), -60.0f, 12.0f);
        const float prev = target.load(std::memory_order_relaxed);
        target.store(db > prev ? db : (prev * 0.82f + db * 0.18f), std::memory_order_relaxed);
    }

    double sr = 44100.0;
    PitchTunerModule tuner;
    HarmonyModule harmony;
    PreampModule preamp;
    AirModule air;
    VoxEQModule eq;
    DynModule dyn;
    FlavorModule flavor;
    SpaceModule space;
    SmoothedValue inGainSmooth, outGainSmooth;
    std::atomic<float> inPeakDb { -60.0f };
    std::atomic<float> inRmsDb { -60.0f };
    std::atomic<float> outPeakDb { -60.0f };
    std::atomic<float> outRmsDb { -60.0f };
    std::atomic<bool> clippedFlag { false };
};

} // namespace voxachain::dsp
