#pragma once

#include "DspUtils.h"
#include "PitchDetector.h"
#include "PitchShifter.h"
#include <array>
#include <atomic>

namespace voxachain::dsp
{

enum class TuneMode : int
{
    Lead = 0,
    Dubs = 1,
    Count
};

struct PitchFrame
{
    float inputMidi = 0.0f;
    float targetMidi = 0.0f;
    float confidence = 0.0f;
    int32_t voiced = 0;
};

struct PitchTunerParams
{
    bool enabled = true;
    TuneMode mode = TuneMode::Lead;
    VoiceType voiceType = VoiceType::Auto;
    int keyRoot = 0;
    ScaleType scale = ScaleType::Minor;
    float retuneSpeed = 0.72f;
    float humanize = 0.20f;
    float flex = 0.25f;
    float vibrato = 0.0f;
    float formant = 0.0f;
    float mix = 1.0f;
    bool lowLatency = false;
    bool graphMode = false;
    std::array<float, 12> noteOffsets {};
    std::array<bool, 12> noteActive { {1,1,1,1,1,1,1,1,1,1,1,1} };
};

class PitchTunerModule
{
public:
    void prepare(double sampleRate, int maxBlockSize)
    {
        sr = std::max(8000.0, sampleRate);
        const int sz = std::max(64, maxBlockSize);
        detector.prepare(sr);
        studioShifter.prepare(sr, sz, 2);
        lowLatShifter.prepare(sr, 2);
        dryL.assign(static_cast<size_t>(sz), 0.0f);
        dryR.assign(static_cast<size_t>(sz), 0.0f);
        altL.assign(static_cast<size_t>(sz), 0.0f);
        altR.assign(static_cast<size_t>(sz), 0.0f);
        shiftSmooth.setTimeMs(15.0f, sr);
        mixSmooth.setTimeMs(12.0f, sr);
        lowLatCrossfade.setTimeMs(28.0f, sr);
        reset();
    }

    void reserveScratch(int maxBlockSize)
    {
        const int sz = std::max(64, maxBlockSize);
        dryL.assign(static_cast<size_t>(sz), 0.0f);
        dryR.assign(static_cast<size_t>(sz), 0.0f);
        altL.assign(static_cast<size_t>(sz), 0.0f);
        altR.assign(static_cast<size_t>(sz), 0.0f);
    }

    void reset() noexcept
    {
        detector.reset();
        studioShifter.reset();
        lowLatShifter.reset();
        shiftSmooth.reset(0.0f);
        mixSmooth.reset(1.0f);
        lowLatCrossfade.reset(0.0f);
        vibratoPhase = 0.0;
        lastCorrectionSt = 0.0f;
        lastInputMidi = 0.0f;
        lastTargetMidi = 0.0f;
        telemetryCounter = 0;
        sustainedCounter = 0;
        prevTargetMidi = 0.0f;
        latchedTargetMidi = -1.0f;
        dubPhase = 0.0;
        pitchQueue.clear();
    }

    int getLatencySamples(bool lowLatency) const noexcept
    {
        return lowLatency ? lowLatShifter.getLatencySamples() : studioShifter.getLatencySamples();
    }

    void analyzePreFx(const float* L, const float* R, int numSamples, VoiceType vt) noexcept
    {
        detector.setVoiceType(vt);
        for (int i = 0; i < numSamples; ++i)
            detector.pushSample(0.5f * (L[i] + R[i]));
    }

