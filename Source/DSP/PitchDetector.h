#pragma once

#include "DspUtils.h"
#include <vector>

namespace voxachain::dsp
{

enum class VoiceType : int
{
    Auto = 0,
    Soprano,
    AltoTenor,
    LowMale,
    Count
};

// Real-time YIN pitch detector tuned for human vocals (pre-FX analysis)
class PitchDetector
{
public:
    void prepare(double sampleRate)
    {
        sr = std::max(8000.0, sampleRate);
        windowSize = std::clamp(static_cast<int>(sr * 0.025), 512, 2048);
        ringSize = windowSize * 2;
        ringBuffer.assign(static_cast<size_t>(ringSize), 0.0f);
        analysisBuf.assign(static_cast<size_t>(windowSize), 0.0f);
        yinBuf.assign(static_cast<size_t>(windowSize / 2), 0.0f);
        reset();
    }

    void reset() noexcept
    {
        std::fill(ringBuffer.begin(), ringBuffer.end(), 0.0f);
        writeIdx = 0;
        hopCounter = 0;
        detectedFreq = 0.0f;
        confidence = 0.0f;
        lastValidFreq = 0.0f;
        silenceFrames = 0;
    }

    void setVoiceType(VoiceType vt) noexcept
    {
        voiceType = vt;
    }

    // Feed mono pre-FX samples. Updates pitch estimate every hop (approx 4 ms).
    void pushSample(float monoSample) noexcept
    {
        ringBuffer[static_cast<size_t>(writeIdx)] = monoSample;
        writeIdx = (writeIdx + 1) % ringSize;
        ++hopCounter;

        const int hop = std::max(64, windowSize / 6);
        if (hopCounter >= hop)
        {
            hopCounter = 0;
            analyze();
        }
    }

    float getFrequencyHz() const noexcept { return detectedFreq; }
    float getConfidence() const noexcept { return confidence; }
    bool isVoiced() const noexcept { return detectedFreq > 40.0f && confidence > 0.52f; }

private:
    void getFreqBounds(float& minHz, float& maxHz) const noexcept
    {
        switch (voiceType)
        {
            case VoiceType::Soprano:   minHz = 190.0f; maxHz = 1150.0f; break;
            case VoiceType::AltoTenor: minHz = 110.0f; maxHz = 720.0f;  break;
            case VoiceType::LowMale:   minHz = 62.0f;  maxHz = 420.0f;  break;
            case VoiceType::Auto:
            default:                   minHz = 68.0f;  maxHz = 1050.0f; break;
        }
    }

    void analyze() noexcept
    {
        const int half = windowSize / 2;
        float energy = 0.0f;

        for (int i = 0; i < windowSize; ++i)
        {
            const int idx = (writeIdx - windowSize + i + ringSize) % ringSize;
            const float s = ringBuffer[static_cast<size_t>(idx)];
            analysisBuf[static_cast<size_t>(i)] = s;
            energy += s * s;
        }

        const float rms = std::sqrt(energy / static_cast<float>(windowSize));
        if (rms < 0.0045f) // -47 dBFS noise gate for clean tracking
        {
            ++silenceFrames;
            if (silenceFrames > 3)
            {
                detectedFreq = 0.0f;
                confidence = 0.0f;
            }
            return;
        }
        silenceFrames = 0;

        float minHz = 70.0f, maxHz = 1000.0f;
        getFreqBounds(minHz, maxHz);

        const int minTau = std::clamp(static_cast<int>(sr / maxHz), 2, half - 4);
        const int maxTau = std::clamp(static_cast<int>(sr / minHz), minTau + 4, half - 2);

        // YIN step 1: squared difference function
        yinBuf[0] = 1.0f;
        float runningSum = 0.0f;

        for (int tau = 1; tau <= maxTau; ++tau)
        {
            float sum = 0.0f;
            for (int j = 0; j < half; ++j)
            {
                const float d = analysisBuf[static_cast<size_t>(j)] - analysisBuf[static_cast<size_t>(j + tau)];
                sum += d * d;
            }
            runningSum += sum;
            // YIN step 2: cumulative mean normalized difference
            yinBuf[static_cast<size_t>(tau)] = runningSum > 1.0e-12f
                ? (sum * static_cast<float>(tau) / runningSum)
                : 1.0f;
        }

        // YIN step 3: absolute threshold with fallback to global minimum
        const float threshold = 0.16f;
        int bestTau = -1;
        for (int tau = minTau; tau < maxTau; ++tau)
        {
            if (yinBuf[static_cast<size_t>(tau)] < threshold)
            {
                while (tau + 1 < maxTau && yinBuf[static_cast<size_t>(tau + 1)] < yinBuf[static_cast<size_t>(tau)])
                    ++tau;
                bestTau = tau;
                break;
            }
        }

        if (bestTau < 0)
        {
            float minVal = 1.0f;
            for (int tau = minTau; tau < maxTau; ++tau)
            {
                if (yinBuf[static_cast<size_t>(tau)] < minVal)
                {
                    minVal = yinBuf[static_cast<size_t>(tau)];
                    bestTau = tau;
                }
            }
        }

        if (bestTau <= 0)
        {
            confidence = 0.0f;
            return;
        }

        const float yBest = yinBuf[static_cast<size_t>(bestTau)];
        const float conf = clampf(1.0f - yBest, 0.0f, 1.0f);
        if (conf < 0.45f)
        {
            confidence = conf;
            return;
        }

        // YIN step 4: parabolic interpolation for sub-sample accuracy
        const int t0 = std::max(minTau, bestTau - 1);
        const int t2 = std::min(maxTau, bestTau + 1);
        const float s0 = yinBuf[static_cast<size_t>(t0)];
        const float s1 = yinBuf[static_cast<size_t>(bestTau)];
        const float s2 = yinBuf[static_cast<size_t>(t2)];
        const float denom = 2.0f * (2.0f * s1 - s2 - s0);
        float betterTau = static_cast<float>(bestTau);
        if (std::abs(denom) > 1.0e-6f)
            betterTau += clampf((s2 - s0) / denom, -0.5f, 0.5f);

        const float rawFreq = static_cast<float>(sr / std::max(betterTau, 1.0f));

        // Subtle octave-jump stabilization
        if (lastValidFreq > 40.0f && conf < 0.80f)
        {
            const float ratio = rawFreq / lastValidFreq;
            if (std::abs(ratio - 2.0f) < 0.08f || std::abs(ratio - 0.5f) < 0.04f)
            {
                confidence = conf * 0.8f;
                return;
            }
        }

        detectedFreq = rawFreq;
        lastValidFreq = rawFreq;
        confidence = conf;
    }

    double sr = 44100.0;
    int windowSize = 1024;
    int ringSize = 2048;
    std::vector<float> ringBuffer;
    std::vector<float> analysisBuf;
    std::vector<float> yinBuf;
    int writeIdx = 0;
    int hopCounter = 0;
    int silenceFrames = 0;
    float detectedFreq = 0.0f;
    float lastValidFreq = 0.0f;
    float confidence = 0.0f;
    VoiceType voiceType = VoiceType::Auto;
};

} // namespace voxachain::dsp
