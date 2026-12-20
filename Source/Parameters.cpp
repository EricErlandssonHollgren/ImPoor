#include "Parameters.h"
#include "dsp/Wavetables.h"

namespace Params
{
using APF = juce::AudioParameterFloat;
using APC = juce::AudioParameterChoice;
using APB = juce::AudioParameterBool;
using API = juce::AudioParameterInt;
using Range = juce::NormalisableRange<float>;

namespace
{
    Range skewed (float lo, float hi, float centre)
    {
        Range r (lo, hi);
        r.setSkewForCentre (centre);
        return r;
    }

    juce::AudioParameterFloatAttributes withSuffix (const juce::String& suffix, int decimals = 2)
    {
        return juce::AudioParameterFloatAttributes()
            .withLabel (suffix)
            .withStringFromValueFunction ([suffix, decimals] (float v, int) { return juce::String (v, decimals) + (suffix.isEmpty() ? "" : " " + suffix); });
    }

    juce::AudioParameterFloatAttributes percent()
    {
        return juce::AudioParameterFloatAttributes()
            .withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v * 100.0f)) + "%"; });
    }

    juce::AudioParameterFloatAttributes seconds()
    {
        return juce::AudioParameterFloatAttributes()
            .withStringFromValueFunction ([] (float v, int)
            {
                return v < 1.0f ? juce::String (juce::roundToInt (v * 1000.0f)) + " ms"
                                : juce::String (v, 2) + " s";
            });
    }

    juce::AudioParameterFloatAttributes hertz()
    {
        return juce::AudioParameterFloatAttributes()
            .withStringFromValueFunction ([] (float v, int)
            {
                return v < 1000.0f ? juce::String (v, v < 10.0f ? 2 : 0) + " Hz"
                                   : juce::String (v / 1000.0f, 2) + " kHz";
            });
    }

    template <typename Param, typename... Args>
    void add (juce::AudioProcessorValueTreeState::ParameterLayout& layout, const juce::String& id,
              const juce::String& name, Args&&... args)
    {
        layout.add (std::make_unique<Param> (juce::ParameterID { id, 1 }, name, std::forward<Args> (args)...));
    }
}

juce::String modDestParamID (ModDest dest)
{
    switch (dest)
    {
        case ModDest::oscAPos:     return osc (0, "pos");
        case ModDest::oscAWarp:    return osc (0, "warpAmt");
        case ModDest::oscAFine:    return osc (0, "fine");
        case ModDest::oscALevel:   return osc (0, "level");
        case ModDest::oscAPan:     return osc (0, "pan");
        case ModDest::oscADetune:  return osc (0, "detune");
        case ModDest::oscABlend:   return osc (0, "blend");
        case ModDest::oscAWidth:   return osc (0, "width");
        case ModDest::oscBPos:     return osc (1, "pos");
        case ModDest::oscBWarp:    return osc (1, "warpAmt");
        case ModDest::oscBFine:    return osc (1, "fine");
        case ModDest::oscBLevel:   return osc (1, "level");
        case ModDest::oscBPan:     return osc (1, "pan");
        case ModDest::oscBDetune:  return osc (1, "detune");
        case ModDest::oscBBlend:   return osc (1, "blend");
        case ModDest::oscBWidth:   return osc (1, "width");
        case ModDest::subLevel:    return "sub_level";
        case ModDest::noiseLevel:  return "noise_level";
        case ModDest::filterCutoff:return "filter_cutoff";
        case ModDest::filterReso:  return "filter_reso";
        case ModDest::filterDrive: return "filter_drive";
        case ModDest::filterMix:   return "filter_mix";
        case ModDest::lfo1Rate:    return lfo (0, "rate");
        case ModDest::lfo2Rate:    return lfo (1, "rate");
        case ModDest::lfo3Rate:    return lfo (2, "rate");
        case ModDest::lfo4Rate:    return lfo (3, "rate");
       #define IMPOOR_CASE3(e, n, id) case ModDest::e: return id;
       #define IMPOOR_CASE4(e, n, id, f) case ModDest::e: return id;
        IMPOOR_VOICE_EXTRA_DESTS (IMPOOR_CASE3)
        IMPOOR_FX_DESTS (IMPOOR_CASE4)
       #undef IMPOOR_CASE3
       #undef IMPOOR_CASE4
        case ModDest::masterVolume: return "master";
        case ModDest::oscAPitch:
        case ModDest::oscBPitch:
        case ModDest::none:
        case ModDest::count:       break;
    }
    return {};
}

