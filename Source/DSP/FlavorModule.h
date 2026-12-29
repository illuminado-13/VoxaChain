#pragma once

#include "DspUtils.h"
#include "PitchShifter.h"
#include "SpaceModule.h"
#include <array>
#include <vector>

namespace voxachain::dsp
{

enum class FxType : int
{
    Off = 0,
    Phone,
    Sat,
    Flanger,
    Chorus,
    ShortVerb,
    SlapDelay,
    Bitcrush,
    Formant,
    BigVerb,
    Autopan,
    AdLeads,
    Doubler,
    Filter,
    Count
};

inline const char* getFxName(int idx) noexcept
{
    static constexpr const char* kNames[] = {
        "Off", "Phone", "Sat", "Flanger", "Chorus", "Short Verb", "Slap Delay",
        "Bitcrush", "Formant", "Big Verb", "Autopan", "ADLEADS", "Doubler", "Filter"
    };
    return kNames[std::clamp(idx, 0, static_cast<int>(FxType::Count) - 1)];
}

// Context-aware macro knob labels for each FX type in Multi-FX rack
inline std::array<const char*, 2> getFxKnobLabels(FxType type) noexcept
{
    switch (type)
    {
        case FxType::Phone:     return { "BAND", "GRIT" };
        case FxType::Sat:       return { "DRIVE", "TONE" };
        case FxType::Flanger:   return { "RATE", "DEPTH" };
        case FxType::Chorus:    return { "RATE", "WIDTH" };
        case FxType::ShortVerb: return { "SIZE", "DAMP" };
        case FxType::SlapDelay: return { "TIME", "FDBK" };
        case FxType::Bitcrush:  return { "RATE", "BITS" };
        case FxType::Formant:   return { "FORMANT", "PITCH" };
        case FxType::BigVerb:   return { "DECAY", "DAMP" };
        case FxType::Autopan:   return { "SYNC", "DEPTH" };
        case FxType::AdLeads:   return { "FOCUS", "WIDTH" };
        case FxType::Doubler:   return { "SPREAD", "MOD" };
        case FxType::Filter:    return { "CUTOFF", "RES" };
        case FxType::Off:
        default:                return { "TONE", "DEPTH" };
    }
}

struct FxSlotParams
{
    FxType type = FxType::Off;
    float p1 = 0.5f;
    float p2 = 0.5f;
    float mix = 0.5f;
};

struct FlavorParams
{
    bool enabled = true;
    bool multiMode = false;
    std::array<FxSlotParams, 3> slots {};
    double bpm = 120.0;
};

class FxSlotProcessor
{
public:
    void prepare(double sampleRate, int maxBlockSize)
    {
        sr = std::max(8000.0, sampleRate);
        modBufL.assign(static_cast<size_t>(sr * 0.12), 0.0f);
        modBufR.assign(static_cast<size_t>(sr * 0.12), 0.0f);
        echoBufL.assign(static_cast<size_t>(sr * 1.2), 0.0f);
        echoBufR.assign(static_cast<size_t>(sr * 1.2), 0.0f);
        reverb.prepare(sr);
        formantShifter.prepare(sr, maxBlockSize, 2);
        dryScratchL.assign(static_cast<size_t>(std::max(64, maxBlockSize)), 0.0f);
        dryScratchR.assign(static_cast<size_t>(std::max(64, maxBlockSize)), 0.0f);
        dcL.prepare(sr);
        dcR.prepare(sr);
        mixSmooth.setTimeMs(14.0f, sr);
        reset();
    }

    void reset() noexcept
    {
        std::fill(modBufL.begin(), modBufL.end(), 0.0f);
        std::fill(modBufR.begin(), modBufR.end(), 0.0f);
        std::fill(echoBufL.begin(), echoBufL.end(), 0.0f);
        std::fill(echoBufR.begin(), echoBufR.end(), 0.0f);
        modWrite = echoWrite = 0;
        lfoPhase = 0.0;
        holdCounter = 0;
        heldL = heldR = 0.0f;
        hp.reset();
        lp.reset();
        reverb.reset();
        formantShifter.reset();
        dcL.reset();
        dcR.reset();
        mixSmooth.reset(0.0f);
        prevType = FxType::Off;
    }

