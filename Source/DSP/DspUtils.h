#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace voxachain::dsp
{

constexpr double kPi = 3.14159265358979323846;
constexpr double kTwoPi = 2.0 * kPi;

inline float clampf(float x, float lo, float hi) noexcept
{
    return std::max(lo, std::min(hi, x));
}

inline double clampd(double x, double lo, double hi) noexcept
{
    return std::max(lo, std::min(hi, x));
}

inline float dbToGain(float db) noexcept
{
    return std::pow(10.0f, db * 0.05f);
}

inline float gainToDb(float gain) noexcept
{
    return 20.0f * std::log10(std::max(gain, 1.0e-6f));
}

inline float sanitize(float x) noexcept
{
    if (!std::isfinite(x))
        return 0.0f;
    return std::abs(x) < 1.0e-25f ? 0.0f : x;
}

inline float softClipTanh(float x) noexcept
{
    return std::tanh(x);
}

// Fast rational soft clip for warm analog knees
inline float softClipPade(float x) noexcept
{
    x = clampf(x, -3.0f, 3.0f);
    const float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

inline float freqToMidi(float freqHz) noexcept
{
    if (freqHz <= 1.0f)
        return 0.0f;
    return 69.0f + 12.0f * std::log2(freqHz / 440.0f);
}

inline float midiToFreq(float midi) noexcept
{
    return 440.0f * std::pow(2.0f, (midi - 69.0f) / 12.0f);
}

// Musical scales bitmasks (pitch class 0 = C, ..., 11 = B)
enum class ScaleType : int
{
    Chromatic = 0,
    Major,
    Minor,
    HarmonicMinor,
    MelodicMinor,
    MinorPentatonic,
    MajorPentatonic,
    Dorian,
    Phrygian,
    Count
};

inline std::array<bool, 12> getScaleMask(ScaleType scale) noexcept
{
    switch (scale)
    {
        case ScaleType::Major:           return {1,0,1,0,1,1,0,1,0,1,0,1};
        case ScaleType::Minor:           return {1,0,1,1,0,1,0,1,1,0,1,0};
        case ScaleType::HarmonicMinor:   return {1,0,1,1,0,1,0,1,1,0,0,1};
        case ScaleType::MelodicMinor:    return {1,0,1,1,0,1,0,1,0,1,0,1};
        case ScaleType::MinorPentatonic: return {1,0,0,1,0,1,0,1,0,0,1,0};
        case ScaleType::MajorPentatonic: return {1,0,1,0,1,0,0,1,0,1,0,0};
        case ScaleType::Dorian:          return {1,0,1,1,0,1,0,1,0,1,1,0};
        case ScaleType::Phrygian:        return {1,1,0,1,0,1,0,1,1,0,1,0};
        case ScaleType::Chromatic:
        default:                         return {1,1,1,1,1,1,1,1,1,1,1,1};
    }
}

inline const char* getScaleName(int idx) noexcept
{
    static constexpr const char* kNames[] = {
        "Chromatic", "Major", "Minor", "Harm Minor",
        "Mel Minor", "Min Pent", "Maj Pent", "Dorian", "Phrygian"
    };
    return kNames[std::clamp(idx, 0, static_cast<int>(ScaleType::Count) - 1)];
}

inline const char* getNoteName(int pitchClass) noexcept
{
    static constexpr const char* kNames[] = {
        "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"
    };
    return kNames[((pitchClass % 12) + 12) % 12];
}

// Quantize a continuous MIDI pitch to the nearest allowed note in key+scale
inline float quantizeMidiToScale(float midiNote, int keyRoot, ScaleType scale) noexcept
{
    const auto mask = getScaleMask(scale);
    const int base = static_cast<int>(std::round(midiNote));
    float bestMidi = static_cast<float>(base);
    float bestDist = 100.0f;

    for (int offset = -2; offset <= 2; ++offset)
    {
        const int cand = base + offset;
        const int pc = ((cand - keyRoot) % 12 + 12) % 12;
        if (mask[static_cast<size_t>(pc)])
        {
            const float d = std::abs(midiNote - static_cast<float>(cand));
            if (d < bestDist)
            {
                bestDist = d;
                bestMidi = static_cast<float>(cand);
            }
        }
    }
    return bestMidi;
}

// Shift a quantized MIDI note by diatonic scale steps (e.g. +2 = diatonic 3rd, +4 = 5th)
inline float shiftDiatonic(float midiNote, int keyRoot, ScaleType scale, int scaleSteps) noexcept
{
    if (scaleSteps == 0)
        return midiNote;
    if (scale == ScaleType::Chromatic)
        return midiNote + static_cast<float>(scaleSteps);

    const auto mask = getScaleMask(scale);
    int current = static_cast<int>(std::round(quantizeMidiToScale(midiNote, keyRoot, scale)));
    const int dir = scaleSteps > 0 ? 1 : -1;
    int remaining = std::abs(scaleSteps);
    int guard = 0;
    while (remaining > 0 && guard < 48)
    {
        current += dir;
        ++guard;
        const int pc = ((current - keyRoot) % 12 + 12) % 12;
        if (mask[static_cast<size_t>(pc)])
            --remaining;
    }
    return static_cast<float>(current);
}

// One-pole parameter smoother
struct SmoothedValue
{
    float current = 0.0f;
    float target = 0.0f;
    float coeff = 0.01f;

    void setTimeMs(float timeMs, double sampleRate) noexcept
    {
        if (timeMs <= 0.01f || sampleRate <= 0.0)
        {
            coeff = 1.0f;
            return;
        }
        const double samples = sampleRate * (timeMs * 0.001);
        coeff = static_cast<float>(1.0 - std::exp(-1.0 / std::max(1.0, samples)));
    }

    void reset(float value) noexcept
    {
        current = target = value;
    }

    void setTarget(float value) noexcept
    {
        target = value;
    }

    float next() noexcept
    {
        current += coeff * (target - current);
        return current;
    }
};

// Direct Form II Transposed Biquad Filter (real-time safe, crisp phase response)
struct Biquad
{
    double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;
    double z1 = 0.0, z2 = 0.0;

    void reset() noexcept { z1 = z2 = 0.0; }

    void setBypass() noexcept
    {
        b0 = 1.0; b1 = 0.0; b2 = 0.0; a1 = 0.0; a2 = 0.0;
    }

    void normalize(double a0) noexcept
    {
        const double inv = 1.0 / std::max(std::abs(a0), 1.0e-12);
        b0 *= inv; b1 *= inv; b2 *= inv; a1 *= inv; a2 *= inv;
    }

    void setHighPass(double sampleRate, double freqHz, double q = 0.7071) noexcept
    {
        freqHz = clampd(freqHz, 10.0, sampleRate * 0.45);
        const double w0 = kTwoPi * freqHz / sampleRate;
        const double cosW = std::cos(w0);
        const double alpha = std::sin(w0) / (2.0 * std::max(q, 0.1));
        b0 = (1.0 + cosW) * 0.5;
        b1 = -(1.0 + cosW);
        b2 = (1.0 + cosW) * 0.5;
        const double a0 = 1.0 + alpha;
        a1 = -2.0 * cosW;
        a2 = 1.0 - alpha;
        normalize(a0);
    }

    void setLowPass(double sampleRate, double freqHz, double q = 0.7071) noexcept
    {
        freqHz = clampd(freqHz, 20.0, sampleRate * 0.47);
        const double w0 = kTwoPi * freqHz / sampleRate;
        const double cosW = std::cos(w0);
        const double alpha = std::sin(w0) / (2.0 * std::max(q, 0.1));
        b0 = (1.0 - cosW) * 0.5;
        b1 = 1.0 - cosW;
        b2 = (1.0 - cosW) * 0.5;
        const double a0 = 1.0 + alpha;
        a1 = -2.0 * cosW;
        a2 = 1.0 - alpha;
        normalize(a0);
    }

    void setBandPass(double sampleRate, double freqHz, double q = 1.2) noexcept
    {
        freqHz = clampd(freqHz, 20.0, sampleRate * 0.45);
        const double w0 = kTwoPi * freqHz / sampleRate;
        const double sinW = std::sin(w0);
        const double cosW = std::cos(w0);
        const double alpha = sinW / (2.0 * std::max(q, 0.1));
        b0 = alpha;
        b1 = 0.0;
        b2 = -alpha;
        const double a0 = 1.0 + alpha;
        a1 = -2.0 * cosW;
        a2 = 1.0 - alpha;
        normalize(a0);
    }

    void setPeak(double sampleRate, double freqHz, double q, double gainDb) noexcept
    {
        if (std::abs(gainDb) < 0.01)
        {
            setBypass();
            return;
        }
        freqHz = clampd(freqHz, 15.0, sampleRate * 0.46);
        const double A = std::pow(10.0, gainDb / 40.0);
        const double w0 = kTwoPi * freqHz / sampleRate;
        const double sinW = std::sin(w0);
        const double cosW = std::cos(w0);
        const double alpha = sinW / (2.0 * std::max(q, 0.1));
        b0 = 1.0 + alpha * A;
        b1 = -2.0 * cosW;
        b2 = 1.0 - alpha * A;
        const double a0 = 1.0 + alpha / A;
        a1 = -2.0 * cosW;
        a2 = 1.0 - alpha / A;
        normalize(a0);
    }

    void setLowShelf(double sampleRate, double freqHz, double gainDb, double q = 0.7071) noexcept
    {
        if (std::abs(gainDb) < 0.01)
        {
            setBypass();
            return;
        }
        freqHz = clampd(freqHz, 15.0, sampleRate * 0.45);
        const double A = std::pow(10.0, gainDb / 40.0);
        const double w0 = kTwoPi * freqHz / sampleRate;
        const double sinW = std::sin(w0);
        const double cosW = std::cos(w0);
        const double alpha = sinW / (2.0 * std::max(q, 0.1));
        const double sqA2 = 2.0 * std::sqrt(A) * alpha;
        b0 = A * ((A + 1.0) - (A - 1.0) * cosW + sqA2);
        b1 = 2.0 * A * ((A - 1.0) - (A + 1.0) * cosW);
        b2 = A * ((A + 1.0) - (A - 1.0) * cosW - sqA2);
        const double a0 = (A + 1.0) + (A - 1.0) * cosW + sqA2;
        a1 = -2.0 * ((A - 1.0) + (A + 1.0) * cosW);
        a2 = (A + 1.0) + (A - 1.0) * cosW - sqA2;
        normalize(a0);
    }

    void setHighShelf(double sampleRate, double freqHz, double gainDb, double q = 0.7071) noexcept
    {
        if (std::abs(gainDb) < 0.01)
        {
            setBypass();
            return;
        }
        freqHz = clampd(freqHz, 20.0, sampleRate * 0.47);
        const double A = std::pow(10.0, gainDb / 40.0);
        const double w0 = kTwoPi * freqHz / sampleRate;
        const double sinW = std::sin(w0);
        const double cosW = std::cos(w0);
        const double alpha = sinW / (2.0 * std::max(q, 0.1));
        const double sqA2 = 2.0 * std::sqrt(A) * alpha;
        b0 = A * ((A + 1.0) + (A - 1.0) * cosW + sqA2);
        b1 = -2.0 * A * ((A - 1.0) + (A + 1.0) * cosW);
        b2 = A * ((A + 1.0) + (A - 1.0) * cosW - sqA2);
        const double a0 = (A + 1.0) - (A - 1.0) * cosW + sqA2;
        a1 = 2.0 * ((A - 1.0) - (A + 1.0) * cosW);
        a2 = (A + 1.0) - (A - 1.0) * cosW - sqA2;
        normalize(a0);
    }

    float process(float x) noexcept
    {
        const double in = static_cast<double>(x);
        const double out = b0 * in + z1;
        z1 = b1 * in - a1 * out + z2;
        z2 = b2 * in - a2 * out;
        return sanitize(static_cast<float>(out));
    }

    // Magnitude response in dB at frequency f (for interactive EQ curve plotting)
    double magnitudeDbAt(double freqHz, double sampleRate) const noexcept
    {
        const double w = kTwoPi * clampd(freqHz, 1.0, sampleRate * 0.499) / sampleRate;
        const double cw = std::cos(w);
        const double c2w = std::cos(2.0 * w);
        const double sw = std::sin(w);
        const double s2w = std::sin(2.0 * w);
        const double numR = b0 + b1 * cw + b2 * c2w;
        const double numI = -(b1 * sw + b2 * s2w);
        const double denR = 1.0 + a1 * cw + a2 * c2w;
        const double denI = -(a1 * sw + a2 * s2w);
        const double num = numR * numR + numI * numI;
        const double den = std::max(denR * denR + denI * denI, 1.0e-18);
        return 10.0 * std::log10(std::max(num / den, 1.0e-12));
    }
};

struct StereoBiquad
{
    Biquad L, R;
    void reset() noexcept { L.reset(); R.reset(); }
    void setBypass() noexcept { L.setBypass(); R.setBypass(); }
    void setHighPass(double sr, double f, double q = 0.7071) noexcept { L.setHighPass(sr, f, q); R.setHighPass(sr, f, q); }
    void setLowPass(double sr, double f, double q = 0.7071) noexcept { L.setLowPass(sr, f, q); R.setLowPass(sr, f, q); }
    void setPeak(double sr, double f, double q, double db) noexcept { L.setPeak(sr, f, q, db); R.setPeak(sr, f, q, db); }
    void setLowShelf(double sr, double f, double db, double q = 0.7071) noexcept { L.setLowShelf(sr, f, db, q); R.setLowShelf(sr, f, db, q); }
    void setHighShelf(double sr, double f, double db, double q = 0.7071) noexcept { L.setHighShelf(sr, f, db, q); R.setHighShelf(sr, f, db, q); }
    void setBandPass(double sr, double f, double q = 1.2) noexcept { L.setBandPass(sr, f, q); R.setBandPass(sr, f, q); }
    double magnitudeDbAt(double f, double sr) const noexcept { return L.magnitudeDbAt(f, sr); }
};

struct DcBlocker
{
    float x1 = 0.0f, y1 = 0.0f;
    float r = 0.995f;
    void prepare(double sampleRate) noexcept
    {
        r = static_cast<float>(std::exp(-kTwoPi * 12.0 / std::max(sampleRate, 8000.0)));
        reset();
    }
    void reset() noexcept { x1 = y1 = 0.0f; }
    float process(float x) noexcept
    {
        const float y = x - x1 + r * y1;
        x1 = x;
        y1 = sanitize(y);
        return y1;
    }
};

// Simple lock-free single-producer single-consumer ring buffer for spectrum/pitch telemetry
template <typename T, size_t Capacity>
class SpscQueue
{
public:
    bool push(const T& item) noexcept
    {
        const size_t w = writePos.load(std::memory_order_relaxed);
        const size_t next = (w + 1) % Capacity;
        if (next == readPos.load(std::memory_order_acquire))
            return false;
        buffer[w] = item;
        writePos.store(next, std::memory_order_release);
        return true;
    }

    bool pop(T& item) noexcept
    {
        const size_t r = readPos.load(std::memory_order_relaxed);
        if (r == writePos.load(std::memory_order_acquire))
            return false;
        item = buffer[r];
        readPos.store((r + 1) % Capacity, std::memory_order_release);
        return true;
    }

    void clear() noexcept
    {
        readPos.store(0, std::memory_order_release);
        writePos.store(0, std::memory_order_release);
    }

private:
    std::array<T, Capacity> buffer {};
    std::atomic<size_t> readPos { 0 };
    std::atomic<size_t> writePos { 0 };
};

// Tempo sync subdivision table for delay / autopan / formant
inline double syncDivisionToBeats(int idx) noexcept
{
    // 0: 1/16, 1: 1/8T, 2: 1/8, 3: 1/8D, 4: 1/4T, 5: 1/4, 6: 1/4D, 7: 1/2, 8: 1/1
    static constexpr double kBeats[] = { 0.25, 1.0/3.0, 0.5, 0.75, 2.0/3.0, 1.0, 1.5, 2.0, 4.0 };
    return kBeats[std::clamp(idx, 0, 8)];
}

inline const char* syncDivisionName(int idx) noexcept
{
    static constexpr const char* kNames[] = { "1/16", "1/8T", "1/8", "1/8D", "1/4T", "1/4", "1/4D", "1/2", "1/1" };
    return kNames[std::clamp(idx, 0, 8)];
}

} // namespace voxachain::dsp
