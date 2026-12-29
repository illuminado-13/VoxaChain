#pragma once

#include "DspUtils.h"
#include <array>
#include <atomic>
#include <vector>

namespace voxachain::dsp
{

enum class ReverbType : int
{
    Hall = 0,
    Plate,
    Room,
    Chamber,
    Count
};

inline const char* getReverbTypeName(int idx) noexcept
{
    static constexpr const char* kNames[] = { "Hall", "Plate", "Room", "Chamber" };
    return kNames[std::clamp(idx, 0, 3)];
}

struct SpaceParams
{
    bool enabled = true;
    ReverbType reverbType = ReverbType::Plate;
    float reverbMix = 0.22f;
    float reverbDecay = 0.50f;
    float reverbPreDelayMs = 24.0f;
    float reverbDamp = 0.45f;
    float reverbLowCut = 220.0f;
    float delayMix = 0.18f;
    int delaySyncIndex = 2;
    float delayFeedback = 0.35f;
    bool delayPingPong = true;
    float delayLowCut = 300.0f;
    float delayHiCut = 4200.0f;
    float duckAmount = 0.38f;
    bool wetOnly = false;
    double bpm = 120.0;
};

// Modulated stereo vocal reverb tank (eliminates metallic comb ringing on long Hall/Plate tails)
class VocalReverb
{
public:
    void prepare(double sampleRate)
    {
        sr = std::max(8000.0, sampleRate);
        const double scale = sr / 44100.0;

        static constexpr std::array<int, 4> kCombBaseL = { 1557, 1617, 1491, 1422 };
        static constexpr std::array<int, 4> kCombBaseR = { 1580, 1640, 1514, 1445 };
        static constexpr std::array<int, 2> kApBaseL   = { 225, 556 };
        static constexpr std::array<int, 2> kApBaseR   = { 248, 579 };

        for (size_t i = 0; i < 4; ++i)
        {
            combL[i].assign(static_cast<size_t>(std::max(256, static_cast<int>(kCombBaseL[i] * scale * 1.45))), 0.0f);
            combR[i].assign(static_cast<size_t>(std::max(256, static_cast<int>(kCombBaseR[i] * scale * 1.45))), 0.0f);
            combLenL[i] = std::max(64, static_cast<int>(kCombBaseL[i] * scale));
            combLenR[i] = std::max(64, static_cast<int>(kCombBaseR[i] * scale));
        }
        for (size_t i = 0; i < 2; ++i)
        {
            apL[i].assign(static_cast<size_t>(std::max(64, static_cast<int>(kApBaseL[i] * scale * 1.3))), 0.0f);
            apR[i].assign(static_cast<size_t>(std::max(64, static_cast<int>(kApBaseR[i] * scale * 1.3))), 0.0f);
            apLenL[i] = std::max(32, static_cast<int>(kApBaseL[i] * scale));
            apLenR[i] = std::max(32, static_cast<int>(kApBaseR[i] * scale));
        }

        preDelayBufL.assign(static_cast<size_t>(sr * 0.2), 0.0f);
        preDelayBufR.assign(static_cast<size_t>(sr * 0.2), 0.0f);
        reset();
    }

    void reset() noexcept
    {
        for (size_t i = 0; i < 4; ++i)
        {
            std::fill(combL[i].begin(), combL[i].end(), 0.0f);
            std::fill(combR[i].begin(), combR[i].end(), 0.0f);
            combIdxL[i] = combIdxR[i] = 0;
            dampStateL[i] = dampStateR[i] = 0.0f;
        }
        for (size_t i = 0; i < 2; ++i)
        {
            std::fill(apL[i].begin(), apL[i].end(), 0.0f);
            std::fill(apR[i].begin(), apR[i].end(), 0.0f);
            apIdxL[i] = apIdxR[i] = 0;
        }
        std::fill(preDelayBufL.begin(), preDelayBufL.end(), 0.0f);
        std::fill(preDelayBufR.begin(), preDelayBufR.end(), 0.0f);
        preDelayIdx = 0;
        modPhase = 0.0;
    }

