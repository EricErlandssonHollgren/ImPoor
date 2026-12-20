#pragma once

#include "EngineParams.h"
#include "Wavetables.h"
#include "Filter.h"

// ---- Envelope (attack, hold, decay, sustain, release) -----------------------
class Envelope
{
public:
    void setSampleRate (double sr) noexcept { sampleRate = sr; }

    void trigger() noexcept         { stage = Stage::attack; stageTime = 0.0; }
    void release() noexcept         { if (stage != Stage::idle) stage = Stage::release; }
    void reset() noexcept           { stage = Stage::idle; value = 0.0f; }
    bool isActive() const noexcept  { return stage != Stage::idle; }
    float getValue() const noexcept { return value; }

    float process (const EnvSettings& s) noexcept
    {
        switch (stage)
        {
            case Stage::idle:
                value = 0.0f;
                break;

            case Stage::attack:
                if (s.attack <= 0.0005f) value = 1.0f;
                else value += (float) (1.0 / (s.attack * sampleRate));

                if (value >= 1.0f) { value = 1.0f; stage = Stage::hold; stageTime = 0.0; }
                break;

            case Stage::hold:
                stageTime += 1.0 / sampleRate;
                if (stageTime >= s.hold) stage = Stage::decay;
                break;

            case Stage::decay:
                value = s.sustain + (value - s.sustain) * coefficient (s.decay);
                if (std::abs (value - s.sustain) < 1.0e-4f) { value = s.sustain; stage = Stage::sustain; }
                break;

            case Stage::sustain:
                value = s.sustain;
                break;

            case Stage::release:
                value *= coefficient (s.release);
                if (value < 1.0e-5f) { value = 0.0f; stage = Stage::idle; }
                break;
        }
        return value;
    }

private:
    enum class Stage { idle, attack, hold, decay, sustain, release };

    // Exponential curve that falls by 60 dB over `seconds`.
    float coefficient (float seconds) const noexcept
    {
        if (seconds <= 0.0005f) return 0.0f;
        return (float) std::exp (-6.9077552789821 / (seconds * sampleRate));
    }

    double sampleRate = 44100.0;
    Stage stage = Stage::idle;
    float value = 0.0f;
    double stageTime = 0.0;
};

// ---- LFO (runs at control rate) ---------------------------------------------
class Lfo
{
public:
    void start (const LfoSettings& s, double freePhase, juce::Random& rng) noexcept
    {
        finished = false;
        phase = s.mode == (int) Params::LfoMode::free ? freePhase + s.phase : (double) s.phase;
        phase -= std::floor (phase);
        held = rng.nextFloat() * 2.0f - 1.0f;
        next = rng.nextFloat() * 2.0f - 1.0f;
        smoothed = shapeValue (s.shape);
    }

    // Advances by `seconds` and returns a value in -1..1.
    float advance (const LfoSettings& s, float rateHz, double seconds, juce::Random& rng) noexcept
    {
        if (! finished)
        {
            phase += rateHz * seconds;

            if (phase >= 1.0)
            {
                if (s.mode == (int) Params::LfoMode::envelope)
                {
                    phase = 0.9999;
                    finished = true;
                }
                else
                {
                    phase -= std::floor (phase);
                    held = next;
                    next = rng.nextFloat() * 2.0f - 1.0f;
                }
            }
        }

        const float target = shapeValue (s.shape);
        const float smoothCoef = s.smooth <= 0.0f ? 0.0f : (float) std::exp (-seconds / (0.0005 + s.smooth * s.smooth * 0.5));
        smoothed = target + (smoothed - target) * smoothCoef;
        return smoothed;
    }

    float getValue() const noexcept { return smoothed; }

    static float shapeAt (int shape, double ph, float held = 0.0f, float next = 0.0f) noexcept
    {
        const float p = (float) ph;
        switch ((Params::LfoShape) shape)
        {
            case Params::LfoShape::sine:         return std::sin (juce::MathConstants<float>::twoPi * p);
            case Params::LfoShape::triangle:     return p < 0.25f ? 4.0f * p : (p < 0.75f ? 2.0f - 4.0f * p : 4.0f * p - 4.0f);
            case Params::LfoShape::sawUp:        return 2.0f * p - 1.0f;
            case Params::LfoShape::sawDown:      return 1.0f - 2.0f * p;
            case Params::LfoShape::square:       return p < 0.5f ? 1.0f : -1.0f;
            case Params::LfoShape::sampleHold:   return held;
            case Params::LfoShape::smoothRandom: { const float c = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::pi * p); return held + (next - held) * c; }
        }
        return 0.0f;
    }

