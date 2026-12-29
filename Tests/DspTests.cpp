#include "Core/FactoryPresets.h"
#include "Core/Parameters.h"
#include "DSP/VocalChainEngine.h"
#include <cassert>
#include <cmath>
#include <iostream>
#include <vector>

using namespace voxachain::dsp;
using namespace voxachain::core;

static bool allFinite(const std::vector<float>& L, const std::vector<float>& R)
{
    for (size_t i = 0; i < L.size(); ++i)
        if (!std::isfinite(L[i]) || !std::isfinite(R[i]))
            return false;
    return true;
}

static float rmsOf(const std::vector<float>& v)
{
    double sum = 0.0;
    for (float x : v) sum += static_cast<double>(x) * static_cast<double>(x);
    return !v.empty() ? static_cast<float>(std::sqrt(sum / static_cast<double>(v.size()))) : 0.0f;
}

static int runTest(const char* name, bool ok)
{
    std::cout << (ok ? "[PASS] " : "[FAIL] ") << name << "\n";
    return ok ? 0 : 1;
}

int main()
{
    int failures = 0;
    constexpr double sr = 48000.0;
    constexpr int blockSize = 512;

    // 1) Factory presets count check
    failures += runTest("Factory vocal presets == 88 (40 LEAD + 20 DUBS + 28 VFX)",
                        getFactoryVocalPresets().size() == 88);
    failures += runTest("Factory Multi-FX recipes == 50",
                        getFactoryMultiFxRecipes().size() == 50);

    // 2) Pitch Detector accuracy on synthetic 220 Hz sine
    PitchDetector det;
    det.prepare(sr);
    for (int i = 0; i < 4096; ++i)
        det.pushSample(0.5f * static_cast<float>(std::sin(kTwoPi * 220.0 * i / sr)));
    failures += runTest("PitchDetector tracks 220 Hz within +/- 2 Hz",
                        det.isVoiced() && std::abs(det.getFrequencyHz() - 220.0f) < 2.0f);

    // 3) Scale quantization check
    const float q = quantizeMidiToScale(61.1f, 0, ScaleType::Minor);
    failures += runTest("Scale quantizer snaps out-of-scale pitch into C minor",
                        q == 60.0f || q == 62.0f);

    // 4) Preamp oversampling modes (1x, 2x, 4x) produce finite audio and report expected latency
    PreampModule pre;
    pre.prepare(sr, blockSize);
    PreampParams pp;
    pp.enabled = true;
    pp.drive = 0.72f;
    pp.lowLatency = false;
    pp.oversamplingMode = 0;
    const int osLat1 = pre.getLatencySamples(pp);
    pp.oversamplingMode = 1;
    const int osLat2 = pre.getLatencySamples(pp);
    pp.oversamplingMode = 2;
    const int osLat4 = pre.getLatencySamples(pp);
    pp.lowLatency = true;
    const int osLatLL = pre.getLatencySamples(pp);

    std::vector<float> pL(blockSize), pR(blockSize);
    bool preOk = true;
    for (int mode = 0; mode <= 2; ++mode)
    {
        pp.lowLatency = false;
        pp.oversamplingMode = mode;
        for (int i = 0; i < blockSize; ++i)
            pL[i] = pR[i] = 0.5f * static_cast<float>(std::sin(kTwoPi * 1200.0 * i / sr));
        pre.process(pL.data(), pR.data(), blockSize, pp);
        if (!allFinite(pL, pR) || rmsOf(pL) < 0.05f)
            preOk = false;
    }
    failures += runTest("Preamp 1x/2x/4x oversampling runs clean & finite", preOk);
    failures += runTest("Preamp OS latency scales 1x (0) <= 2x < 4x & forces 0 in LOW LAT",
                        osLat1 == 0 && osLat2 > 0 && osLat4 > osLat2 && osLatLL == 0);

    // 5) Full VocalChainEngine stress test across all 13 FX, 6 preamps, 4 reverbs, 3 comp chars, 2x/4x OS, Low-Lat crossfade
    VocalChainEngine engine;
    engine.prepare(sr, blockSize);

    ChainParams p;
    p.tune.enabled = true;
    p.tune.retuneSpeed = 0.85f;
    p.harmony.enabled = true;
    p.harmony.mix = 0.35f;
    p.preamp.enabled = true;
    p.preamp.oversamplingMode = 1;
    p.air.enabled = true;
    p.air.amount = 0.45f;
    p.eq.enabled = true;
    p.eq.graphicBands[0] = { true, 320.0f, -3.5f, 1.8f };
    p.eq.graphicBands[1] = { true, 3400.0f, +2.5f, 1.2f };
    p.dyn.enabled = true;
    p.dyn.compAmount = 0.65f;
    p.dyn.tape = 0.40f;
    p.dyn.deEssAmount = 0.5f;
    p.dyn.gateAmount = 0.3f;
    p.space.enabled = true;
    p.space.reverbMix = 0.25f;
    p.space.delayMix = 0.20f;
    p.space.duckAmount = 0.65f;
    p.flavor.enabled = true;
    p.flavor.multiMode = true;

    std::vector<float> L(blockSize), R(blockSize);
    bool allClean = true;
    float totalOutRms = 0.0f;

    for (int fx = 0; fx < static_cast<int>(FxType::Count); ++fx)
    {
        p.preamp.model = static_cast<PreampModel>(fx % 6);
        p.preamp.oversamplingMode = (fx % 3);
        p.dyn.character = static_cast<CompCharacter>(fx % 3);
        p.space.reverbType = static_cast<ReverbType>(fx % 4);
        p.lowLatency = (fx % 4 == 0); // exercise click-free dual-engine crossfade!
        p.flavor.slots[0] = { static_cast<FxType>(fx), 0.5f, 0.5f, 0.5f };
        p.flavor.slots[1] = { FxType::Doubler, 0.4f, 0.4f, 0.35f };
        p.flavor.slots[2] = { FxType::Phone, 0.5f, 0.4f, 0.30f };

        for (int blk = 0; blk < 6; ++blk)
        {
            for (int i = 0; i < blockSize; ++i)
            {
                const int n = (fx * 6 + blk) * blockSize + i;
                const float s = 0.35f * static_cast<float>(std::sin(kTwoPi * 247.0 * n / sr)
                                + 0.25 * std::sin(kTwoPi * 494.0 * n / sr)
                                + 0.12 * std::sin(kTwoPi * 5800.0 * n / sr));
                L[i] = R[i] = s;
            }
            engine.processBlock(L.data(), R.data(), blockSize, p);
            if (!allFinite(L, R))
                allClean = false;
            totalOutRms += rmsOf(L);
        }
    }
    failures += runTest("Full chain + crossfade + OS finite across all 13 FX & 6 preamps", allClean);
    failures += runTest("Full chain outputs non-silent processed audio", totalOutRms > 0.5f);
    failures += runTest("Smart Ducking telemetry reports active wet ducking > 0 dB", engine.getDuckAmountDb() > 0.1f);
    failures += runTest("RMS & Peak meters report sensible levels",
                        engine.getOutPeakDb() > -40.0f && engine.getOutRmsDb() <= engine.getOutPeakDb() + 0.5f);

    // 6) Total Latency reporting
    p.preamp.oversamplingMode = 2;
    p.lowLatency = false;
    const int latStudio = engine.getLatencySamples(p);
    p.lowLatency = true;
    const int latLow = engine.getLatencySamples(p);
    failures += runTest("Low-Latency reduces total chain latency (Tune + Preamp OS)", latLow > 0 && latLow < latStudio);

    // 7) Bypass clean zero latency
    engine.reset();
    ChainParams bp;
    bp.bypass = true;
    for (int i = 0; i < blockSize; ++i)
        L[i] = R[i] = 0.4f * static_cast<float>(std::sin(kTwoPi * 440.0 * i / sr));
    const auto origL = L;
    engine.processBlock(L.data(), R.data(), blockSize, bp);
    float maxDiff = 0.0f;
    for (int i = 0; i < blockSize; ++i)
        maxDiff = std::max(maxDiff, std::abs(L[i] - origL[i]));
    failures += runTest("Bypass passes audio cleanly with zero latency", maxDiff < 1.0e-4f && engine.getLatencySamples(bp) == 0);

    // 8) Graphic EQ magnitude curve
    VoxEqParams eqp;
    eqp.enabled = true;
    eqp.lowCutHz = 20.0f;
    eqp.hiCutHz = 20000.0f;
    eqp.graphicBands[0] = { true, 1000.0f, 6.0f, 1.4f };
    const float magAt1k = VoxEQModule::computeTotalMagnitudeDb(eqp, 1000.0, sr);
    failures += runTest("Graphic EQ curve reflects +6 dB boost at 1 kHz", std::abs(magAt1k - 6.0f) < 0.3f);

    std::cout << "\nPreamp OS latency: 1x=" << osLat1 << ", 2x=" << osLat2 << ", 4x=" << osLat4 << ", LowLat=" << osLatLL << " samples\n";
    std::cout << "Total Chain latency: Studio(4xOS)=" << latStudio << " samples (" << (1000.0 * latStudio / sr) << " ms)"
              << ", LowLat=" << latLow << " samples (" << (1000.0 * latLow / sr) << " ms)\n";
    std::cout << "Duck=" << engine.getDuckAmountDb() << " dB, OutRMS=" << engine.getOutRmsDb() << " dB, OutPeak=" << engine.getOutPeakDb() << " dB\n";
    std::cout << (failures == 0 ? "ALL TESTS PASSED!\n" : "SOME TESTS FAILED!\n");
    return failures;
}
