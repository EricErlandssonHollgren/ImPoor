#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

// All parameter IDs, choice lists and the parameter layout live here so the
// engine, the editor and the presets agree on one set of names.
namespace Params
{
    constexpr int numEnvelopes  = 4;
    constexpr int numLfos       = 4;
    constexpr int numMacros     = 4;
    constexpr int numModSlots   = 16;
    constexpr int maxPolyphony  = 32;
    constexpr int maxUnison     = 16;

    // ---- ID helpers -------------------------------------------------------
    inline juce::String osc (int oscIndex, const char* name)  { return juce::String (oscIndex == 0 ? "oscA_" : "oscB_") + name; }
    inline juce::String env (int envIndex, const char* name)  { return "env" + juce::String (envIndex + 1) + "_" + name; }
    inline juce::String lfo (int lfoIndex, const char* name)  { return "lfo" + juce::String (lfoIndex + 1) + "_" + name; }
    inline juce::String macro (int macroIndex)                { return "macro" + juce::String (macroIndex + 1); }
    inline juce::String mod (int slot, const char* name)      { return "mod" + juce::String (slot + 1) + "_" + name; }

    // ---- Choice lists -----------------------------------------------------
    enum class Warp { off, sync, bendPlus, bendMinus, pwm, mirror, asym, quantize, fm, am, rm };
    const juce::StringArray warpNames { "Off", "Sync", "Bend +", "Bend -", "PWM", "Mirror", "Asym", "Quantize", "FM (other)", "AM (other)", "RM (other)" };

    enum class SubShape { sine, triangle, saw, square };
    const juce::StringArray subShapeNames { "Sine", "Triangle", "Saw", "Square" };

    enum class NoiseType { white, pink, brown, digital, crackle };
    const juce::StringArray noiseTypeNames { "White", "Pink", "Brown", "Digital", "Crackle" };

    enum class FilterType { lp12, lp24, hp12, hp24, bp12, bp24, notch, peak, dirtyLp, combPlus, combMinus, formant };
    const juce::StringArray filterTypeNames { "LP 12", "LP 24", "HP 12", "HP 24", "BP 12", "BP 24", "Notch", "Peak",
                                              "Dirty LP", "Comb +", "Comb -", "Formant" };

    enum class LfoShape { sine, triangle, sawUp, sawDown, square, sampleHold, smoothRandom };
    const juce::StringArray lfoShapeNames { "Sine", "Triangle", "Saw Up", "Saw Down", "Square", "S&H", "Smooth Rand" };

    enum class LfoMode { free, retrig, envelope };
    const juce::StringArray lfoModeNames { "Free", "Retrig", "One-shot" };

    const juce::StringArray syncDivisionNames { "1/32", "1/16T", "1/16", "1/16D", "1/8T", "1/8", "1/8D",
                                                "1/4T", "1/4", "1/4D", "1/2", "1/1", "2/1", "4/1" };
    // Length of each division in quarter-note beats.
    inline double syncDivisionBeats (int index)
    {
        static constexpr double beats[] { 0.125, 1.0 / 6.0, 0.25, 0.375, 1.0 / 3.0, 0.5, 0.75,
                                          2.0 / 3.0, 1.0, 1.5, 2.0, 4.0, 8.0, 16.0 };
        return beats[juce::jlimit (0, (int) std::size (beats) - 1, index)];
    }

    enum class DistType { tube, softClip, hardClip, fold, bitcrush, downsample };
    const juce::StringArray distTypeNames { "Tube", "Soft Clip", "Hard Clip", "Fold", "Bitcrush", "Downsample" };

    // ---- Modulation -------------------------------------------------------
    enum class ModSource
    {
        none, env2, env3, env4, lfo1, lfo2, lfo3, lfo4,
        velocity, note, modWheel, aftertouch, random,
        macro1, macro2, macro3, macro4,
        env1,                       // added later: kept at the end so saved presets keep their routings
        count
    };
    const juce::StringArray modSourceNames { "None", "Env 2", "Env 3", "Env 4", "LFO 1", "LFO 2", "LFO 3", "LFO 4",
                                             "Velocity", "Note", "Mod Wheel", "Aftertouch", "Random",
                                             "Macro 1", "Macro 2", "Macro 3", "Macro 4", "Env 1 (Amp)" };

    // Sources that swing both ways (-1..1); the others go 0..1.
    inline bool isBipolarSource (int s)
    {
        return (s >= (int) ModSource::lfo1 && s <= (int) ModSource::lfo4)
            || s == (int) ModSource::note || s == (int) ModSource::random;
    }

    // Destinations added after the first release. They are appended to the list so
    // saved presets keep their routings. X (enum, display name, parameter ID)
   #define IMPOOR_VOICE_EXTRA_DESTS(X) \
        X (env1Attack, "Env 1 Attack", "env1_attack") X (env1Decay, "Env 1 Decay", "env1_decay") \
        X (env1Sustain, "Env 1 Sustain", "env1_sustain") X (env1Release, "Env 1 Release", "env1_release") \
        X (env2Attack, "Env 2 Attack", "env2_attack") X (env2Decay, "Env 2 Decay", "env2_decay") \
        X (env2Sustain, "Env 2 Sustain", "env2_sustain") X (env2Release, "Env 2 Release", "env2_release") \
        X (env3Attack, "Env 3 Attack", "env3_attack") X (env3Decay, "Env 3 Decay", "env3_decay") \
        X (env3Sustain, "Env 3 Sustain", "env3_sustain") X (env3Release, "Env 3 Release", "env3_release") \
        X (env4Attack, "Env 4 Attack", "env4_attack") X (env4Decay, "Env 4 Decay", "env4_decay") \
        X (env4Sustain, "Env 4 Sustain", "env4_sustain") X (env4Release, "Env 4 Release", "env4_release") \
        X (subPan, "Sub Pan", "sub_pan") X (noisePan, "Noise Pan", "noise_pan") \
        X (filterKeytrack, "Filter Keytrack", "filter_keytrack")