    void process(float* L, float* R, int numSamples, const PitchTunerParams& p) noexcept
    {
        mixSmooth.setTarget(p.enabled ? clampf(p.mix, 0.0f, 1.0f) : 0.0f);
        lowLatCrossfade.setTarget(p.lowLatency ? 1.0f : 0.0f);

        float desiredShift = 0.0f;
        const bool voiced = detector.isVoiced();
        float inputMidi = 0.0f;
        float targetMidi = 0.0f;

        if (voiced)
        {
            inputMidi = freqToMidi(detector.getFrequencyHz());
            const int rawPc = ((static_cast<int>(std::round(inputMidi)) % 12) + 12) % 12;

            float candidate = quantizeMidiToScale(inputMidi, p.keyRoot, p.scale);

            // Hysteresis prevents rapid note-boundary warbling on expressive vocals
            if (latchedTargetMidi > 0.0f && std::abs(candidate - latchedTargetMidi) >= 0.9f)
            {
                const float distToOld = std::abs(inputMidi - latchedTargetMidi);
                const float distToNew = std::abs(inputMidi - candidate);
                if (distToNew + 0.14f > distToOld)
                    candidate = latchedTargetMidi;
            }
            latchedTargetMidi = candidate;
            targetMidi = candidate;

            if (p.graphMode)
            {
                if (!p.noteActive[static_cast<size_t>(rawPc)])
                    targetMidi = inputMidi;
                else
                    targetMidi += clampf(p.noteOffsets[static_cast<size_t>(rawPc)], -2.0f, 2.0f);
            }

            if (std::abs(targetMidi - prevTargetMidi) < 0.25f)
                sustainedCounter = std::min(sustainedCounter + numSamples, static_cast<int>(sr * 2.0));
            else
                sustainedCounter = 0;
            prevTargetMidi = targetMidi;

            const float sustainFactor = clampf(static_cast<float>(sustainedCounter) / static_cast<float>(sr * 0.28), 0.0f, 1.0f);
            float diff = clampf(targetMidi - inputMidi, -6.0f, 6.0f);

            // Flex preserves natural micro-bends and portamento slides
            const float absDiff = std::abs(diff);
            const float flexMask = p.flex > 0.01f
                ? clampf((absDiff - 0.08f * p.flex) / 0.36f, 0.0f, 1.0f)
                : 1.0f;
            diff *= (1.0f - p.flex * 0.45f) + (p.flex * 0.45f * flexMask);

            // Dubs mode subtle organic micro-detune
            if (p.mode == TuneMode::Dubs)
            {
                dubPhase += (kTwoPi * 0.42 * numSamples) / sr;
                if (dubPhase > kTwoPi) dubPhase -= kTwoPi;
                diff += 0.09f * static_cast<float>(std::sin(dubPhase));
            }

            // Retune speed: 1.0 -> ~3 ms (hard urban tune), 0.0 -> ~180 ms (transparent)
            float retuneMs = 180.0f * std::pow(0.015f, clampf(p.retuneSpeed, 0.0f, 1.0f));
            retuneMs *= (1.0f + p.humanize * sustainFactor * 2.5f);
            shiftSmooth.setTimeMs(retuneMs, sr);

            desiredShift = diff;
        }
        else
        {
            latchedTargetMidi = -1.0f;
            desiredShift = 0.0f;
            shiftSmooth.setTimeMs(65.0f, sr);
        }

        float vibSt = 0.0f;
        if (p.vibrato > 0.001f)
        {
            vibratoPhase += (kTwoPi * 5.4 * numSamples) / sr;
            if (vibratoPhase > kTwoPi) vibratoPhase -= kTwoPi;
            vibSt = p.vibrato * 0.36f * static_cast<float>(std::sin(vibratoPhase));
        }

        shiftSmooth.setTarget(desiredShift);
        float shiftNow = shiftSmooth.current;
        for (int i = 0; i < numSamples; ++i)
            shiftNow = shiftSmooth.next();
        shiftNow += vibSt;

        lastCorrectionSt = shiftNow;
        lastInputMidi = inputMidi;
        lastTargetMidi = targetMidi;

        telemetryCounter += numSamples;
        if (telemetryCounter >= static_cast<int>(sr / 60.0))
        {
            telemetryCounter = 0;
            PitchFrame frame;
            frame.inputMidi = inputMidi;
            frame.targetMidi = voiced ? (inputMidi + shiftNow) : 0.0f;
            frame.confidence = detector.getConfidence();
            frame.voiced = voiced ? 1 : 0;
            pitchQueue.push(frame);
        }

        if (!p.enabled && mixSmooth.current < 0.0005f)
            return;

        if (static_cast<int>(dryL.size()) < numSamples)
            return;

        for (int i = 0; i < numSamples; ++i)
        {
            dryL[static_cast<size_t>(i)] = L[i];
            dryR[static_cast<size_t>(i)] = R[i];
        }

        // Click-free crossfade between Studio (Signalsmith Stretch) and Low-Latency granular engine
        const float xfStart = lowLatCrossfade.current;
        const bool needBoth = (xfStart > 0.002f && xfStart < 0.998f)
                           || (p.lowLatency && xfStart < 0.998f)
                           || (!p.lowLatency && xfStart > 0.002f);

        if (needBoth)
        {
            for (int i = 0; i < numSamples; ++i)
            {
                altL[static_cast<size_t>(i)] = dryL[static_cast<size_t>(i)];
                altR[static_cast<size_t>(i)] = dryR[static_cast<size_t>(i)];
            }
            studioShifter.processStereo(L, R, numSamples, shiftNow, p.formant, true);
            lowLatShifter.processStereo(altL.data(), altR.data(), numSamples, shiftNow);

            for (int i = 0; i < numSamples; ++i)
            {
                const float xf = lowLatCrossfade.next();
                const float tunedL = L[i] * (1.0f - xf) + altL[static_cast<size_t>(i)] * xf;
                const float tunedR = R[i] * (1.0f - xf) + altR[static_cast<size_t>(i)] * xf;
                const float m = mixSmooth.next();
                L[i] = sanitize(dryL[static_cast<size_t>(i)] * (1.0f - m) + tunedL * m);
                R[i] = sanitize(dryR[static_cast<size_t>(i)] * (1.0f - m) + tunedR * m);
            }
        }
        else
        {
            if (p.lowLatency)
                lowLatShifter.processStereo(L, R, numSamples, shiftNow);
            else
                studioShifter.processStereo(L, R, numSamples, shiftNow, p.formant, true);

            for (int i = 0; i < numSamples; ++i)
            {
                lowLatCrossfade.next();
                const float m = mixSmooth.next();
                L[i] = sanitize(dryL[static_cast<size_t>(i)] * (1.0f - m) + L[i] * m);
                R[i] = sanitize(dryR[static_cast<size_t>(i)] * (1.0f - m) + R[i] * m);
            }
        }
    }

