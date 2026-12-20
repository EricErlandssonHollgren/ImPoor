#include "Wavetables.h"
#include <complex>
#include <functional>
#include <cmath>

namespace
{
using cpx = std::complex<double>;
constexpr double twoPi = juce::MathConstants<double>::twoPi;
constexpr int framesPerTable = 32;

// ---- Small radix-2 FFT (in place). inverse = true uses e^{+i} without scaling.
void fft (std::vector<cpx>& a, bool inverse)
{
    const size_t n = a.size();

    for (size_t i = 1, j = 0; i < n; ++i)
    {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1)
            j ^= bit;
        j ^= bit;
        if (i < j)
            std::swap (a[i], a[j]);
    }

    for (size_t len = 2; len <= n; len <<= 1)
    {
        const double ang = twoPi / (double) len * (inverse ? 1.0 : -1.0);
        const cpx wlen (std::cos (ang), std::sin (ang));

        for (size_t i = 0; i < n; i += len)
        {
            cpx w (1.0, 0.0);
            for (size_t j = 0; j < len / 2; ++j)
            {
                const cpx u = a[i + j];
                const cpx v = a[i + j + len / 2] * w;
                a[i + j] = u + v;
                a[i + j + len / 2] = u - v;
                w *= wlen;
            }
        }
    }
}

// ---- Basic shapes (x in [0,1)) ---------------------------------------------
double sine (double x)     { return std::sin (twoPi * x); }
double saw (double x)      { x -= std::floor (x); return 2.0 * x - 1.0; }
double square (double x)   { x -= std::floor (x); return x < 0.5 ? 1.0 : -1.0; }
double tri (double x)      { x -= std::floor (x); return x < 0.25 ? 4.0 * x : (x < 0.75 ? 2.0 - 4.0 * x : 4.0 * x - 4.0); }
double pulse (double x, double w) { x -= std::floor (x); return x < w ? 1.0 : -1.0; }
double lerp (double a, double b, double t) { return a + (b - a) * t; }

// Crossfades through a list of shapes as t goes 0..1.
double morph (std::initializer_list<std::function<double (double)>> shapes, double t, double x)
{
    const auto n = (int) shapes.size();
    const double s = t * (n - 1);
    const int i = juce::jlimit (0, n - 2, (int) s);
    const double f = s - i;
    auto it = shapes.begin();
    std::advance (it, i);
    const double a = (*it) (x);
    const double b = (*(it + 1)) (x);
    return lerp (a, b, f);
}

// A frame can be described in the time domain or as harmonic amplitudes.
struct Generator
{
    const char* name;
    std::function<double (double t, double x)> time;        // waveform value
    std::function<double (double t, int k)> harmonic;       // amplitude of harmonic k (sine phase)
};

// Formant response for vowel-like tables (frequencies assume a 110 Hz fundamental).
struct Vowel { double f1, f2, f3; };
const Vowel vowels[] { { 800, 1150, 2900 }, { 530, 1840, 2480 }, { 270, 2290, 3010 }, { 450, 800, 2830 }, { 325, 700, 2530 } };

double vowelGain (double t, double freq)
{
    const double s = t * 4.0;
    const int i = juce::jlimit (0, 3, (int) s);
    const double f = s - i;
    const Vowel v { lerp (vowels[i].f1, vowels[i + 1].f1, f),
                    lerp (vowels[i].f2, vowels[i + 1].f2, f),
                    lerp (vowels[i].f3, vowels[i + 1].f3, f) };

    auto peak = [freq] (double centre, double bw) { const double d = (freq - centre) / bw; return 1.0 / (1.0 + d * d); };
    return 0.02 + peak (v.f1, 90.0) + 0.5 * peak (v.f2, 110.0) + 0.25 * peak (v.f3, 150.0);
}

double randomAmp (int seed, int k)
{
    juce::Random r ((juce::int64) seed * 7919 + k * 104729);
    return r.nextDouble();
}

