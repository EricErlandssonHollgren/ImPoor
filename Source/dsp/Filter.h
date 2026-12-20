#pragma once

#include <juce_core/juce_core.h>
#include <array>
#include <cmath>
#include "Parameters.h"

// Zero-delay-feedback state-variable filter (Simper/Zavalishin topology).
struct Svf
{
    float ic1 = 0.0f, ic2 = 0.0f;
    float a1 = 1.0f, a2 = 0.0f, a3 = 0.0f, k = 1.414f;

    void set (float g, float damping) noexcept
    {
        k = damping;
        a1 = 1.0f / (1.0f + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }

    void reset() noexcept { ic1 = ic2 = 0.0f; }

    // Returns low, band and high outputs.
    inline void process (float v0, float& low, float& band, float& high) noexcept
    {
        const float v3 = v0 - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;
        low = v2; band = v1; high = v0 - k * v1 - v2;
    }
};

// The per-voice stereo filter with all filter types.
class VoiceFilter
{
public:
    void setSampleRate (double sr) noexcept { sampleRate = sr; }

    void reset() noexcept
    {
        for (auto& ch : channels)
        {
            ch.a.reset(); ch.b.reset();
            for (auto& f : ch.formant) f.reset();
            std::fill (ch.comb.begin(), ch.comb.end(), 0.0f);
            ch.combPos = 0;
        }
    }

    void setup (int filterType, float cutoffHz, float resonance, float driveAmount) noexcept
    {
        type = (Params::FilterType) filterType;
        const float nyq = (float) sampleRate * 0.49f;
        const float fc = juce::jlimit (16.0f, nyq, cutoffHz);
        const float g = std::tan (juce::MathConstants<float>::pi * fc / (float) sampleRate);

        reso = juce::jlimit (0.0f, 1.0f, resonance);
        const float resoDamping = 2.0f - 1.96f * reso;      // k: 2 = no resonance, ~0.04 = screaming
        drive = 1.0f + driveAmount * 15.0f;
        driveComp = 1.0f / (1.0f + driveAmount * 2.0f);

        for (auto& ch : channels)
        {
            const bool twoStage = type == Params::FilterType::lp24 || type == Params::FilterType::hp24
                               || type == Params::FilterType::bp24 || type == Params::FilterType::dirtyLp;
            ch.a.set (g, twoStage ? 1.414f : resoDamping);
            ch.b.set (g, resoDamping);
        }

        // Comb: delay of one period of the cutoff frequency.
        combDelay = juce::jlimit (1.0f, (float) combSize - 2.0f, (float) sampleRate / fc);
        combFeedback = 0.98f * reso;

        if (type == Params::FilterType::formant)
        {
            // Cutoff knob sweeps through the vowels A-E-I-O-U.
            const float t = juce::jlimit (0.0f, 1.0f, std::log2 (fc / 20.0f) / std::log2 (1000.0f)) * 4.0f;
            const int i = juce::jlimit (0, 3, (int) t);
            const float f = t - (float) i;
            static constexpr float formants[5][3] { { 800, 1150, 2900 }, { 530, 1840, 2480 }, { 270, 2290, 3010 },
                                                    { 450, 800, 2830 }, { 325, 700, 2530 } };
            const float damping = 0.35f - 0.3f * reso;

            for (auto& ch : channels)
                for (int n = 0; n < 3; ++n)
                {
                    const float freq = formants[i][n] + (formants[i + 1][n] - formants[i][n]) * f;
                    ch.formant[n].set (std::tan (juce::MathConstants<float>::pi * juce::jmin (freq, nyq) / (float) sampleRate), damping);
                }
        }
    }

    inline float process (int channel, float x) noexcept
    {
        auto& ch = channels[(size_t) channel];

        if (drive > 1.0f)
            x = std::tanh (x * drive) * driveComp;

        float low, band, high, low2, band2, high2;

        switch (type)
        {
            case Params::FilterType::lp12:  ch.b.process (x, low, band, high); return low;
            case Params::FilterType::hp12:  ch.b.process (x, low, band, high); return high;
            case Params::FilterType::bp12:  ch.b.process (x, low, band, high); return band;
            case Params::FilterType::notch: ch.b.process (x, low, band, high); return low + high;
            case Params::FilterType::peak:  ch.b.process (x, low, band, high); return low - high;

            case Params::FilterType::lp24:
                ch.a.process (x, low, band, high);
                ch.b.process (low, low2, band2, high2);
                return low2;

            case Params::FilterType::hp24:
                ch.a.process (x, low, band, high);
                ch.b.process (high, low2, band2, high2);
                return high2;

            case Params::FilterType::bp24:
                ch.a.process (x, low, band, high);
                ch.b.process (band, low2, band2, high2);
                return band2 * 2.0f;

            case Params::FilterType::dirtyLp:
                ch.a.process (std::tanh (x * 1.5f), low, band, high);
                ch.b.process (std::tanh (low * 1.2f), low2, band2, high2);
                ch.b.ic1 = std::tanh (ch.b.ic1);   // saturating resonance
                return low2;

            case Params::FilterType::combPlus:
            case Params::FilterType::combMinus:
            {
                const float delayed = readComb (ch);
                const float sign = type == Params::FilterType::combPlus ? 1.0f : -1.0f;
                const float y = x + sign * combFeedback * delayed;
                ch.comb[(size_t) ch.combPos] = std::tanh (y);
                ch.combPos = (ch.combPos + 1) % combSize;
                return y * (1.0f - combFeedback * 0.5f);
            }

            case Params::FilterType::formant:
            {
                float sum = 0.0f;
                static constexpr float gains[3] { 1.0f, 0.6f, 0.35f };
                for (int n = 0; n < 3; ++n)
                {
                    ch.formant[n].process (x, low, band, high);
                    sum += band * gains[n];
                }
                return sum * 1.5f;
            }
        }
        return x;
    }

private:
    static constexpr int combSize = 8192;

    struct Channel
    {
        Svf a, b;
        Svf formant[3];
        std::array<float, combSize> comb {};
        int combPos = 0;
    };

    float readComb (const Channel& ch) const noexcept
    {
        float pos = (float) ch.combPos - combDelay;
        while (pos < 0.0f) pos += (float) combSize;
        const int i0 = (int) pos;
        const int i1 = (i0 + 1) % combSize;
        const float f = pos - (float) i0;
        return ch.comb[(size_t) i0] + f * (ch.comb[(size_t) i1] - ch.comb[(size_t) i0]);
    }

    double sampleRate = 44100.0;
    Params::FilterType type = Params::FilterType::lp24;
    float reso = 0.0f, drive = 1.0f, driveComp = 1.0f;
    float combDelay = 100.0f, combFeedback = 0.0f;
    std::array<Channel, 2> channels;
};