    void processSample(float inL, float inR, float& outL, float& outR,
                       ReverbType type, float decay, float damp, float preDelayMs) noexcept
    {
        const int pdSize = static_cast<int>(preDelayBufL.size());
        const int pdSamples = std::clamp(static_cast<int>(sr * clampf(preDelayMs, 0.0f, 150.0f) * 0.001), 0, pdSize - 2);
        preDelayBufL[static_cast<size_t>(preDelayIdx)] = inL;
        preDelayBufR[static_cast<size_t>(preDelayIdx)] = inR;
        const int rp = (preDelayIdx - pdSamples + pdSize) % pdSize;
        const float pdL = preDelayBufL[static_cast<size_t>(rp)];
        const float pdR = preDelayBufR[static_cast<size_t>(rp)];
        preDelayIdx = (preDelayIdx + 1) % pdSize;

        // Gentle chorus tank modulation (breaks metallic resonance!)
        modPhase += kTwoPi * 0.62 / sr;
        if (modPhase >= kTwoPi) modPhase -= kTwoPi;
        const float modDepth = static_cast<float>(sr * 0.00045); // ~0.45 ms lush shimmer

        float fbBase = 0.68f + clampf(decay, 0.0f, 1.0f) * 0.27f;
        float lenScale = 1.0f;
        float dampEff = clampf(damp, 0.05f, 0.90f);
        switch (type)
        {
            case ReverbType::Hall:    lenScale = 1.26f; fbBase = std::min(0.95f, fbBase + 0.03f); dampEff = clampf(dampEff + 0.08f, 0.1f, 0.92f); break;
            case ReverbType::Plate:   lenScale = 0.88f; dampEff = clampf(dampEff - 0.12f, 0.05f, 0.85f); break;
            case ReverbType::Room:    lenScale = 0.56f; fbBase *= 0.86f; break;
            case ReverbType::Chamber: lenScale = 1.05f; break;
            default: break;
        }

        const float monoIn = 0.5f * (pdL + pdR);
        float sumL = 0.0f, sumR = 0.0f;

        for (size_t i = 0; i < 4; ++i)
        {
            const float lfoL = static_cast<float>(std::sin(modPhase + static_cast<double>(i) * 1.57)) * modDepth;
            const float lfoR = static_cast<float>(std::cos(modPhase * 0.89 + static_cast<double>(i) * 1.21)) * modDepth;

            const int capL = static_cast<int>(combL[i].size());
            const int lL = std::clamp(static_cast<int>(combLenL[i] * lenScale), 32, capL - 8);
            const float oL = readMod(combL[i], capL, combIdxL[i], std::clamp(lfoL + static_cast<float>(lL) - 4.0f, 16.0f, static_cast<float>(capL - 2)));
            dampStateL[i] = oL * (1.0f - dampEff) + dampStateL[i] * dampEff;
            combL[i][static_cast<size_t>(combIdxL[i])] = sanitize(monoIn * 0.48f + dampStateL[i] * fbBase);
            combIdxL[i] = (combIdxL[i] + 1) % capL;
            sumL += oL;

            const int capR = static_cast<int>(combR[i].size());
            const int lR = std::clamp(static_cast<int>(combLenR[i] * lenScale), 32, capR - 8);
            const float oR = readMod(combR[i], capR, combIdxR[i], std::clamp(lfoR + static_cast<float>(lR) - 4.0f, 16.0f, static_cast<float>(capR - 2)));
            dampStateR[i] = oR * (1.0f - dampEff) + dampStateR[i] * dampEff;
            combR[i][static_cast<size_t>(combIdxR[i])] = sanitize(monoIn * 0.48f + dampStateR[i] * fbBase);
            combIdxR[i] = (combIdxR[i] + 1) % capR;
            sumR += oR;
        }

        float wL = sumL * 0.25f;
        float wR = sumR * 0.25f;
        constexpr float g = 0.5f;

        for (size_t i = 0; i < 2; ++i)
        {
            const float bL = apL[i][static_cast<size_t>(apIdxL[i])];
            apL[i][static_cast<size_t>(apIdxL[i])] = sanitize(wL + bL * g);
            wL = bL - wL * g;
            apIdxL[i] = (apIdxL[i] + 1) % apLenL[i];

            const float bR = apR[i][static_cast<size_t>(apIdxR[i])];
            apR[i][static_cast<size_t>(apIdxR[i])] = sanitize(wR + bR * g);
            wR = bR - wR * g;
            apIdxR[i] = (apIdxR[i] + 1) % apLenR[i];
        }

        outL = sanitize(wL);
        outR = sanitize(wR);
    }

private:
    static float readMod(const std::vector<float>& buf, int cap, int writeIdx, float delaySamples) noexcept
    {
        float rp = static_cast<float>(writeIdx) - delaySamples;
        while (rp < 0.0f) rp += static_cast<float>(cap);
        const int i0 = static_cast<int>(rp) % cap;
        const int i1 = (i0 + 1) % cap;
        const float frac = rp - std::floor(rp);
        return buf[static_cast<size_t>(i0)] + frac * (buf[static_cast<size_t>(i1)] - buf[static_cast<size_t>(i0)]);
    }