const std::vector<Generator>& generators()
{
    static const std::vector<Generator> g
    {
        { "Basic Shapes", [] (double t, double x) { return morph ({ sine, tri, saw, square }, t, x); }, {} },
        { "Pulse Width",  [] (double t, double x) { return pulse (x, lerp (0.5, 0.03, t)); }, {} },
        { "Saw Harmonics", {}, [] (double t, int k) { const double n = 1.0 + t * 80.0; return k <= n ? 1.0 / k : (k < n + 1.0 ? (n + 1.0 - k) / k : 0.0); } },
        { "Square Harmonics", {}, [] (double t, int k) { const double n = 1.0 + t * 80.0; return (k % 2 == 1 && k <= n) ? 1.0 / k : 0.0; } },
        { "Sine Fold",    [] (double t, double x) { return std::sin ((1.0 + 10.0 * t) * juce::MathConstants<double>::halfPi * sine (x)); }, {} },
        { "Tanh Drive",   [] (double t, double x) { const double d = 1.0 + 25.0 * t; return std::tanh (d * sine (x)) / std::tanh (d); }, {} },
        { "Phase Dist",   [] (double t, double x) { x -= std::floor (x); return (1.0 - x) * std::cos (twoPi * x * (1.0 + 15.0 * t)); }, {} },
        { "Sync Sweep",   [] (double t, double x) { x -= std::floor (x); return saw (x * (1.0 + 7.0 * t)); }, {} },
        { "FM 1:1",       [] (double t, double x) { return std::sin (twoPi * x + 8.0 * t * sine (x)); }, {} },
        { "FM 2:1",       [] (double t, double x) { return std::sin (twoPi * x + 8.0 * t * sine (2.0 * x)); }, {} },
        { "FM 3:1",       [] (double t, double x) { return std::sin (twoPi * x + 6.0 * t * sine (3.0 * x)); }, {} },
        { "FM 1:4",       [] (double t, double x) { return std::sin (twoPi * 4.0 * x + 6.0 * t * sine (x)); }, {} },
        { "Vowels AEIOU", {}, [] (double t, int k) { return vowelGain (t, 110.0 * k) / std::pow ((double) k, 0.4); } },
        { "Formant Sweep",{}, [] (double t, int k) { const double c = std::pow (2.0, lerp (1.0, 6.5, t)); const double d = std::log2 (k / c) * 4.0; return (0.05 + 1.0 / (1.0 + d * d)) / std::sqrt ((double) k); } },
        { "Reso LP Saw",  {}, [] (double t, int k) { const double c = std::pow (2.0, lerp (0.0, 7.0, t)); const double r = (double) k / c;
                                                      return (1.0 / k) / std::sqrt ((1.0 - r * r) * (1.0 - r * r) + 0.04 * r * r) / (1.0 + r * r * r * 0.5); } },
        { "Reso HP Saw",  {}, [] (double t, int k) { const double c = std::pow (2.0, lerp (0.0, 6.0, t)); const double r = (double) k / c;
                                                      return (1.0 / k) * (r * r) / std::sqrt ((1.0 - r * r) * (1.0 - r * r) + 0.04 * r * r); } },
        { "Odd To Even",  {}, [] (double t, int k) { return (k % 2 == 1 ? 1.0 : t) / k; } },
        { "Organ",        {}, [] (double t, int k)
            {
                static const double regA[] { 1, 0.8, 0, 0.6, 0, 0.4, 0, 0.3 };
                static const double regB[] { 1, 0, 0.9, 0, 0, 0.7, 0, 0, 0, 0, 0, 0.5 };
                const double a = k <= 8 ? regA[k - 1] : 0.0;
                const double b = k <= 12 ? regB[k - 1] : 0.0;
                return lerp (a, b, t);
            } },
        { "Metallic",     {}, [] (double t, int k)
            {
                static const int partials[] { 1, 7, 13, 19, 23, 29, 37, 47, 53, 61, 71, 83 };
                for (int i = 0; i < (int) std::size (partials); ++i)
                    if (partials[i] == k)
                        return i == 0 ? 1.0 : lerp (0.05, 0.8, t) / std::sqrt ((double) (i + 1));
                return 0.0;
            } },
        { "Glass",        {}, [] (double t, int k)
            {
                const int r = juce::roundToInt (std::sqrt ((double) k));
                return r * r == k ? std::pow (lerp (0.3, 0.9, t), r - 1) : 0.0;
            } },
        { "Digital Steps",[] (double t, double x) { const double steps = std::round (lerp (24.0, 1.5, t)); return std::round (sine (x) * steps) / steps; }, {} },
        { "Bitcrush Saw", [] (double t, double x) { x -= std::floor (x); const double n = std::round (lerp (128.0, 4.0, t * t)); return saw (std::floor (x * n) / n); }, {} },
        { "Chiptune",     [] (double t, double x)
            {
                return morph ({ [] (double p) { return pulse (p, 0.125); },
                                [] (double p) { return pulse (p, 0.25); },
                                [] (double p) { return pulse (p, 0.5); },
                                [] (double p) { return std::round (tri (p) * 7.5) / 7.5; } }, t, x);
            }, {} },
        { "Double Saw",   [] (double t, double x) { return 0.5 * (saw (x) + saw (x + 0.5 * t)); }, {} },
        { "Octave Saws",  {}, [] (double t, int k)
            {
                double a = 1.0 / k;
                if (k % 2 == 0) a += lerp (0.0, 1.0, t) * 2.0 / k;
                if (k % 4 == 0) a += lerp (0.0, 1.0, t * t) * 4.0 / k;
                return a;
            } },
        { "Growl",        [] (double t, double x) { return std::tanh (3.0 * (saw (x) * (1.0 - 0.5 * t) + t * std::sin (twoPi * 5.0 * x + 3.0 * sine (x)))); }, {} },
        { "Vocal Growl",  {}, [] (double t, int k) { return vowelGain (1.0 - t * 0.75, 90.0 * k) * (1.0 + 0.5 * std::sin (k * 0.7 + t * 6.0)) / std::pow ((double) k, 0.25); } },
        { "Spectral A",   {}, [] (double t, int k) { return lerp (randomAmp (1, k), randomAmp (2, k), t) / std::pow ((double) k, 0.8); } },
        { "Spectral B",   {}, [] (double t, int k) { return (k < 4 + t * 120.0 ? randomAmp (3, k) : 0.0) / std::pow ((double) k, 0.5); } },
        { "Harmonic Pluck", {}, [] (double t, int k) { return std::exp (-(k - 1) * lerp (0.02, 0.6, t)) / std::sqrt ((double) k); } },
        { "Sub Shapes",   {}, [] (double t, int k) { return k == 1 ? 1.0 : (k == 2 ? 0.5 * t : (k == 3 ? 0.3 * t * t : 0.0)); } },
        { "Half Sine",    [] (double t, double x) { const double s = sine (x); return lerp (s, std::max (s, 0.0) * 2.0 - 0.63, t); }, {} },
    };
    return g;
}

