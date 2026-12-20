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
        macro1, macro2, macro3, macro4, count
    };
    const juce::StringArray modSourceNames { "None", "Env 2", "Env 3", "Env 4", "LFO 1", "LFO 2", "LFO 3", "LFO 4",
                                             "Velocity", "Note", "Mod Wheel", "Aftertouch", "Random",
                                             "Macro 1", "Macro 2", "Macro 3", "Macro 4" };

    enum class ModDest
    {
        none,
        oscAPos, oscAWarp, oscAPitch, oscAFine, oscALevel, oscAPan, oscADetune, oscABlend, oscAWidth,
        oscBPos, oscBWarp, oscBPitch, oscBFine, oscBLevel, oscBPan, oscBDetune, oscBBlend, oscBWidth,
        subLevel, noiseLevel,
        filterCutoff, filterReso, filterDrive, filterMix,
        lfo1Rate, lfo2Rate, lfo3Rate, lfo4Rate,
        count
    };
    const juce::StringArray modDestNames {
        "None",
        "A WT Pos", "A Warp", "A Pitch", "A Fine", "A Level", "A Pan", "A Detune", "A Blend", "A Width",
        "B WT Pos", "B Warp", "B Pitch", "B Fine", "B Level", "B Pan", "B Detune", "B Blend", "B Width",
        "Sub Level", "Noise Level",
        "Filter Cutoff", "Filter Reso", "Filter Drive", "Filter Mix",
        "LFO 1 Rate", "LFO 2 Rate", "LFO 3 Rate", "LFO 4 Rate" };

    // The parameter each destination modulates (in normalised 0..1 space).
    // Pitch destinations are special-cased: they add +/-24 semitones.
    juce::String modDestParamID (ModDest dest);

    constexpr float pitchModRangeSemitones = 24.0f;

    juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
}