    double sr = 44100.0;
    std::array<std::vector<float>, 4> combL, combR;
    std::array<int, 4> combLenL {}, combLenR {}, combIdxL {}, combIdxR {};
    std::array<float, 4> dampStateL {}, dampStateR {};
    std::array<std::vector<float>, 2> apL, apR;
    std::array<int, 2> apLenL {}, apLenR {}, apIdxL {}, apIdxR {};
    std::vector<float> preDelayBufL, preDelayBufR;
    int preDelayIdx = 0;
    double modPhase = 0.0;
};

class SpaceModule
{
public:
    void prepare(double sampleRate)
    {
        sr = std::max(8000.0, sampleRate);
        reverb.prepare(sr);
        delayBufSize = static_cast<int>(sr * 4.5);
        delayL.assign(static_cast<size_t>(delayBufSize), 0.0f);
        delayR.assign(static_cast<size_t>(delayBufSize), 0.0f);
        delayWrite = 0;
        delayTimeSmooth.setTimeMs(40.0f, sr);
        revMixSmooth.setTimeMs(15.0f, sr);
        delMixSmooth.setTimeMs(15.0f, sr);
        reset();
    }

    void reset() noexcept
    {
        reverb.reset();
        std::fill(delayL.begin(), delayL.end(), 0.0f);
        std::fill(delayR.begin(), delayR.end(), 0.0f);
        delayWrite = 0;
        wowPhase = 0.0;
        revHp.reset();
        delHp.reset();
        delLp.reset();
        duckEnv = 0.0f;
        delayTimeSmooth.reset(static_cast<float>(sr * 0.25));
        revMixSmooth.reset(0.0f);
        delMixSmooth.reset(0.0f);
        duckDbAtomic.store(0.0f, std::memory_order_relaxed);
    }

