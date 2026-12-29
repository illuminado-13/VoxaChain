#pragma once

#include "DspUtils.h"
#include "PitchShifter.h"
#include <vector>

namespace voxachain::dsp
{

enum class HarmonyInterval : int
{
    ThirdUp = 0,
    ThirdDown,
    FifthUp,
    OctaveDown,
    OctaveUp,
    Choir3rd5th,
    Count
};

struct HarmonyParams
{
    bool enabled = false;
    int keyRoot = 0;
    ScaleType scale = ScaleType::Minor;
    HarmonyInterval interval = HarmonyInterval::Choir3rd5th;
    float mix = 0.25f;
    float width = 0.75f;
    float formant = 0.0f;
    float toneLowCut = 180.0f;
    bool lowLatency = false;
};

class HarmonyModule
{
public:
    void prepare(double sampleRate, int maxBlockSize)
    {
        sr = std::max(8000.0, sampleRate);
        const int sz = std::max(64, maxBlockSize);
        voiceA.prepare(sr, sz, 2);
        voiceB.prepare(sr, sz, 2);
        lowLatA.prepare(sr, 2);
        lowLatB.prepare(sr, 2);
        bufAL.assign(static_cast<size_t>(sz), 0.0f);
        bufAR.assign(static_cast<size_t>(sz), 0.0f);
        bufBL.assign(static_cast<size_t>(sz), 0.0f);
        bufBR.assign(static_cast<size_t>(sz), 0.0f);

        // Haas micro-timing buffers (~30 ms max) for lush wide backing choirs
        haasSize = std::max(512, static_cast<int>(sr * 0.032));
        haasA.assign(static_cast<size_t>(haasSize), 0.0f);
        haasB.assign(static_cast<size_t>(haasSize), 0.0f);

        mixSmooth.setTimeMs(15.0f, sr);
        shiftASmooth.setTimeMs(22.0f, sr);
        shiftBSmooth.setTimeMs(22.0f, sr);
        hpFilter.setHighPass(sr, 180.0, 0.7071);
        lpFilter.setLowPass(sr, 8200.0, 0.7071); // velvety de-essed top keeps harmonies behind lead
        reset();
    }

    void reset() noexcept
    {
        voiceA.reset();
        voiceB.reset();
        lowLatA.reset();
        lowLatB.reset();
        std::fill(haasA.begin(), haasA.end(), 0.0f);
        std::fill(haasB.begin(), haasB.end(), 0.0f);
        haasWrite = 0;
        driftPhase = 0.0;
        mixSmooth.reset(0.0f);
        shiftASmooth.reset(4.0f);
        shiftBSmooth.reset(7.0f);
        hpFilter.reset();
        lpFilter.reset();
    }