const juce::StringArray& modDestNames()
{
    static const juce::StringArray names = []
    {
        juce::StringArray n {
            "None",
            "A WT Pos", "A Warp", "A Pitch", "A Fine", "A Level", "A Pan", "A Detune", "A Blend", "A Width",
            "B WT Pos", "B Warp", "B Pitch", "B Fine", "B Level", "B Pan", "B Detune", "B Blend", "B Width",
            "Sub Level", "Noise Level",
            "Filter Cutoff", "Filter Reso", "Filter Drive", "Filter Mix",
            "LFO 1 Rate", "LFO 2 Rate", "LFO 3 Rate", "LFO 4 Rate" };
       #define IMPOOR_NAME3(e, name, id) n.add (name);
       #define IMPOOR_NAME4(e, name, id, f) n.add (name);
        IMPOOR_VOICE_EXTRA_DESTS (IMPOOR_NAME3)
        IMPOOR_FX_DESTS (IMPOOR_NAME4)
       #undef IMPOOR_NAME3
       #undef IMPOOR_NAME4
        n.add ("Master Volume");
        jassert (n.size() == (int) ModDest::count);
        return n;
    }();
    return names;
}

ModDest modDestForParam (const juce::String& paramID)
{
    if (paramID == osc (0, "semi")) return ModDest::oscAPitch;
    if (paramID == osc (1, "semi")) return ModDest::oscBPitch;

    for (int d = 1; d < (int) ModDest::count; ++d)
        if (modDestParamID ((ModDest) d) == paramID)
            return (ModDest) d;
    return ModDest::none;
}

juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    const auto& tables = WavetableBank::getTableNames();

    // ---- Oscillators ------------------------------------------------------
    for (int o = 0; o < 2; ++o)
    {
        const juce::String n = o == 0 ? "Osc A " : "Osc B ";
        add<APB> (layout, osc (o, "on"),      n + "On", o == 0);
        add<APC> (layout, osc (o, "wt"),      n + "Wavetable", tables, o == 0 ? 0 : 2);
        add<APF> (layout, osc (o, "pos"),     n + "WT Pos", Range (0.0f, 1.0f), 0.0f, percent());
        add<APC> (layout, osc (o, "warp"),    n + "Warp", warpNames, 0);
        add<APF> (layout, osc (o, "warpAmt"), n + "Warp Amount", Range (0.0f, 1.0f), 0.0f, percent());
        add<API> (layout, osc (o, "oct"),     n + "Octave", -4, 4, 0);
        add<API> (layout, osc (o, "semi"),    n + "Semi", -12, 12, 0);
        add<APF> (layout, osc (o, "fine"),    n + "Fine", Range (-100.0f, 100.0f), 0.0f, withSuffix ("ct", 0));
        add<API> (layout, osc (o, "unison"),  n + "Unison", 1, maxUnison, 1);
        add<APF> (layout, osc (o, "detune"),  n + "Detune", Range (0.0f, 1.0f), 0.25f, percent());
        add<APF> (layout, osc (o, "blend"),   n + "Blend", Range (0.0f, 1.0f), 0.75f, percent());
        add<APF> (layout, osc (o, "width"),   n + "Width", Range (0.0f, 1.0f), 1.0f, percent());
        add<APF> (layout, osc (o, "phase"),   n + "Phase", Range (0.0f, 1.0f), 0.0f, percent());
        add<APF> (layout, osc (o, "rand"),    n + "Rand Phase", Range (0.0f, 1.0f), 1.0f, percent());
        add<APF> (layout, osc (o, "level"),   n + "Level", Range (0.0f, 1.0f), 0.75f, percent());
        add<APF> (layout, osc (o, "pan"),     n + "Pan", Range (-1.0f, 1.0f), 0.0f, withSuffix ("", 2));
    }

    // ---- Sub & noise --------------------------------------------------------
    add<APB> (layout, "sub_on",    "Sub On", false);
    add<APC> (layout, "sub_shape", "Sub Shape", subShapeNames, 0);
    add<API> (layout, "sub_oct",   "Sub Octave", -2, 0, -1);
    add<APF> (layout, "sub_level", "Sub Level", Range (0.0f, 1.0f), 0.75f, percent());
    add<APF> (layout, "sub_pan",   "Sub Pan", Range (-1.0f, 1.0f), 0.0f, withSuffix ("", 2));

    add<APB> (layout, "noise_on",    "Noise On", false);
    add<APC> (layout, "noise_type",  "Noise Type", noiseTypeNames, 0);
    add<APF> (layout, "noise_level", "Noise Level", Range (0.0f, 1.0f), 0.25f, percent());
    add<APF> (layout, "noise_pan",   "Noise Pan", Range (-1.0f, 1.0f), 0.0f, withSuffix ("", 2));

    // ---- Filter ---------------------------------------------------------------
    add<APB> (layout, "filter_on",       "Filter On", false);
    add<APC> (layout, "filter_type",     "Filter Type", filterTypeNames, 1);
    add<APF> (layout, "filter_cutoff",   "Filter Cutoff", skewed (20.0f, 20000.0f, 1000.0f), 20000.0f, hertz());
    add<APF> (layout, "filter_reso",     "Filter Resonance", Range (0.0f, 1.0f), 0.1f, percent());
    add<APF> (layout, "filter_drive",    "Filter Drive", Range (0.0f, 1.0f), 0.0f, percent());
    add<APF> (layout, "filter_mix",      "Filter Mix", Range (0.0f, 1.0f), 1.0f, percent());
    add<APF> (layout, "filter_keytrack", "Filter Keytrack", Range (0.0f, 1.0f), 0.0f, percent());
    add<APB> (layout, "filter_routeA",     "Filter Osc A", true);
    add<APB> (layout, "filter_routeB",     "Filter Osc B", true);
    add<APB> (layout, "filter_routeSub",   "Filter Sub", true);
    add<APB> (layout, "filter_routeNoise", "Filter Noise", true);

    // ---- Envelopes --------------------------------------------------------------
    for (int e = 0; e < numEnvelopes; ++e)
    {
        const juce::String n = "Env " + juce::String (e + 1) + " ";
        add<APF> (layout, env (e, "attack"),  n + "Attack",  skewed (0.0f, 10.0f, 0.5f),  0.002f, seconds());
        add<APF> (layout, env (e, "hold"),    n + "Hold",    skewed (0.0f, 5.0f, 0.5f),   0.0f,   seconds());
        add<APF> (layout, env (e, "decay"),   n + "Decay",   skewed (0.0f, 10.0f, 1.0f),  e == 0 ? 1.0f : 0.5f, seconds());
        add<APF> (layout, env (e, "sustain"), n + "Sustain", Range (0.0f, 1.0f), e == 0 ? 1.0f : 0.0f, percent());
        add<APF> (layout, env (e, "release"), n + "Release", skewed (0.0f, 15.0f, 1.0f),  e == 0 ? 0.15f : 0.3f, seconds());
    }

    // ---- LFOs ---------------------------------------------------------------------
    for (int l = 0; l < numLfos; ++l)
    {
        const juce::String n = "LFO " + juce::String (l + 1) + " ";
        add<APC> (layout, lfo (l, "shape"), n + "Shape", lfoShapeNames, 0);
        add<APF> (layout, lfo (l, "rate"),  n + "Rate", skewed (0.01f, 40.0f, 2.0f), 2.0f, hertz());
        add<APB> (layout, lfo (l, "sync"),  n + "Sync", false);
        add<APC> (layout, lfo (l, "div"),   n + "Division", syncDivisionNames, 8);
        add<APC> (layout, lfo (l, "mode"),  n + "Mode", lfoModeNames, 1);
        add<APF> (layout, lfo (l, "phase"), n + "Phase", Range (0.0f, 1.0f), 0.0f, percent());
        add<APF> (layout, lfo (l, "smooth"),n + "Smooth", Range (0.0f, 1.0f), 0.0f, percent());
    }

    // ---- Voicing & global ---------------------------------------------------------
    add<API> (layout, "poly",       "Polyphony", 1, maxPolyphony, 8);
    add<APB> (layout, "legato",     "Legato", false);
    add<APF> (layout, "glide",      "Glide", skewed (0.0f, 5.0f, 0.3f), 0.0f, seconds());
    add<API> (layout, "bend_range", "Pitch Bend Range", 0, 48, 2);
    add<APF> (layout, "vel_sens",   "Velocity Sensitivity", Range (0.0f, 1.0f), 0.5f, percent());
    add<APF> (layout, "master",     "Master Volume", Range (0.0f, 1.25f), 0.7f, percent());

    for (int m = 0; m < numMacros; ++m)
        add<APF> (layout, macro (m), "Macro " + juce::String (m + 1), Range (0.0f, 1.0f), 0.0f, percent());

    // ---- Modulation matrix --------------------------------------------------------
    for (int s = 0; s < numModSlots; ++s)
    {
        const juce::String n = "Mod " + juce::String (s + 1) + " ";
        add<APC> (layout, mod (s, "src"), n + "Source", modSourceNames, 0);
        add<APC> (layout, mod (s, "dst"), n + "Destination", modDestNames(), 0);
        add<APF> (layout, mod (s, "amt"), n + "Amount", Range (-1.0f, 1.0f), 0.0f, percent());
    }

    // ---- Effects ------------------------------------------------------------------
    add<APB> (layout, "dist_on",    "Distortion On", false);
    add<APC> (layout, "dist_type",  "Distortion Type", distTypeNames, 0);
    add<APF> (layout, "dist_drive", "Distortion Drive", Range (0.0f, 1.0f), 0.3f, percent());
    add<APF> (layout, "dist_mix",   "Distortion Mix", Range (0.0f, 1.0f), 1.0f, percent());

    add<APB> (layout, "flanger_on",    "Flanger On", false);
    add<APF> (layout, "flanger_rate",  "Flanger Rate", skewed (0.02f, 10.0f, 0.5f), 0.3f, hertz());
    add<APF> (layout, "flanger_depth", "Flanger Depth", Range (0.0f, 1.0f), 0.5f, percent());
    add<APF> (layout, "flanger_fb",    "Flanger Feedback", Range (-0.95f, 0.95f), 0.5f, percent());
    add<APF> (layout, "flanger_mix",   "Flanger Mix", Range (0.0f, 1.0f), 0.5f, percent());

    add<APB> (layout, "phaser_on",    "Phaser On", false);
    add<APF> (layout, "phaser_rate",  "Phaser Rate", skewed (0.02f, 10.0f, 0.5f), 0.4f, hertz());
    add<APF> (layout, "phaser_depth", "Phaser Depth", Range (0.0f, 1.0f), 0.6f, percent());
    add<APF> (layout, "phaser_freq",  "Phaser Frequency", skewed (100.0f, 8000.0f, 800.0f), 800.0f, hertz());
    add<APF> (layout, "phaser_fb",    "Phaser Feedback", Range (-0.95f, 0.95f), 0.4f, percent());
    add<APF> (layout, "phaser_mix",   "Phaser Mix", Range (0.0f, 1.0f), 0.5f, percent());

    add<APB> (layout, "chorus_on",    "Chorus On", false);
    add<APF> (layout, "chorus_rate",  "Chorus Rate", skewed (0.02f, 10.0f, 0.8f), 0.8f, hertz());
    add<APF> (layout, "chorus_depth", "Chorus Depth", Range (0.0f, 1.0f), 0.3f, percent());
    add<APF> (layout, "chorus_delay", "Chorus Delay", Range (1.0f, 30.0f), 8.0f, withSuffix ("ms", 1));
    add<APF> (layout, "chorus_fb",    "Chorus Feedback", Range (-0.95f, 0.95f), 0.0f, percent());
    add<APF> (layout, "chorus_mix",   "Chorus Mix", Range (0.0f, 1.0f), 0.5f, percent());

    add<APB> (layout, "delay_on",       "Delay On", false);
    add<APF> (layout, "delay_time",     "Delay Time", skewed (1.0f, 2000.0f, 300.0f), 375.0f, withSuffix ("ms", 0));
    add<APB> (layout, "delay_sync",     "Delay Sync", true);
    add<APC> (layout, "delay_div",      "Delay Division", syncDivisionNames, 6);
    add<APF> (layout, "delay_fb",       "Delay Feedback", Range (0.0f, 0.95f), 0.4f, percent());
    add<APB> (layout, "delay_pingpong", "Delay Ping-Pong", true);
    add<APF> (layout, "delay_tone",     "Delay Hi Cut", skewed (500.0f, 20000.0f, 4000.0f), 8000.0f, hertz());
    add<APF> (layout, "delay_mix",      "Delay Mix", Range (0.0f, 1.0f), 0.25f, percent());

    add<APB> (layout, "comp_on",        "Compressor On", false);
    add<APF> (layout, "comp_threshold", "Comp Threshold", Range (-60.0f, 0.0f), -18.0f, withSuffix ("dB", 1));
    add<APF> (layout, "comp_ratio",     "Comp Ratio", skewed (1.0f, 20.0f, 4.0f), 4.0f, withSuffix (":1", 1));
    add<APF> (layout, "comp_attack",    "Comp Attack", skewed (0.1f, 100.0f, 10.0f), 5.0f, withSuffix ("ms", 1));
    add<APF> (layout, "comp_release",   "Comp Release", skewed (5.0f, 1000.0f, 100.0f), 100.0f, withSuffix ("ms", 0));
    add<APF> (layout, "comp_gain",      "Comp Makeup", Range (0.0f, 24.0f), 3.0f, withSuffix ("dB", 1));

    add<APB> (layout, "eq_on",        "EQ On", false);
    add<APF> (layout, "eq_lowGain",   "EQ Low Gain", Range (-18.0f, 18.0f), 0.0f, withSuffix ("dB", 1));
    add<APF> (layout, "eq_lowFreq",   "EQ Low Freq", skewed (20.0f, 1000.0f, 150.0f), 120.0f, hertz());
    add<APF> (layout, "eq_midGain",   "EQ Mid Gain", Range (-18.0f, 18.0f), 0.0f, withSuffix ("dB", 1));
    add<APF> (layout, "eq_midFreq",   "EQ Mid Freq", skewed (100.0f, 10000.0f, 1000.0f), 1000.0f, hertz());
    add<APF> (layout, "eq_midQ",      "EQ Mid Q", skewed (0.2f, 10.0f, 1.0f), 0.8f, withSuffix ("", 2));
    add<APF> (layout, "eq_highGain",  "EQ High Gain", Range (-18.0f, 18.0f), 0.0f, withSuffix ("dB", 1));
    add<APF> (layout, "eq_highFreq",  "EQ High Freq", skewed (1000.0f, 18000.0f, 6000.0f), 6000.0f, hertz());

    add<APB> (layout, "reverb_on",      "Reverb On", false);
    add<APF> (layout, "reverb_size",    "Reverb Size", Range (0.0f, 1.0f), 0.6f, percent());
    add<APF> (layout, "reverb_damp",    "Reverb Damping", Range (0.0f, 1.0f), 0.5f, percent());
    add<APF> (layout, "reverb_width",   "Reverb Width", Range (0.0f, 1.0f), 1.0f, percent());
    add<APF> (layout, "reverb_mix",     "Reverb Mix", Range (0.0f, 1.0f), 0.25f, percent());

    return layout;
}
}