    void process(float* L, float* R, int numSamples, const SpaceParams& p) noexcept
    {
        revMixSmooth.setTarget(p.enabled ? clampf(p.reverbMix, 0.0f, 1.0f) : 0.0f);
        delMixSmooth.setTarget(p.enabled ? clampf(p.delayMix, 0.0f, 1.0f) : 0.0f);

        if (!p.enabled && revMixSmooth.current < 0.0005f && delMixSmooth.current < 0.0005f)
        {
            duckDbAtomic.store(0.0f, std::memory_order_relaxed);
            return;
        }

        revHp.setHighPass(sr, clampf(p.reverbLowCut, 60.0f, 600.0f), 0.7071);
        delHp.setHighPass(sr, clampf(p.delayLowCut, 80.0f, 1000.0f), 0.7071);
        delLp.setLowPass(sr, clampf(p.delayHiCut, 1200.0f, 14000.0f), 0.7071);

        const double bpm = clampd(p.bpm, 50.0, 220.0);
        const double beats = syncDivisionToBeats(p.delaySyncIndex);
        const float targetDelaySamples = clampf(static_cast<float>((60.0 / bpm) * beats * sr), 64.0f, static_cast<float>(delayBufSize - 24));
        delayTimeSmooth.setTarget(targetDelaySamples);

        const float fb = clampf(p.delayFeedback, 0.0f, 0.90f);
        const float duckAtt = static_cast<float>(std::exp(-1.0 / std::max(1.0, sr * 0.015)));
        const float duckRel = static_cast<float>(std::exp(-1.0 / std::max(1.0, sr * 0.240)));
        const float wowDepth = static_cast<float>(sr * 0.00055); // gentle analog tape wow

        float maxDuckDb = 0.0f;

        for (int i = 0; i < numSamples; ++i)
        {
            const float dryL = L[i];
            const float dryR = R[i];
            const float rMix = revMixSmooth.next();
            const float dMix = delMixSmooth.next();

            // Smart ducking envelope follower from vocal lead
            const float det = std::max(std::abs(dryL), std::abs(dryR));
            const float dc = det > duckEnv ? duckAtt : duckRel;
            duckEnv = dc * duckEnv + (1.0f - dc) * det;
            const float duckGain = 1.0f - clampf(p.duckAmount, 0.0f, 1.0f) * clampf(duckEnv * 4.5f, 0.0f, 0.88f);
            maxDuckDb = std::max(maxDuckDb, -gainToDb(std::max(duckGain, 0.05f)));

            // 1) Modulated Reverb send
            float rvL = 0.0f, rvR = 0.0f;
            if (rMix > 0.001f || p.wetOnly)
            {
                reverb.processSample(revHp.L.process(dryL), revHp.R.process(dryR), rvL, rvR,
                                     p.reverbType, p.reverbDecay, p.reverbDamp, p.reverbPreDelayMs);
            }

            // 2) Tempo-synced Analog Tape Delay with subtle wow/flutter
            wowPhase += kTwoPi * 0.82 / sr;
            if (wowPhase >= kTwoPi) wowPhase -= kTwoPi;
            const float wow = static_cast<float>(std::sin(wowPhase)) * wowDepth;
            const float dSamples = clampf(delayTimeSmooth.next() + wow, 32.0f, static_cast<float>(delayBufSize - 4));
            float rp = static_cast<float>(delayWrite) - dSamples;
            while (rp < 0.0f) rp += static_cast<float>(delayBufSize);
            const int i0 = static_cast<int>(rp) % delayBufSize;
            const int i1 = (i0 + 1) % delayBufSize;
            const float frac = rp - std::floor(rp);

            float dlOut = delayL[static_cast<size_t>(i0)] + frac * (delayL[static_cast<size_t>(i1)] - delayL[static_cast<size_t>(i0)]);
            float drOut = delayR[static_cast<size_t>(i0)] + frac * (delayR[static_cast<size_t>(i1)] - delayR[static_cast<size_t>(i0)]);

            dlOut = softClipPadé(delLp.L.process(delHp.L.process(dlOut)));
            drOut = softClipPadé(delLp.R.process(delHp.R.process(drOut)));

            if (p.delayPingPong)
            {
                const float mono = 0.5f * (dryL + dryR);
                delayL[static_cast<size_t>(delayWrite)] = sanitize(mono + drOut * fb);
                delayR[static_cast<size_t>(delayWrite)] = sanitize(dlOut * fb);
            }
            else
            {
                delayL[static_cast<size_t>(delayWrite)] = sanitize(dryL + dlOut * fb);
                delayR[static_cast<size_t>(delayWrite)] = sanitize(dryR + drOut * fb);
            }
            delayWrite = (delayWrite + 1) % delayBufSize;

            const float wetL = (rvL * rMix + dlOut * dMix) * duckGain;
            const float wetR = (rvR * rMix + drOut * dMix) * duckGain;

            if (p.wetOnly)
            {
                L[i] = sanitize(wetL);
                R[i] = sanitize(wetR);
            }
            else
            {
                L[i] = sanitize(dryL + wetL);
                R[i] = sanitize(dryR + wetR);
            }
        }

        const float prev = duckDbAtomic.load(std::memory_order_relaxed);
        duckDbAtomic.store(maxDuckDb > prev ? maxDuckDb : prev * 0.85f + maxDuckDb * 0.15f, std::memory_order_relaxed);
    }

    float getDuckAmountDb() const noexcept { return duckDbAtomic.load(std::memory_order_relaxed); }

private:
    double sr = 44100.0;
    VocalReverb reverb;
    StereoBiquad revHp, delHp, delLp;
    std::vector<float> delayL, delayR;
    int delayBufSize = 198450;
    int delayWrite = 0;
    double wowPhase = 0.0;
    float duckEnv = 0.0f;
    SmoothedValue delayTimeSmooth, revMixSmooth, delMixSmooth;
    std::atomic<float> duckDbAtomic { 0.0f };
};

} // namespace voxachain::dsp