    float getLastCorrectionSemitones() const noexcept { return lastCorrectionSt; }
    float getLastInputMidi() const noexcept { return lastInputMidi; }
    float getLastTargetMidi() const noexcept { return lastTargetMidi; }
    float getConfidence() const noexcept { return detector.getConfidence(); }
    bool popPitchFrame(PitchFrame& frame) noexcept { return pitchQueue.pop(frame); }
    float getDetectedFreqHz() const noexcept { return detector.getFrequencyHz(); }
    bool isVoiced() const noexcept { return detector.isVoiced(); }

private:
    double sr = 44100.0;
    PitchDetector detector;
    StudioPitchShifter studioShifter;
    GranularPitchShifter lowLatShifter;
    SmoothedValue shiftSmooth;
    SmoothedValue mixSmooth;
    SmoothedValue lowLatCrossfade;
    double vibratoPhase = 0.0;
    double dubPhase = 0.0;
    float lastCorrectionSt = 0.0f;
    float lastInputMidi = 0.0f;
    float lastTargetMidi = 0.0f;
    float prevTargetMidi = 0.0f;
    float latchedTargetMidi = -1.0f;
    int sustainedCounter = 0;
    int telemetryCounter = 0;
    std::vector<float> dryL, dryR, altL, altR;
    SpscQueue<PitchFrame, 256> pitchQueue;
};

} // namespace voxachain::dsp
