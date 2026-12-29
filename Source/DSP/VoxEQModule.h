#pragma once

#include "DspUtils.h"
#include <array>
#include <atomic>

namespace voxachain::dsp
{

static constexpr int kMaxGraphicEqBands = 8;

struct GraphicEqBand
{
    bool active = false;
    float freqHz = 1000.0f;  // 20..20000
    float gainDb = 0.0f;     // -15..+15
    float q = 1.4f;          // 0.3..10.0
};

struct VoxEqParams
{
    bool enabled = true;
    float lowCutHz = 85.0f;   // 20..400
    float hiCutHz = 18500.0f; // 4000..20000
    float subDb = 0.0f;       // -12..+12 @ 68 Hz shelf
    float b40Db = 0.0f;       // -12..+12 @ 40 Hz
    float b160Db = 0.0f;      // -12..+12 @ 160 Hz
    float b650Db = 0.0f;      // -12..+12 @ 650 Hz
    float b2k5Db = 0.0f;      // -12..+12 @ 2.5 kHz
    float trimDb = 0.0f;      // -12..+12 dB
    std::array<GraphicEqBand, kMaxGraphicEqBands> graphicBands {};
    int soloBandIndex = -1;   // -1 = normal, 0..7 = solo graphic band
};

class VoxEQModule
{
public:
    void prepare(double sampleRate)
    {
        sr = std::max(8000.0, sampleRate);
        trimSmooth.setTimeMs(10.0f, sr);
        reset();
    }

    void reset() noexcept
    {
        lowCut.reset();
        hiCut.reset();
        subShelf.reset();
        b40.reset();
        b160.reset();
        b650.reset();
        b2k5.reset();
        for (auto& g : gBands) g.reset();
        soloBp.reset();
        spectrumWrite = 0;
        std::fill(spectrumRing.begin(), spectrumRing.end(), 0.0f);
        filtersValid = false;
    }

    void setSoloBand(int bandIdx) noexcept { uiSoloBand.store(bandIdx, std::memory_order_relaxed); }
    int getSoloBand() const noexcept { return uiSoloBand.load(std::memory_order_relaxed); }
    double getSampleRate() const noexcept { return sr; }

    void process(float* L, float* R, int numSamples, const VoxEqParams& p) noexcept
    {
        // Always feed live spectrum buffer even when bypassed so user can inspect raw vocal
        for (int i = 0; i < numSamples; ++i)
        {
            spectrumRing[static_cast<size_t>(spectrumWrite)] = 0.5f * (L[i] + R[i]);
            spectrumWrite = (spectrumWrite + 1) % kSpectrumRingSize;
        }

        if (!p.enabled)
            return;

        updateFiltersIfChanged(p);
        trimSmooth.setTarget(dbToGain(clampf(p.trimDb, -12.0f, 12.0f)));

        // Frequency audition solo mode (supports UI right-click hold or param solo)
        const int soloIdx = p.soloBandIndex >= 0 ? p.soloBandIndex : uiSoloBand.load(std::memory_order_relaxed);
        if (soloIdx >= 0 && soloIdx < kMaxGraphicEqBands && p.graphicBands[static_cast<size_t>(soloIdx)].active)
        {
            const auto& gb = p.graphicBands[static_cast<size_t>(soloIdx)];
            soloBp.setBandPass(sr, gb.freqHz, clampf(gb.q * 1.4f, 0.8f, 8.0f));
            for (int i = 0; i < numSamples; ++i)
            {
                L[i] = sanitize(soloBp.L.process(L[i]) * 1.9f);
                R[i] = sanitize(soloBp.R.process(R[i]) * 1.9f);
            }
            return;
        }

        for (int i = 0; i < numSamples; ++i)
        {
            float sL = L[i];
            float sR = R[i];

            sL = lowCut.L.process(sL);   sR = lowCut.R.process(sR);
            sL = hiCut.L.process(sL);    sR = hiCut.R.process(sR);
            sL = subShelf.L.process(sL); sR = subShelf.R.process(sR);
            sL = b40.L.process(sL);      sR = b40.R.process(sR);
            sL = b160.L.process(sL);     sR = b160.R.process(sR);
            sL = b650.L.process(sL);     sR = b650.R.process(sR);
            sL = b2k5.L.process(sL);     sR = b2k5.R.process(sR);

            for (size_t b = 0; b < kMaxGraphicEqBands; ++b)
            {
                if (p.graphicBands[b].active)
                {
                    sL = gBands[b].L.process(sL);
                    sR = gBands[b].R.process(sR);
                }
            }

            const float tr = trimSmooth.next();
            L[i] = sanitize(sL * tr);
            R[i] = sanitize(sR * tr);
        }
    }