private:
    float shapeValue (int shape) const noexcept { return shapeAt (shape, phase, held, next); }

    double phase = 0.0;
    float held = 0.0f, next = 0.0f, smoothed = 0.0f;
    bool finished = false;
};

// Values shared by all voices for one block (MIDI controllers, tempo, free LFOs).
struct GlobalModState
{
    float modWheel = 0.0f;
    float aftertouch = 0.0f;
    float pitchBend = 0.0f;   // -1..1
    double freeLfoPhase[Params::numLfos] {};
};

// ---- One synth voice -----------------------------------------------------------
class Voice
{
public:
    void prepare (double sampleRate, const WavetableBank* bank, int voiceIndex);

    void start (int midiNote, float velocity, float startPitch, bool retrigger,
                const EngineParams& p, const GlobalModState& g);
    void glideTo (int midiNote) noexcept         { note = midiNote; targetPitch = (float) midiNote; }
    void release() noexcept;
    void kill() noexcept;

    bool isActive() const noexcept              { return ampEnv.isActive(); }
    bool isKeyDown() const noexcept             { return keyDown; }
    bool isReleasing() const noexcept           { return isActive() && ! keyDown && ! sustained; }
    int getNote() const noexcept                { return note; }
    float getVelocity() const noexcept          { return velocity; }
    float getCurrentPitch() const noexcept      { return currentPitch; }
    juce::uint64 getAge() const noexcept        { return age; }

    bool sustained = false;
    void holdBySustain() noexcept               { keyDown = false; sustained = true; }

    void render (float* left, float* right, int numSamples, const EngineParams& p, const GlobalModState& g) noexcept;

    // Latest modulation source values (indexed by Params::ModSource).
    const float* getSources() const noexcept    { return sources; }

private:
    static constexpr int controlBlock = 32;
    static constexpr int maxUnison = Params::maxUnison;
    static constexpr int numDest = (int) Params::ModDest::count;

    struct OscState
    {
        double phase[maxUnison] {};
        double inc[maxUnison] {};
        float gainL[maxUnison] {}, gainR[maxUnison] {};
        int level = 0;
        float framePos = 0.0f;
        float warpAmt = 0.0f;
        float lastOut = 0.0f;
        int voices = 1;
    };

    void updateControl (const EngineParams& p, const GlobalModState& g, int samplesThisBlock) noexcept;
    float modded (Params::ModDest d, float base, const EngineParams& p) const noexcept;
    float renderOsc (int index, const EngineParams& p, float other, float& outL, float& outR) noexcept;
    float noiseSample (int type) noexcept;

    double sampleRate = 44100.0;
    const WavetableBank* bank = nullptr;

    int note = 60;
    float velocity = 1.0f;
    float noteRandom = 0.0f;
    bool keyDown = false;
    juce::uint64 age = 0;
    static inline juce::uint64 ageCounter = 0;

    float currentPitch = 60.0f, targetPitch = 60.0f;

    Envelope ampEnv;
    Envelope modEnv[Params::numEnvelopes - 1];
    Lfo lfos[Params::numLfos];
    float lfoValues[Params::numLfos] {};
    float sources[(int) Params::ModSource::count] {};
    float modSum[numDest] {};
    EnvSettings envSet[Params::numEnvelopes];   // envelope settings after modulation

    OscState osc[2];

    double subPhase = 0.0, subInc = 0.0;
    float subGainL = 0.0f, subGainR = 0.0f;
    float noiseGainL = 0.0f, noiseGainR = 0.0f;
    float oscOn[2] {};

    // noise state
    juce::uint32 rngState = 22222;
    float pink[7] {};
    float brown = 0.0f;
    float digitalHold = 0.0f;
    double digitalCounter = 0.0;

    VoiceFilter filter;
    float filterMix = 1.0f;

    float ampGain = 1.0f;
    int samplesUntilControl = 0;
    juce::Random rng;
};