    // Effect destinations are global: they follow the most recently played voice.
    // X (enum, display name, parameter ID, FxParams member)
   #define IMPOOR_FX_DESTS(X) \
        X (distDrive, "Dist Drive", "dist_drive", distDrive) X (distMix, "Dist Mix", "dist_mix", distMix) \
        X (flangerRate, "Flanger Rate", "flanger_rate", flangerRate) X (flangerDepth, "Flanger Depth", "flanger_depth", flangerDepth) \
        X (flangerFb, "Flanger Feedback", "flanger_fb", flangerFb) X (flangerMix, "Flanger Mix", "flanger_mix", flangerMix) \
        X (phaserRate, "Phaser Rate", "phaser_rate", phaserRate) X (phaserDepth, "Phaser Depth", "phaser_depth", phaserDepth) \
        X (phaserFreq, "Phaser Freq", "phaser_freq", phaserFreq) X (phaserFb, "Phaser Feedback", "phaser_fb", phaserFb) \
        X (phaserMix, "Phaser Mix", "phaser_mix", phaserMix) \
        X (chorusRate, "Chorus Rate", "chorus_rate", chorusRate) X (chorusDepth, "Chorus Depth", "chorus_depth", chorusDepth) \
        X (chorusDelay, "Chorus Delay", "chorus_delay", chorusDelay) X (chorusFb, "Chorus Feedback", "chorus_fb", chorusFb) \
        X (chorusMix, "Chorus Mix", "chorus_mix", chorusMix) \
        X (delayTime, "Delay Time", "delay_time", delayTimeMs) X (delayFb, "Delay Feedback", "delay_fb", delayFb) \
        X (delayTone, "Delay Hi Cut", "delay_tone", delayTone) X (delayMix, "Delay Mix", "delay_mix", delayMix) \
        X (compThreshold, "Comp Threshold", "comp_threshold", compThreshold) X (compRatio, "Comp Ratio", "comp_ratio", compRatio) \
        X (compAttack, "Comp Attack", "comp_attack", compAttack) X (compRelease, "Comp Release", "comp_release", compRelease) \
        X (compGain, "Comp Makeup", "comp_gain", compGain) \
        X (eqLowGain, "EQ Low Gain", "eq_lowGain", eqLowGain) X (eqLowFreq, "EQ Low Freq", "eq_lowFreq", eqLowFreq) \
        X (eqMidGain, "EQ Mid Gain", "eq_midGain", eqMidGain) X (eqMidFreq, "EQ Mid Freq", "eq_midFreq", eqMidFreq) \
        X (eqMidQ, "EQ Mid Q", "eq_midQ", eqMidQ) X (eqHighGain, "EQ High Gain", "eq_highGain", eqHighGain) \
        X (eqHighFreq, "EQ High Freq", "eq_highFreq", eqHighFreq) \
        X (reverbSize, "Reverb Size", "reverb_size", reverbSize) X (reverbDamp, "Reverb Damping", "reverb_damp", reverbDamp) \
        X (reverbWidth, "Reverb Width", "reverb_width", reverbWidth) X (reverbMix, "Reverb Mix", "reverb_mix", reverbMix)

    enum class ModDest
    {
        none,
        oscAPos, oscAWarp, oscAPitch, oscAFine, oscALevel, oscAPan, oscADetune, oscABlend, oscAWidth,
        oscBPos, oscBWarp, oscBPitch, oscBFine, oscBLevel, oscBPan, oscBDetune, oscBBlend, oscBWidth,
        subLevel, noiseLevel,
        filterCutoff, filterReso, filterDrive, filterMix,
        lfo1Rate, lfo2Rate, lfo3Rate, lfo4Rate,
       #define IMPOOR_ENUM3(e, n, id) e,
       #define IMPOOR_ENUM4(e, n, id, f) e,
        IMPOOR_VOICE_EXTRA_DESTS (IMPOOR_ENUM3)
        IMPOOR_FX_DESTS (IMPOOR_ENUM4)
       #undef IMPOOR_ENUM3
       #undef IMPOOR_ENUM4
        masterVolume,
        count
    };

    // Destinations from here on are applied once for the whole plugin, not per voice.
    constexpr ModDest firstGlobalDest = ModDest::distDrive;

    const juce::StringArray& modDestNames();

    // The parameter each destination modulates (in normalised 0..1 space).
    // Pitch destinations are special-cased: they add +/-24 semitones.
    juce::String modDestParamID (ModDest dest);

    // The destination a knob's parameter maps to (none if it can't be modulated).
    // The SEMI knobs map to pitch: their +/-12 range spans exactly the +/-24 semitone pitch range.
    ModDest modDestForParam (const juce::String& paramID);

    constexpr float pitchModRangeSemitones = 24.0f;

    juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
}