    static float computeTotalMagnitudeDb(const VoxEqParams& p, double freqHz, double sampleRate) noexcept
    {
        if (!p.enabled)
            return 0.0f;

        Biquad tmp;
        double db = 0.0;
        if (p.lowCutHz > 22.0f) { tmp.setHighPass(sampleRate, p.lowCutHz, 0.7071); db += tmp.magnitudeDbAt(freqHz, sampleRate); }
        if (p.hiCutHz < 19800.0f) { tmp.setLowPass(sampleRate, p.hiCutHz, 0.7071); db += tmp.magnitudeDbAt(freqHz, sampleRate); }
        tmp.setLowShelf(sampleRate, 68.0, p.subDb, 0.7071); db += tmp.magnitudeDbAt(freqHz, sampleRate);
        tmp.setPeak(sampleRate, 40.0, 1.0, p.b40Db); db += tmp.magnitudeDbAt(freqHz, sampleRate);
        tmp.setPeak(sampleRate, 160.0, 0.9, p.b160Db); db += tmp.magnitudeDbAt(freqHz, sampleRate);
        tmp.setPeak(sampleRate, 650.0, 1.0, p.b650Db); db += tmp.magnitudeDbAt(freqHz, sampleRate);
        tmp.setPeak(sampleRate, 2500.0, 0.95, p.b2k5Db); db += tmp.magnitudeDbAt(freqHz, sampleRate);
        for (size_t i = 0; i < kMaxGraphicEqBands; ++i)
        {
            const auto& gb = p.graphicBands[i];
            if (gb.active && std::abs(gb.gainDb) > 0.01f)
            {
                tmp.setPeak(sampleRate, gb.freqHz, gb.q, gb.gainDb);
                db += tmp.magnitudeDbAt(freqHz, sampleRate);
            }
        }
        return static_cast<float>(db);
    }

    void copySpectrumWindow(float* dest, int count) const noexcept
    {
        const int n = std::min(count, kSpectrumRingSize);
        const int w = spectrumWrite;
        for (int i = 0; i < n; ++i)
        {
            const int idx = (w - n + i + kSpectrumRingSize) % kSpectrumRingSize;
            dest[i] = spectrumRing[static_cast<size_t>(idx)];
        }
    }

private:
    static bool differs(float a, float b) noexcept { return std::abs(a - b) > 0.001f; }

    void updateFiltersIfChanged(const VoxEqParams& p) noexcept
    {
        if (!filtersValid || differs(p.lowCutHz, cached.lowCutHz))
        {
            if (p.lowCutHz > 22.0f) lowCut.setHighPass(sr, p.lowCutHz, 0.7071); else lowCut.setBypass();
        }
        if (!filtersValid || differs(p.hiCutHz, cached.hiCutHz))
        {
            if (p.hiCutHz < 19800.0f) hiCut.setLowPass(sr, p.hiCutHz, 0.7071); else hiCut.setBypass();
        }
        if (!filtersValid || differs(p.subDb, cached.subDb))   subShelf.setLowShelf(sr, 68.0, p.subDb, 0.7071);
        if (!filtersValid || differs(p.b40Db, cached.b40Db))   b40.setPeak(sr, 40.0, 1.0, p.b40Db);
        if (!filtersValid || differs(p.b160Db, cached.b160Db)) b160.setPeak(sr, 160.0, 0.9, p.b160Db);
        if (!filtersValid || differs(p.b650Db, cached.b650Db)) b650.setPeak(sr, 650.0, 1.0, p.b650Db);
        if (!filtersValid || differs(p.b2k5Db, cached.b2k5Db)) b2k5.setPeak(sr, 2500.0, 0.95, p.b2k5Db);

        for (size_t i = 0; i < kMaxGraphicEqBands; ++i)
        {
            const auto& gb = p.graphicBands[i];
            const auto& cg = cached.graphicBands[i];
            if (!filtersValid || gb.active != cg.active || differs(gb.freqHz, cg.freqHz)
                || differs(gb.gainDb, cg.gainDb) || differs(gb.q, cg.q))
            {
                if (gb.active) gBands[i].setPeak(sr, gb.freqHz, gb.q, gb.gainDb);
                else gBands[i].setBypass();
            }
        }
        cached = p;
        filtersValid = true;
    }

    static constexpr int kSpectrumRingSize = 2048;
    double sr = 44100.0;
    StereoBiquad lowCut, hiCut, subShelf, b40, b160, b650, b2k5;
    std::array<StereoBiquad, kMaxGraphicEqBands> gBands {};
    StereoBiquad soloBp;
    SmoothedValue trimSmooth;
    std::array<float, kSpectrumRingSize> spectrumRing {};
    int spectrumWrite = 0;
    VoxEqParams cached {};
    bool filtersValid = false;
    std::atomic<int> uiSoloBand { -1 };
};

} // namespace voxachain::dsp