Wavetable buildTable (const Generator& gen)
{
    Wavetable wt;
    wt.name = gen.name;
    wt.numFrames = framesPerTable;

    for (int l = 0; l < Wavetable::numLevels; ++l)
    {
        auto& lv = wt.levels[(size_t) l];
        lv.size = Wavetable::sizeAtLevel (l);
        lv.data.assign ((size_t) (framesPerTable * (lv.size + 1)), 0.0f);
    }

    const int n = Wavetable::baseSize;
    std::vector<cpx> spectrum ((size_t) n);
    std::vector<cpx> scratch;

    for (int f = 0; f < framesPerTable; ++f)
    {
        const double t = (double) f / (framesPerTable - 1);

        // 1. Get the frame's spectrum.
        if (gen.time)
        {
            for (int i = 0; i < n; ++i)
                spectrum[(size_t) i] = cpx (gen.time (t, (double) i / n), 0.0);
            fft (spectrum, false);
        }
        else
        {
            std::fill (spectrum.begin(), spectrum.end(), cpx());
            for (int k = 1; k <= Wavetable::maxHarmonics; ++k)
            {
                // amplitude a with sine phase -> X[k] = N/2 * a * (-i)
                const double a = gen.harmonic (t, k);
                spectrum[(size_t) k] = cpx (0.0, -0.5 * n * a);
            }
        }

        spectrum[0] = cpx();   // remove DC

        // 2. Rebuild every mip level from the harmonics it is allowed to keep.
        float peak = 0.0f;
        std::array<std::vector<float>, Wavetable::numLevels> frames;

        for (int l = 0; l < Wavetable::numLevels; ++l)
        {
            const int size = Wavetable::sizeAtLevel (l);
            const int harmonics = juce::jmin (Wavetable::harmonicsAtLevel (l), size / 2 - 1);

            scratch.assign ((size_t) size, cpx());
            for (int k = 1; k <= harmonics; ++k)
            {
                scratch[(size_t) k] = spectrum[(size_t) k];
                scratch[(size_t) (size - k)] = std::conj (spectrum[(size_t) k]);
            }
            fft (scratch, true);

            auto& out = frames[(size_t) l];
            out.resize ((size_t) size);
            for (int i = 0; i < size; ++i)
                out[(size_t) i] = (float) (scratch[(size_t) i].real() / n);

            if (l == 0)
                for (auto v : out)
                    peak = juce::jmax (peak, std::abs (v));
        }

        // 3. Normalise each frame so morphing keeps a steady level.
        const float gain = peak > 1.0e-6f ? 0.95f / peak : 0.0f;

        for (int l = 0; l < Wavetable::numLevels; ++l)
        {
            auto& lv = wt.levels[(size_t) l];
            float* dst = lv.data.data() + f * (lv.size + 1);
            const auto& src = frames[(size_t) l];
            for (int i = 0; i < lv.size; ++i)
                dst[i] = src[(size_t) i] * gain;
            dst[lv.size] = dst[0];
        }
    }

    return wt;
}
}

WavetableBank::WavetableBank()
{
    for (const auto& g : generators())
        tables.push_back (buildTable (g));
}

const juce::StringArray& WavetableBank::getTableNames()
{
    static const juce::StringArray names = []
    {
        juce::StringArray s;
        for (const auto& g : generators())
            s.add (g.name);
        return s;
    }();
    return names;
}