    void process(float* L, float* R, int numSamples, const HarmonyParams& p, float detectedFreqHz, bool voiced) noexcept
    {
        mixSmooth.setTarget(p.enabled ? clampf(p.mix, 0.0f, 1.0f) : 0.0f);
        if (!p.enabled && mixSmooth.current < 0.0005f)
            return;

        if (numSamples > static_cast<int>(bufAL.size()))
            return;

        hpFilter.setHighPass(sr, clampf(p.toneLowCut, 80.0f, 500.0f), 0.7071);

        auto computeDiatonic = [&](int scaleSteps, float fallback) -> float
        {
            if (voiced && detectedFreqHz > 50.0f)
            {
                const float baseMidi = quantizeMidiToScale(freqToMidi(detectedFreqHz), p.keyRoot, p.scale);
                return clampf(shiftDiatonic(baseMidi, p.keyRoot, p.scale, scaleSteps) - baseMidi, -12.0f, 12.0f);
            }
            return fallback;
        };

        float stA = 4.0f, stB = 7.0f;
        bool useB = false;
        switch (p.interval)
        {
            case HarmonyInterval::ThirdUp:     stA = computeDiatonic(+2, 3.0f); break;
            case HarmonyInterval::ThirdDown:   stA = computeDiatonic(-2, -3.0f); break;
            case HarmonyInterval::FifthUp:     stA = computeDiatonic(+4, 7.0f); break;
            case HarmonyInterval::OctaveDown:  stA = -12.0f; break;
            case HarmonyInterval::OctaveUp:    stA = +12.0f; break;
            case HarmonyInterval::Choir3rd5th:
            default:
                stA = computeDiatonic(+2, 3.0f);
                stB = computeDiatonic(+4, 7.0f);
                useB = true;
                break;
        }

        // Subtle human pitch drift (+/- 4 cents) avoids robotic phase-locked unison feel
        driftPhase += (kTwoPi * 0.55 * numSamples) / sr;
        if (driftPhase > kTwoPi) driftPhase -= kTwoPi;
        const float driftA = 0.045f * static_cast<float>(std::sin(driftPhase));
        const float driftB = 0.050f * static_cast<float>(std::cos(driftPhase * 1.13));

        shiftASmooth.setTarget(stA + driftA);
        shiftBSmooth.setTarget(stB + driftB);
        float sA = shiftASmooth.current, sB = shiftBSmooth.current;
        for (int i = 0; i < numSamples; ++i)
        {
            sA = shiftASmooth.next();
            sB = shiftBSmooth.next();
        }

        for (int i = 0; i < numSamples; ++i)
        {
            bufAL[static_cast<size_t>(i)] = L[i];
            bufAR[static_cast<size_t>(i)] = R[i];
            if (useB)
            {
                bufBL[static_cast<size_t>(i)] = L[i];
                bufBR[static_cast<size_t>(i)] = R[i];
            }
        }

        if (p.lowLatency)
        {
            lowLatA.processStereo(bufAL.data(), bufAR.data(), numSamples, sA);
            if (useB) lowLatB.processStereo(bufBL.data(), bufBR.data(), numSamples, sB);
        }
        else
        {
            voiceA.processStereo(bufAL.data(), bufAR.data(), numSamples, sA, p.formant, true);
            if (useB) voiceB.processStereo(bufBL.data(), bufBR.data(), numSamples, sB, p.formant + 0.45f, true);
        }

        const float w = clampf(p.width, 0.0f, 1.0f);
        const int haasSampA = std::clamp(static_cast<int>(sr * 0.009 * w), 1, haasSize - 2);
        const int haasSampB = std::clamp(static_cast<int>(sr * 0.014 * w), 1, haasSize - 2);
        const float panAL = 0.55f + 0.40f * w;
        const float panAR = 0.55f - 0.40f * w;
        const float panBL = 0.55f - 0.40f * w;
        const float panBR = 0.55f + 0.40f * w;

        for (int i = 0; i < numSamples; ++i)
        {
            const float m = mixSmooth.next();
            const float vA = 0.5f * (bufAL[static_cast<size_t>(i)] + bufAR[static_cast<size_t>(i)]);
            const float vB = useB ? 0.5f * (bufBL[static_cast<size_t>(i)] + bufBR[static_cast<size_t>(i)]) : vA;

            haasA[static_cast<size_t>(haasWrite)] = vA;
            haasB[static_cast<size_t>(haasWrite)] = vB;
            const float delayedA = haasA[static_cast<size_t>((haasWrite - haasSampA + haasSize) % haasSize)];
            const float delayedB = haasB[static_cast<size_t>((haasWrite - haasSampB + haasSize) % haasSize)];
            haasWrite = (haasWrite + 1) % haasSize;

            float hL = 0.0f, hR = 0.0f;
            if (useB)
            {
                hL = 0.62f * (vA * panAL + delayedB * panBL);
                hR = 0.62f * (delayedA * panAR + vB * panBR);
            }
            else
            {
                hL = vA * (0.55f + 0.30f * w);
                hR = delayedA * (0.55f + 0.30f * w);
            }

            hL = lpFilter.L.process(hpFilter.L.process(hL));
            hR = lpFilter.R.process(hpFilter.R.process(hR));
            L[i] = sanitize(L[i] + hL * m);
            R[i] = sanitize(R[i] + hR * m);
        }
    }

private:
    double sr = 44100.0;
    StudioPitchShifter voiceA, voiceB;
    GranularPitchShifter lowLatA, lowLatB;
    StereoBiquad hpFilter, lpFilter;
    SmoothedValue mixSmooth, shiftASmooth, shiftBSmooth;
    std::vector<float> bufAL, bufAR, bufBL, bufBR, haasA, haasB;
    int haasSize = 1536;
    int haasWrite = 0;
    double driftPhase = 0.0;
};

} // namespace voxachain::dsp