    void process(float* L, float* R, int numSamples, const FxSlotParams& p, double bpm) noexcept
    {
        // Reset internal states cleanly when user swaps/reorders FX type
        if (p.type != prevType)
        {
            prevType = p.type;
            hp.reset();
            lp.reset();
            dcL.reset();
            dcR.reset();
            mixSmooth.reset(0.0f); // quick fade-in avoids click on type change
        }

        mixSmooth.setTarget((p.type == FxType::Off) ? 0.0f : clampf(p.mix, 0.0f, 1.0f));
        if (p.type == FxType::Off || (p.mix <= 0.001f && mixSmooth.current < 0.001f))
            return;

        if (numSamples > static_cast<int>(dryScratchL.size()))
            return;

        for (int i = 0; i < numSamples; ++i)
        {
            dryScratchL[static_cast<size_t>(i)] = L[i];
            dryScratchR[static_cast<size_t>(i)] = R[i];
        }

        const int modSize = static_cast<int>(modBufL.size());
        const int echoSize = static_cast<int>(echoBufL.size());
        const double safeBpm = clampd(bpm, 50.0, 220.0);

        switch (p.type)
        {
            case FxType::Phone:
            {
                const double loF = 240.0 + p.p1 * 620.0;
                const double hiF = 1800.0 + (1.0f - p.p1) * 1900.0;
                hp.setHighPass(sr, loF, 1.2 + p.p2 * 1.4);
                lp.setLowPass(sr, hiF, 1.1 + p.p2 * 1.3);
                const float grit = 1.0f + p.p2 * 3.8f;
                for (int i = 0; i < numSamples; ++i)
                {
                    const float m = mixSmooth.next();
                    const float wL = dcL.process(softClipPadé(lp.L.process(hp.L.process(L[i])) * grit) * 0.95f);
                    const float wR = dcR.process(softClipPadé(lp.R.process(hp.R.process(R[i])) * grit) * 0.95f);
                    L[i] = sanitize(L[i] * (1.0f - m) + wL * m);
                    R[i] = sanitize(R[i] * (1.0f - m) + wR * m);
                }
                break;
            }
            case FxType::Sat:
            {
                const float drive = 1.0f + p.p1 * 10.0f;
                const float comp = 1.0f / std::sqrt(1.0f + p.p1 * 3.0f);
                lp.setLowPass(sr, 3500.0 + p.p2 * 14500.0, 0.707);
                for (int i = 0; i < numSamples; ++i)
                {
                    const float m = mixSmooth.next();
                    const float wL = dcL.process(lp.L.process(softClipTanh(L[i] * drive) * comp));
                    const float wR = dcR.process(lp.R.process(softClipTanh(R[i] * drive) * comp));
                    L[i] = sanitize(L[i] * (1.0f - m) + wL * m);
                    R[i] = sanitize(R[i] * (1.0f - m) + wR * m);
                }
                break;
            }
            case FxType::Flanger:
            case FxType::Chorus:
            {
                const bool isFlanger = (p.type == FxType::Flanger);
                const double rate = isFlanger ? (0.12 + p.p1 * 1.6) : (0.25 + p.p1 * 2.8);
                const float depthMs = isFlanger ? (1.2f + p.p2 * 4.5f) : (4.0f + p.p2 * 11.0f);
                const float baseMs = isFlanger ? 1.8f : 14.0f;
                const float fb = isFlanger ? (0.25f + p.p2 * 0.55f) : 0.12f;

                for (int i = 0; i < numSamples; ++i)
                {
                    const float m = mixSmooth.next();
                    lfoPhase += kTwoPi * rate / sr;
                    if (lfoPhase >= kTwoPi) lfoPhase -= kTwoPi;
                    const float sL = 0.5f + 0.5f * static_cast<float>(std::sin(lfoPhase));
                    const float sR = 0.5f + 0.5f * static_cast<float>(std::sin(lfoPhase + kPi * 0.5));
                    const float dL = static_cast<float>(sr * (baseMs + sL * depthMs) * 0.001);
                    const float dR = static_cast<float>(sr * (baseMs + sR * depthMs) * 0.001);

                    const float readL = readDelay(modBufL, modSize, modWrite, dL);
                    const float readR = readDelay(modBufR, modSize, modWrite, dR);

                    modBufL[static_cast<size_t>(modWrite)] = sanitize(L[i] + readL * fb);
                    modBufR[static_cast<size_t>(modWrite)] = sanitize(R[i] + readR * fb);
                    modWrite = (modWrite + 1) % modSize;

                    L[i] = sanitize(L[i] * (1.0f - m) + readL * m);
                    R[i] = sanitize(R[i] * (1.0f - m) + readR * m);
                }
                break;
            }
            case FxType::ShortVerb:
            case FxType::BigVerb:
            {
                const bool big = (p.type == FxType::BigVerb);
                const ReverbType rt = big ? ReverbType::Hall : ReverbType::Room;
                const float decay = big ? (0.68f + p.p1 * 0.30f) : (0.18f + p.p1 * 0.35f);
                const float damp = 0.25f + p.p2 * 0.55f;
                const float pd = big ? 38.0f : 10.0f;
                for (int i = 0; i < numSamples; ++i)
                {
                    const float m = mixSmooth.next();
                    float rvL = 0.0f, rvR = 0.0f;
                    reverb.processSample(L[i], R[i], rvL, rvR, rt, decay, damp, pd);
                    L[i] = sanitize(L[i] * (1.0f - m * 0.35f) + rvL * m * (big ? 1.25f : 0.9f));
                    R[i] = sanitize(R[i] * (1.0f - m * 0.35f) + rvR * m * (big ? 1.25f : 0.9f));
                }
                break;
            }
            case FxType::SlapDelay:
            {
                const float dMs = 45.0f + p.p1 * 210.0f;
                const float dSamp = clampf(static_cast<float>(sr * dMs * 0.001), 32.0f, static_cast<float>(echoSize - 4));
                const float fb = p.p2 * 0.65f;
                lp.setLowPass(sr, 4800.0, 0.707);
                for (int i = 0; i < numSamples; ++i)
                {
                    const float m = mixSmooth.next();
                    const float eL = lp.L.process(readDelay(echoBufL, echoSize, echoWrite, dSamp));
                    const float eR = lp.R.process(readDelay(echoBufR, echoSize, echoWrite, dSamp * 1.12f));
                    echoBufL[static_cast<size_t>(echoWrite)] = sanitize(L[i] + eR * fb);
                    echoBufR[static_cast<size_t>(echoWrite)] = sanitize(R[i] + eL * fb);
                    echoWrite = (echoWrite + 1) % echoSize;
                    L[i] = sanitize(L[i] + eL * m);
                    R[i] = sanitize(R[i] + eR * m);
                }
                break;
            }
            case FxType::Bitcrush:
            {
                const int downsample = std::clamp(1 + static_cast<int>(p.p1 * 18.0f), 1, 24);
                const float bits = 16.0f - p.p2 * 12.0f;
                const float levels = std::pow(2.0f, clampf(bits, 3.0f, 16.0f));
                for (int i = 0; i < numSamples; ++i)
                {
                    const float m = mixSmooth.next();
                    if (holdCounter <= 0)
                    {
                        heldL = std::round(L[i] * levels) / levels;
                        heldR = std::round(R[i] * levels) / levels;
                        holdCounter = downsample;
                    }
                    --holdCounter;
                    L[i] = sanitize(L[i] * (1.0f - m) + heldL * m);
                    R[i] = sanitize(R[i] * (1.0f - m) + heldR * m);
                }
                break;
            }
            case FxType::Formant:
            {
                const float fmtSt = (p.p1 - 0.5f) * 20.0f;
                const float ptcSt = (p.p2 - 0.5f) * 12.0f;
                formantShifter.processStereo(L, R, numSamples, ptcSt, fmtSt, false);
                for (int i = 0; i < numSamples; ++i)
                {
                    const float m = mixSmooth.next();
                    L[i] = sanitize(dryScratchL[static_cast<size_t>(i)] * (1.0f - m) + L[i] * m);
                    R[i] = sanitize(dryScratchR[static_cast<size_t>(i)] * (1.0f - m) + R[i] * m);
                }
                break;
            }
            case FxType::Autopan:
            {
                const int divIdx = std::clamp(static_cast<int>(p.p1 * 6.0f), 0, 6);
                const double beats = syncDivisionToBeats(divIdx);
                const double hz = safeBpm / (60.0 * beats * 2.0);
                const float depth = clampf(p.p2, 0.0f, 1.0f);
                for (int i = 0; i < numSamples; ++i)
                {
                    const float m = mixSmooth.next();
                    lfoPhase += kTwoPi * hz / sr;
                    if (lfoPhase >= kTwoPi) lfoPhase -= kTwoPi;
                    const float pan = static_cast<float>(std::sin(lfoPhase)) * depth;
                    const float gL = 1.0f - std::max(0.0f, pan) * 0.85f;
                    const float gR = 1.0f + std::min(0.0f, pan) * 0.85f;
                    L[i] = sanitize(L[i] * (1.0f - m) + L[i] * gL * m);
                    R[i] = sanitize(R[i] * (1.0f - m) + R[i] * gR * m);
                }
                break;
            }
            case FxType::AdLeads:
            {
                hp.setHighPass(sr, 380.0 + p.p1 * 280.0, 0.9);
                lp.setLowPass(sr, 4200.0 - p.p1 * 900.0, 0.9);
                const float haas = static_cast<float>(sr * (0.011 + p.p2 * 0.016));
                for (int i = 0; i < numSamples; ++i)
                {
                    const float m = mixSmooth.next();
                    const float fL = hp.L.process(lp.L.process(L[i]));
                    const float fR = hp.R.process(lp.R.process(R[i]));
                    modBufL[static_cast<size_t>(modWrite)] = fL;
                    modBufR[static_cast<size_t>(modWrite)] = fR;
                    const float dR = readDelay(modBufR, modSize, modWrite, haas);
                    modWrite = (modWrite + 1) % modSize;
                    float rvL = 0.0f, rvR = 0.0f;
                    reverb.processSample(fL, dR, rvL, rvR, ReverbType::Plate, 0.55f + p.p2 * 0.25f, 0.4f, 18.0f);
                    L[i] = sanitize(L[i] * (1.0f - m) + (fL * 0.72f + rvL * 0.55f) * m);
                    R[i] = sanitize(R[i] * (1.0f - m) + (dR * 0.72f + rvR * 0.55f) * m);
                }
                break;
            }
            case FxType::Doubler:
            {
                const float delayMsL = 9.0f + p.p1 * 18.0f;
                const float delayMsR = 14.0f + p.p1 * 22.0f;
                const float detuneDepth = 1.2f + p.p2 * 4.5f;
                lp.setLowPass(sr, 7800.0, 0.707);
                for (int i = 0; i < numSamples; ++i)
                {
                    const float m = mixSmooth.next();
                    lfoPhase += kTwoPi * 0.65 / sr;
                    if (lfoPhase >= kTwoPi) lfoPhase -= kTwoPi;
                    const float mL = static_cast<float>(std::sin(lfoPhase)) * detuneDepth;
                    const float mR = static_cast<float>(std::cos(lfoPhase)) * detuneDepth;
                    modBufL[static_cast<size_t>(modWrite)] = L[i];
                    modBufR[static_cast<size_t>(modWrite)] = R[i];
                    const float wL = lp.L.process(readDelay(modBufL, modSize, modWrite, static_cast<float>(sr * (delayMsL + mL) * 0.001)));
                    const float wR = lp.R.process(readDelay(modBufR, modSize, modWrite, static_cast<float>(sr * (delayMsR + mR) * 0.001)));
                    modWrite = (modWrite + 1) % modSize;
                    L[i] = sanitize(L[i] + wL * m * 0.68f);
                    R[i] = sanitize(R[i] + wR * m * 0.68f);
                }
                break;
            }
            case FxType::Filter:
            {
                const double q = 0.707 + p.p2 * 3.8;
                if (p.p1 < 0.5f)
                {
                    const double t = p.p1 * 2.0;
                    lp.setLowPass(sr, 180.0 * std::pow(90.0, t), q);
                    for (int i = 0; i < numSamples; ++i)
                    {
                        const float m = mixSmooth.next();
                        L[i] = sanitize(L[i] * (1.0f - m) + lp.L.process(L[i]) * m);
                        R[i] = sanitize(R[i] * (1.0f - m) + lp.R.process(R[i]) * m);
                    }
                }
                else
                {
                    const double t = (p.p1 - 0.5f) * 2.0;
                    hp.setHighPass(sr, 40.0 * std::pow(80.0, t), q);
                    for (int i = 0; i < numSamples; ++i)
                    {
                        const float m = mixSmooth.next();
                        L[i] = sanitize(L[i] * (1.0f - m) + hp.L.process(L[i]) * m);
                        R[i] = sanitize(R[i] * (1.0f - m) + hp.R.process(R[i]) * m);
                    }
                }
                break;
            }
            default:
                break;
        }
    }

private:
    static float readDelay(const std::vector<float>& buf, int size, int writeIdx, float delaySamples) noexcept
    {
        delaySamples = clampf(delaySamples, 1.0f, static_cast<float>(size - 2));
        float rp = static_cast<float>(writeIdx) - delaySamples;
        while (rp < 0.0f) rp += static_cast<float>(size);
        const int i0 = static_cast<int>(rp) % size;
        const int i1 = (i0 + 1) % size;
        const float f = rp - std::floor(rp);
        return buf[static_cast<size_t>(i0)] + f * (buf[static_cast<size_t>(i1)] - buf[static_cast<size_t>(i0)]);
    }

