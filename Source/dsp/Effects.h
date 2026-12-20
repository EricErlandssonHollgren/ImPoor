#pragma once

#include <juce_dsp/juce_dsp.h>
#include "Parameters.h"

struct FxParams
{
    bool distOn = false; int distType = 0; float distDrive = 0.3f, distMix = 1.0f;
    bool flangerOn = false; float flangerRate = 0.3f, flangerDepth = 0.5f, flangerFb = 0.5f, flangerMix = 0.5f;
    bool phaserOn = false; float phaserRate = 0.4f, phaserDepth = 0.6f, phaserFreq = 800.0f, phaserFb = 0.4f, phaserMix = 0.5f;
    bool chorusOn = false; float chorusRate = 0.8f, chorusDepth = 0.3f, chorusDelay = 8.0f, chorusFb = 0.0f, chorusMix = 0.5f;
    bool delayOn = false; float delayTimeMs = 375.0f; bool delaySync = true; int delayDiv = 6;
    float delayFb = 0.4f; bool delayPingPong = true; float delayTone = 8000.0f, delayMix = 0.25f;
    bool compOn = false; float compThreshold = -18.0f, compRatio = 4.0f, compAttack = 5.0f, compRelease = 100.0f, compGain = 3.0f;
    bool eqOn = false; float eqLowGain = 0.0f, eqLowFreq = 120.0f, eqMidGain = 0.0f, eqMidFreq = 1000.0f, eqMidQ = 0.8f,
                              eqHighGain = 0.0f, eqHighFreq = 6000.0f;
    bool reverbOn = false; float reverbSize = 0.6f, reverbDamp = 0.5f, reverbWidth = 1.0f, reverbMix = 0.25f;
    double bpm = 120.0;
};

// Simple RBJ biquad (no allocation, safe to update on the audio thread).
struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    float z1[2] {}, z2[2] {};

    void reset() { z1[0] = z1[1] = z2[0] = z2[1] = 0.0f; }
    void setLowShelf  (double sr, double f, double gainDb);
    void setHighShelf (double sr, double f, double gainDb);
    void setPeak      (double sr, double f, double q, double gainDb);

    inline float process (int ch, float x) noexcept
    {
        const float y = b0 * x + z1[ch];
        z1[ch] = b1 * x - a1 * y + z2[ch];
        z2[ch] = b2 * x - a2 * y;
        return y;
    }

private:
    void set (double nb0, double nb1, double nb2, double na0, double na1, double na2);
};

// The global effects rack: Distortion > Flanger > Phaser > Chorus > Delay > Compressor > EQ > Reverb.
class Effects
{
public:
    void prepare (double sampleRate, int maxBlockSize);
    void reset();
    void process (juce::AudioBuffer<float>& buffer, const FxParams& p);

private:
    void processDistortion (juce::AudioBuffer<float>& buffer, const FxParams& p);
    void processFlanger (juce::AudioBuffer<float>& buffer, const FxParams& p);
    void processDelay (juce::AudioBuffer<float>& buffer, const FxParams& p);
    void processEq (juce::AudioBuffer<float>& buffer, const FxParams& p);

    double sampleRate = 44100.0;

    // distortion
    float holdSample[2] {};
    int holdCounter = 0;

    // flanger
    std::vector<float> flangerBuffer[2];
    int flangerPos = 0;
    double flangerPhase = 0.0;

    // delay
    std::vector<float> delayBuffer[2];
    int delayPos = 0;
    float delayLp[2] {};
    float smoothedDelaySamples = 0.0f;

    juce::dsp::Phaser<float> phaser;
    juce::dsp::Chorus<float> chorus;
    juce::dsp::Compressor<float> compressor;
    juce::dsp::Reverb reverb;

    Biquad eqLow, eqMid, eqHigh;
    float lastEq[7] { -999, -999, -999, -999, -999, -999, -999 };
};
