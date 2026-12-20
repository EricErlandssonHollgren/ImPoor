#pragma once

#include <juce_core/juce_core.h>
#include <vector>
#include <array>

// A wavetable is a stack of single-cycle frames that can be morphed through
// with the "WT Pos" knob. Every frame is stored at several band-limited
// "mip" levels so high notes don't alias: higher levels keep fewer harmonics.
struct Wavetable
{
    static constexpr int numLevels     = 10;
    static constexpr int maxHarmonics  = 1024;   // harmonics kept at level 0
    static constexpr int baseSize      = 4096;   // samples per frame at level 0
    static constexpr int minSize       = 256;

    struct Level
    {
        int size = 0;               // samples per frame
        std::vector<float> data;    // numFrames * (size + 1), last sample of each frame = first (guard)
    };

    juce::String name;
    int numFrames = 0;
    std::array<Level, numLevels> levels;

    static int harmonicsAtLevel (int level) noexcept { return maxHarmonics >> level; }
    static int sizeAtLevel (int level) noexcept      { return juce::jmax (minSize, baseSize >> level); }

    // Picks the mip level whose harmonics all stay below Nyquist for a given
    // phase increment (cycles per sample).
    static int levelForIncrement (double inc) noexcept
    {
        if (inc <= 0.0)
            return 0;

        const double allowed = 0.5 / inc;
        int level = 0;
        while (level < numLevels - 1 && harmonicsAtLevel (level) > allowed)
            ++level;
        return level;
    }

    // framePos in [0, numFrames - 1], phase in [0, 1)
    inline float read (int level, float framePos, double phase) const noexcept
    {
        const auto& lv = levels[(size_t) level];
        const int stride = lv.size + 1;

        const int f0 = juce::jlimit (0, numFrames - 1, (int) framePos);
        const int f1 = juce::jmin (f0 + 1, numFrames - 1);
        const float ff = framePos - (float) f0;

        const double p = phase * lv.size;
        int i = (int) p;
        if (i >= lv.size) i = lv.size - 1;
        if (i < 0) i = 0;
        const float fr = (float) (p - i);

        const float* a = lv.data.data() + f0 * stride;
        const float* b = lv.data.data() + f1 * stride;

        const float va = a[i] + fr * (a[i + 1] - a[i]);
        const float vb = b[i] + fr * (b[i + 1] - b[i]);
        return va + ff * (vb - va);
    }
};

// All built-in wavetables, generated mathematically at start-up and shared
// between every instance of the plugin.
class WavetableBank
{
public:
    WavetableBank();

    static const juce::StringArray& getTableNames();

    int getNumTables() const noexcept                { return (int) tables.size(); }
    const Wavetable& getTable (int index) const noexcept
    {
        return tables[(size_t) juce::jlimit (0, (int) tables.size() - 1, index)];
    }

private:
    std::vector<Wavetable> tables;
};