    double sr = 44100.0;
    std::vector<float> modBufL, modBufR, echoBufL, echoBufR;
    std::vector<float> dryScratchL, dryScratchR;
    int modWrite = 0, echoWrite = 0;
    double lfoPhase = 0.0;
    int holdCounter = 0;
    float heldL = 0.0f, heldR = 0.0f;
    StereoBiquad hp, lp;
    DcBlocker dcL, dcR;
    VocalReverb reverb;
    StudioPitchShifter formantShifter;
    SmoothedValue mixSmooth;
    FxType prevType = FxType::Off;
};

class FlavorModule
{
public:
    void prepare(double sampleRate, int maxBlockSize)
    {
        for (auto& slot : slots)
            slot.prepare(sampleRate, maxBlockSize);
    }

    void reset() noexcept
    {
        for (auto& slot : slots)
            slot.reset();
    }

    void process(float* L, float* R, int numSamples, const FlavorParams& p) noexcept
    {
        if (!p.enabled)
            return;

        if (!p.multiMode)
        {
            slots[0].process(L, R, numSamples, p.slots[0], p.bpm);
            return;
        }

        for (size_t i = 0; i < 3; ++i)
            slots[i].process(L, R, numSamples, p.slots[i], p.bpm);
    }

private:
    std::array<FxSlotProcessor, 3> slots {};
};

} // namespace voxachain::dsp
