#pragma once

#include "DspUtils.h"
#include "signalsmith-stretch.h"
#include <array>
#include <vector>

namespace voxachain::dsp
{

// Ultra-low-latency dual-grain crossfaded pitch shifter (~7 ms latency for live tracking)
class GranularPitchShifter
{
public:
    void prepare(double sampleRate, int maxChannels = 2)
    {
        sr = std::max(8000.0, sampleRate);
        channels = std::max(1, maxChannels);
        grainSize = static_cast<int>(std::round(sr * 0.032)); // 32 ms window
        bufferSize = std::max(8192, grainSize * 4);
        buffer.assign(static_cast<size_t>(channels), std::vector<float>(static_cast<size_t>(bufferSize), 0.0f));
        reset();
    }

    void reset() noexcept
    {
        for (auto& ch : buffer)
            std::fill(ch.begin(), ch.end(), 0.0f);
        writePos = 0;
        phase = 0.0f;
    }

    int getLatencySamples() const noexcept
    {
        return grainSize / 4; // ~8 ms effective tracking feel
    }

    void processStereo(float* L, float* R, int numSamples, float semitones) noexcept
    {
        const float ratio = std::pow(2.0f, clampf(semitones, -12.0f, 12.0f) / 12.0f);
        const float rateDiff = (1.0f - ratio) / static_cast<float>(grainSize);
        const float minDelay = static_cast<float>(grainSize) * 0.08f;

        for (int i = 0; i < numSamples; ++i)
        {
            buffer[0][static_cast<size_t>(writePos)] = L[i];
            if (channels > 1)
                buffer[1][static_cast<size_t>(writePos)] = R[i];

            phase += rateDiff;
            while (phase >= 1.0f) phase -= 1.0f;
            while (phase < 0.0f)  phase += 1.0f;

            const float p2 = phase >= 0.5f ? phase - 0.5f : phase + 0.5f;

            const float w1 = 0.5f - 0.5f * std::cos(static_cast<float>(kTwoPi) * phase);
            const float w2 = 0.5f - 0.5f * std::cos(static_cast<float>(kTwoPi) * p2);

            const float d1 = minDelay + phase * static_cast<float>(grainSize);
            const float d2 = minDelay + p2 * static_cast<float>(grainSize);

            L[i] = sanitize(readLinear(0, d1) * w1 + readLinear(0, d2) * w2);
            if (channels > 1)
                R[i] = sanitize(readLinear(1, d1) * w1 + readLinear(1, d2) * w2);

            writePos = (writePos + 1) % bufferSize;
        }
    }

private:
    float readLinear(int ch, float delaySamples) const noexcept
    {
        float rp = static_cast<float>(writePos) - delaySamples;
        while (rp < 0.0f)
            rp += static_cast<float>(bufferSize);
        const int i0 = static_cast<int>(rp) % bufferSize;
        const int i1 = (i0 + 1) % bufferSize;
        const float frac = rp - std::floor(rp);
        const auto& b = buffer[static_cast<size_t>(ch)];
        return b[static_cast<size_t>(i0)] + frac * (b[static_cast<size_t>(i1)] - b[static_cast<size_t>(i0)]);
    }

    double sr = 44100.0;
    int channels = 2;
    int grainSize = 1411;
    int bufferSize = 8192;
    int writePos = 0;
    float phase = 0.0f;
    std::vector<std::vector<float>> buffer;
};

// High-quality formant-preserving STFT pitch shifter wrapping Signalsmith Stretch (MIT)
class StudioPitchShifter
{
public:
    void prepare(double sampleRate, int maxBlockSize, int numChannels = 2)
    {
        sr = std::max(8000.0, sampleRate);
        channels = std::clamp(numChannels, 1, 2);
        // Responsive vocal block (~48 ms) with clean phase coherence
        const int block = std::max(512, static_cast<int>(sr * 0.048));
        const int interval = std::max(128, block / 4);
        stretch.configure(channels, block, interval, false);
        stretch.reset();
        inScratchL.assign(static_cast<size_t>(std::max(64, maxBlockSize)), 0.0f);
        inScratchR.assign(static_cast<size_t>(std::max(64, maxBlockSize)), 0.0f);
        outScratchL.assign(static_cast<size_t>(std::max(64, maxBlockSize)), 0.0f);
        outScratchR.assign(static_cast<size_t>(std::max(64, maxBlockSize)), 0.0f);
    }

    void reset() noexcept
    {
        stretch.reset();
    }

    int getLatencySamples() const noexcept
    {
        return stretch.inputLatency() + stretch.outputLatency();
    }

    void processStereo(float* L, float* R, int numSamples, float semitones, float formantSemitones = 0.0f, bool compensateFormant = true) noexcept
    {
        if (numSamples <= 0)
            return;

        if (numSamples > static_cast<int>(inScratchL.size()))
        {
            // Fallback safe chunking without heap allocation on audio thread
            int offset = 0;
            const int maxChunk = static_cast<int>(inScratchL.size());
            while (offset < numSamples)
            {
                const int chunk = std::min(maxChunk, numSamples - offset);
                processStereo(L + offset, R + offset, chunk, semitones, formantSemitones, compensateFormant);
                offset += chunk;
            }
            return;
        }

        stretch.setTransposeSemitones(clampf(semitones, -24.0f, 24.0f), 0.18f);
        stretch.setFormantSemitones(clampf(formantSemitones, -12.0f, 12.0f), compensateFormant);

        for (int i = 0; i < numSamples; ++i)
        {
            inScratchL[static_cast<size_t>(i)] = L[i];
            inScratchR[static_cast<size_t>(i)] = R[i];
        }

        float* inputs[2] = { inScratchL.data(), inScratchR.data() };
        float* outputs[2] = { outScratchL.data(), outScratchR.data() };
        stretch.process(inputs, numSamples, outputs, numSamples);

        for (int i = 0; i < numSamples; ++i)
        {
            L[i] = sanitize(outScratchL[static_cast<size_t>(i)]);
            R[i] = sanitize(outScratchR[static_cast<size_t>(i)]);
        }
    }

private:
    double sr = 44100.0;
    int channels = 2;
    signalsmith::stretch::SignalsmithStretch<float> stretch;
    std::vector<float> inScratchL, inScratchR, outScratchL, outScratchR;
};

} // namespace voxachain::dsp
