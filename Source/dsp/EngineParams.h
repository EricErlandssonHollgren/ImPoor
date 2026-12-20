#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Parameters.h"

// A plain snapshot of every synth parameter, taken once per audio block so the
// voices never touch the parameter tree directly.
struct OscSettings
{
    bool on = false;
    int table = 0;
    float pos = 0.0f;
    int warp = 0;
    float warpAmt = 0.0f;
    int octave = 0, semi = 0;
    float fine = 0.0f;
    int unison = 1;
    float detune = 0.25f, blend = 0.75f, width = 1.0f;
    float phase = 0.0f, randPhase = 1.0f;
    float level = 0.75f, pan = 0.0f;
};

struct EnvSettings  { float attack = 0.002f, hold = 0.0f, decay = 1.0f, sustain = 1.0f, release = 0.15f; };
struct LfoSettings  { int shape = 0; float rate = 2.0f; bool sync = false; int division = 8; int mode = 1; float phase = 0.0f, smooth = 0.0f; };
struct ModSlot      { int source = 0, dest = 0; float amount = 0.0f; };

struct EngineParams
{
    OscSettings osc[2];

    bool subOn = false; int subShape = 0, subOctave = -1; float subLevel = 0.75f, subPan = 0.0f;
    bool noiseOn = false; int noiseType = 0; float noiseLevel = 0.25f, noisePan = 0.0f;

    bool filterOn = false; int filterType = 1;
    float cutoff = 20000.0f, reso = 0.1f, drive = 0.0f, filterMix = 1.0f, keytrack = 0.0f;
    bool routeA = true, routeB = true, routeSub = true, routeNoise = true;

    EnvSettings env[Params::numEnvelopes];
    LfoSettings lfo[Params::numLfos];

    int polyphony = 8; bool legato = false; float glide = 0.0f; int bendRange = 2;
    float velSens = 0.5f, master = 0.7f;
    float macros[Params::numMacros] {};

    ModSlot mods[Params::numModSlots];
    bool anyModulation = false;

    double bpm = 120.0;

    // For converting modulation (done in normalised 0..1 space) back to real values.
    juce::RangedAudioParameter* destParam[(int) Params::ModDest::count] {};
};
