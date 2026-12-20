#include "Presets.h"
#include "dsp/Wavetables.h"

namespace
{
using Src  = Params::ModSource;
using Dst  = Params::ModDest;
using FT   = Params::FilterType;
using LS   = Params::LfoShape;
using Warp = Params::Warp;

float wt (const char* name)
{
    const int i = WavetableBank::getTableNames().indexOf (name);
    jassert (i >= 0);
    return (float) juce::jmax (0, i);
}

float division (const char* name)
{
    const int i = Params::syncDivisionNames.indexOf (name);
    jassert (i >= 0);
    return (float) juce::jmax (0, i);
}

constexpr float sawPos = 2.0f / 3.0f;   // "Basic Shapes": sine > triangle > saw > square
constexpr float squarePos = 1.0f;

// Fluent helper so presets read like a patch sheet.
struct P
{
    FactoryPreset preset;
    int nextSlot = 0;

    P (const char* name, const char* category) { preset.name = name; preset.category = category; }

    P& set (const juce::String& id, float v)      { preset.values.emplace_back (id, v); return *this; }
    template <typename E> P& set (const juce::String& id, E e) { return set (id, (float) (int) e); }

    P& oscA (const char* table, float pos)          { return set ("oscA_on", 1).set ("oscA_wt", wt (table)).set ("oscA_pos", pos); }
    P& oscB (const char* table, float pos)          { return set ("oscB_on", 1).set ("oscB_wt", wt (table)).set ("oscB_pos", pos); }
    P& noA()                                        { return set ("oscA_on", 0); }
    P& uni (char o, int voices, float detune, float blend = 0.75f)
    {
        const juce::String p = o == 'A' ? "oscA_" : "oscB_";
        return set (p + "unison", (float) voices).set (p + "detune", detune).set (p + "blend", blend);
    }
    P& osc (char o, const char* name, float v)      { return set (juce::String (o == 'A' ? "oscA_" : "oscB_") + name, v); }
    P& filter (FT type, float cutoff, float reso, float drive = 0.0f)
    {
        return set ("filter_on", 1).set ("filter_type", type).set ("filter_cutoff", cutoff)
              .set ("filter_reso", reso).set ("filter_drive", drive);
    }
    P& amp (float a, float d, float s, float r)     { return env (0, a, d, s, r); }
    P& env (int n, float a, float d, float s, float r)
    {
        return set (Params::env (n, "attack"), a).set (Params::env (n, "decay"), d)
              .set (Params::env (n, "sustain"), s).set (Params::env (n, "release"), r);
    }
    P& lfo (int n, LS shape, float rate)            { return set (Params::lfo (n, "shape"), shape).set (Params::lfo (n, "rate"), rate).set (Params::lfo (n, "sync"), 0); }
    P& lfoSync (int n, LS shape, const char* div)   { return set (Params::lfo (n, "shape"), shape).set (Params::lfo (n, "sync"), 1).set (Params::lfo (n, "div"), division (div)); }
    P& lfoMode (int n, Params::LfoMode m)           { return set (Params::lfo (n, "mode"), m); }
    P& mod (Src s, Dst d, float amount)
    {
        jassert (nextSlot < Params::numModSlots);
        const int slot = nextSlot++;
        return set (Params::mod (slot, "src"), s).set (Params::mod (slot, "dst"), d).set (Params::mod (slot, "amt"), amount);
    }
    P& mono (float glide = 0.0f, bool legato = true) { return set ("poly", 1).set ("legato", legato ? 1.0f : 0.0f).set ("glide", glide); }
    P& sub (Params::SubShape shape, int octave, float level) { return set ("sub_on", 1).set ("sub_shape", shape).set ("sub_oct", (float) octave).set ("sub_level", level); }
    P& noise (Params::NoiseType type, float level)  { return set ("noise_on", 1).set ("noise_type", type).set ("noise_level", level); }
    P& dist (Params::DistType type, float drive, float mix = 1.0f) { return set ("dist_on", 1).set ("dist_type", type).set ("dist_drive", drive).set ("dist_mix", mix); }
    P& chorus (float mix, float rate = 0.8f, float depth = 0.3f) { return set ("chorus_on", 1).set ("chorus_mix", mix).set ("chorus_rate", rate).set ("chorus_depth", depth); }
    P& phaser (float mix, float rate = 0.4f)        { return set ("phaser_on", 1).set ("phaser_mix", mix).set ("phaser_rate", rate); }
    P& flanger (float mix, float rate = 0.3f)       { return set ("flanger_on", 1).set ("flanger_mix", mix).set ("flanger_rate", rate); }
    P& delay (const char* div, float fb, float mix) { return set ("delay_on", 1).set ("delay_sync", 1).set ("delay_div", division (div)).set ("delay_fb", fb).set ("delay_mix", mix); }
    P& reverb (float mix, float size = 0.6f)        { return set ("reverb_on", 1).set ("reverb_mix", mix).set ("reverb_size", size); }
    P& comp (float threshold = -18.0f, float ratio = 4.0f) { return set ("comp_on", 1).set ("comp_threshold", threshold).set ("comp_ratio", ratio); }
    P& eq (float low, float mid, float high)        { return set ("eq_on", 1).set ("eq_lowGain", low).set ("eq_midGain", mid).set ("eq_highGain", high); }
    P& master (float v)                             { return set ("master", v); }

    operator FactoryPreset() const                  { return preset; }
};

std::vector<FactoryPreset> buildPresets()
{
    using Params::SubShape;
    using Params::NoiseType;
    using Params::DistType;
    using Params::LfoMode;

    std::vector<FactoryPreset> list;
    auto add = [&list] (const P& p) { list.push_back (p); };

    // ---- Init ----------------------------------------------------------------
    add (P ("Init", "Init").master (0.59f).oscA ("Basic Shapes", sawPos));

    // ---- Bass ------------------------------------------------------------------
    add (P ("Sub Floor", "Bass").master (1.04f).oscA ("Basic Shapes", 0.0f).osc ('A', "oct", -1).mono (0.03f)
            .amp (0.003f, 0.3f, 1.0f, 0.08f).dist (DistType::tube, 0.2f, 0.6f));

    add (P ("Reese Classic", "Bass").master (0.68f).oscA ("Basic Shapes", sawPos).uni ('A', 4, 0.18f, 0.6f)
            .oscB ("Basic Shapes", sawPos).osc ('B', "fine", 9.0f).uni ('B', 2, 0.1f)
            .osc ('A', "oct", -1).osc ('B', "oct", -1)
            .filter (FT::lp24, 900.0f, 0.2f, 0.3f).lfo (0, LS::sine, 0.15f).mod (Src::lfo1, Dst::filterCutoff, 0.12f)
            .mod (Src::macro1, Dst::filterCutoff, 0.35f).mono (0.05f).dist (DistType::softClip, 0.25f).eq (2.0f, 0.0f, 0.0f));

    add (P ("Wobble Monster", "Bass").master (1.25f).oscA ("Growl", 0.3f).oscB ("Square Harmonics", 0.4f).osc ('B', "oct", -1).osc ('B', "level", 0.5f)
            .filter (FT::lp24, 300.0f, 0.45f, 0.4f).lfoSync (0, LS::sine, "1/8")
            .mod (Src::lfo1, Dst::filterCutoff, 0.5f).mod (Src::lfo1, Dst::oscAPos, 0.45f)
            .mod (Src::macro1, Dst::filterReso, 0.4f).mono (0.02f)
            .dist (DistType::fold, 0.3f, 0.5f).comp (-20.0f, 6.0f));

    add (P ("Growl Bass", "Bass").master (0.95f).oscA ("Vocal Growl", 0.0f).osc ('A', "oct", -1).uni ('A', 2, 0.05f)
            .lfoSync (0, LS::triangle, "1/16").mod (Src::lfo1, Dst::oscAPos, 0.8f)
            .filter (FT::dirtyLp, 1500.0f, 0.3f, 0.4f).mod (Src::macro1, Dst::filterCutoff, -0.4f)
            .mono (0.04f).dist (DistType::tube, 0.5f).comp (-18.0f, 5.0f));

    add (P ("FM Punch", "Bass").master (1.10f).oscA ("FM 2:1", 0.2f).osc ('A', "oct", -1).sub (SubShape::sine, -1, 0.6f)
            .env (1, 0.0f, 0.25f, 0.0f, 0.2f).mod (Src::env2, Dst::oscAPos, 0.6f).mono (0.0f, false)
            .amp (0.0f, 0.4f, 0.7f, 0.1f));

    add (P ("Acid Line", "Bass").master (0.80f).oscA ("Basic Shapes", sawPos).osc ('A', "oct", -1)
            .filter (FT::dirtyLp, 300.0f, 0.75f, 0.3f).set ("filter_keytrack", 0.3f)
            .env (1, 0.0f, 0.2f, 0.0f, 0.2f).mod (Src::env2, Dst::filterCutoff, 0.45f).mod (Src::velocity, Dst::filterCutoff, 0.2f)
            .mono (0.08f).dist (DistType::tube, 0.3f).delay ("1/8D", 0.3f, 0.15f));

    add (P ("Deep Square Sub", "Bass").master (1.13f).oscA ("Basic Shapes", squarePos).osc ('A', "oct", -1).osc ('A', "level", 0.55f)
            .sub (SubShape::sine, -1, 0.8f).filter (FT::lp12, 400.0f, 0.1f).mono (0.02f));

    add (P ("Neuro Twist", "Bass").master (1.21f).oscA ("Formant Sweep", 0.3f).oscB ("Sync Sweep", 0.2f).osc ('A', "oct", -1).osc ('B', "oct", -1)
            .lfoSync (0, LS::sawDown, "1/4").lfoSync (1, LS::triangle, "1/8")
            .mod (Src::lfo1, Dst::oscAPos, 0.9f).mod (Src::lfo2, Dst::oscBPos, 0.7f)
            .filter (FT::combPlus, 220.0f, 0.6f).set ("filter_mix", 0.5f).mono (0.03f)
            .dist (DistType::hardClip, 0.4f).comp (-20.0f, 8.0f));

    add (P ("808 Glide", "Bass").master (0.90f).oscA ("Basic Shapes", 0.0f).osc ('A', "oct", -1)
            .env (1, 0.0f, 0.08f, 0.0f, 0.1f).mod (Src::env2, Dst::oscAPitch, 0.5f)
            .amp (0.0f, 1.5f, 0.0f, 0.3f).dist (DistType::tube, 0.4f).mono (0.12f));

    add (P ("Bitcrushed Bass", "Bass").master (1.22f).oscA ("Bitcrush Saw", 0.5f).osc ('A', "oct", -1).oscB ("Chiptune", 0.6f).osc ('B', "oct", -2)
            .osc ('B', "level", 0.5f).dist (DistType::downsample, 0.3f).mono (0.02f));

    add (P ("Hollow Bass", "Bass").master (1.25f).oscA ("Odd To Even", 0.0f).osc ('A', "oct", -1).filter (FT::lp12, 600.0f, 0.15f)
            .mod (Src::macro1, Dst::oscAPos, 1.0f).mono (0.06f));

    add (P ("Dubstep Yoi", "Bass").master (0.81f).oscA ("Vowels AEIOU", 0.5f).osc ('A', "oct", -1).uni ('A', 3, 0.1f)
            .lfoSync (0, LS::sawUp, "1/4").lfoMode (0, LfoMode::retrig)
            .mod (Src::lfo1, Dst::oscAPos, 0.5f).filter (FT::formant, 300.0f, 0.4f, 0.2f).set ("filter_mix", 0.6f)
            .mod (Src::lfo1, Dst::filterCutoff, 0.3f).mono (0.03f).dist (DistType::softClip, 0.4f).comp());

    add (P ("Plucked Sub", "Bass").master (1.25f).oscA ("Sub Shapes", 0.4f).osc ('A', "oct", -1)
            .env (1, 0.0f, 0.05f, 0.0f, 0.05f).mod (Src::env2, Dst::oscAPitch, 0.08f)
            .amp (0.0f, 0.6f, 0.3f, 0.15f).mono (0.0f, false));

    // ---- Lead ------------------------------------------------------------------
    add (P ("Supersaw Lead", "Lead").master (0.16f).oscA ("Basic Shapes", sawPos).uni ('A', 7, 0.3f)
            .oscB ("Basic Shapes", sawPos).uni ('B', 5, 0.2f).osc ('B', "oct", 1).osc ('B', "level", 0.45f)
            .filter (FT::lp12, 9000.0f, 0.1f).set ("glide", 0.03f)
            .delay ("1/8D", 0.35f, 0.2f).reverb (0.2f, 0.5f));

    add (P ("Screamer", "Lead").master (0.32f).oscA ("Tanh Drive", 0.6f).uni ('A', 3, 0.1f)
            .filter (FT::dirtyLp, 3000.0f, 0.55f, 0.3f).lfo (0, LS::sine, 5.5f).set (Params::lfo (0, "smooth"), 0.2f)
            .mod (Src::lfo1, Dst::oscAFine, 0.1f).mod (Src::modWheel, Dst::oscAPos, 0.4f).mono (0.05f)
            .dist (DistType::tube, 0.4f).delay ("1/8", 0.3f, 0.2f).reverb (0.2f));

    add (P ("Chip Lead", "Lead").master (1.25f).oscA ("Chiptune", 0.33f).mono (0.02f)
            .lfo (0, LS::triangle, 6.0f).mod (Src::lfo1, Dst::oscAFine, 0.12f)
            .amp (0.0f, 0.2f, 0.8f, 0.05f).delay ("1/16", 0.25f, 0.2f));

    add (P ("Sync Lead", "Lead").master (0.19f).oscA ("Basic Shapes", sawPos).osc ('A', "warp", (float) (int) Warp::sync).osc ('A', "warpAmt", 0.3f)
            .env (1, 0.0f, 0.6f, 0.2f, 0.3f).mod (Src::env2, Dst::oscAWarp, 0.6f)
            .oscB ("Basic Shapes", sawPos).osc ('B', "oct", -1).osc ('B', "level", 0.4f)
            .filter (FT::lp24, 6000.0f, 0.2f).reverb (0.2f).set ("glide", 0.02f));

    add (P ("Vowel Lead", "Lead").master (1.08f).oscA ("Vowels AEIOU", 0.5f).uni ('A', 2, 0.06f)
            .lfo (0, LS::triangle, 0.4f).mod (Src::lfo1, Dst::oscAPos, 0.5f)
            .chorus (0.3f).reverb (0.25f).mono (0.04f));

    add (P ("Glassy Lead", "Lead").master (0.30f).oscA ("Glass", 0.6f).oscB ("Basic Shapes", 0.0f).osc ('B', "oct", 1).osc ('B', "level", 0.3f)
            .amp (0.01f, 1.0f, 0.8f, 0.4f).delay ("1/8D", 0.4f, 0.25f).reverb (0.3f));

    add (P ("Hoover", "Lead").master (1.25f).oscA ("Pulse Width", 0.5f).uni ('A', 6, 0.5f)
            .oscB ("Basic Shapes", sawPos).osc ('B', "oct", -1).uni ('B', 4, 0.4f)
            .env (1, 0.0f, 0.15f, 0.0f, 0.1f).mod (Src::env2, Dst::oscAPitch, -0.04f).mod (Src::env2, Dst::oscBPitch, -0.04f)
            .lfo (0, LS::sine, 0.3f).mod (Src::lfo1, Dst::oscAPos, 0.3f)
            .phaser (0.4f).chorus (0.3f).mono (0.15f));

    add (P ("Mono Saw Lead", "Lead").master (1.25f).oscA ("Basic Shapes", sawPos).uni ('A', 2, 0.08f)
            .filter (FT::lp24, 2500.0f, 0.35f).env (1, 0.0f, 0.4f, 0.3f, 0.3f).mod (Src::env2, Dst::filterCutoff, 0.3f)
            .mono (0.06f).delay ("1/4", 0.3f, 0.15f));

    add (P ("Big Room Lead", "Lead").master (0.14f).oscA ("Basic Shapes", sawPos).uni ('A', 9, 0.35f)
            .oscB ("Pulse Width", 0.2f).osc ('B', "oct", -1).uni ('B', 3, 0.2f).osc ('B', "level", 0.5f)
            .dist (DistType::softClip, 0.2f).delay ("1/8D", 0.3f, 0.15f).reverb (0.3f, 0.7f));

    add (P ("Formant Talk", "Lead").master (0.29f).oscA ("Basic Shapes", sawPos).uni ('A', 2, 0.05f)
            .filter (FT::formant, 200.0f, 0.5f).lfoSync (0, LS::sampleHold, "1/8").set (Params::lfo (0, "smooth"), 0.3f)
            .mod (Src::lfo1, Dst::filterCutoff, 0.6f).mono (0.03f).reverb (0.15f));

    // ---- Pad -----------------------------------------------------------------------
    add (P ("Warm Pad", "Pad").master (0.35f).oscA ("Basic Shapes", sawPos).uni ('A', 6, 0.2f)
            .oscB ("Saw Harmonics", 0.5f).osc ('B', "oct", -1).uni ('B', 4, 0.15f).osc ('B', "level", 0.5f)
            .filter (FT::lp12, 2200.0f, 0.1f).lfo (0, LS::sine, 0.2f).mod (Src::lfo1, Dst::filterCutoff, 0.08f)
            .amp (1.2f, 2.0f, 0.8f, 2.5f).chorus (0.4f).reverb (0.45f, 0.8f));

    add (P ("Glass Choir", "Pad").master (0.30f).oscA ("Vowels AEIOU", 0.5f).uni ('A', 5, 0.15f)
            .lfo (0, LS::triangle, 0.1f).mod (Src::lfo1, Dst::oscAPos, 0.4f)
            .oscB ("Glass", 0.4f).osc ('B', "oct", 1).osc ('B', "level", 0.3f)
            .amp (1.5f, 2.0f, 0.9f, 3.0f).reverb (0.5f, 0.85f));

    add (P ("Evolving Spectra", "Pad").master (0.67f).oscA ("Spectral A", 0.5f).uni ('A', 4, 0.12f)
            .lfo (0, LS::smoothRandom, 0.05f).mod (Src::lfo1, Dst::oscAPos, 0.45f)
            .oscB ("Spectral B", 0.5f).lfo (1, LS::sine, 0.07f).mod (Src::lfo2, Dst::oscBPos, 0.4f).osc ('B', "level", 0.5f)
            .filter (FT::lp12, 4000.0f, 0.1f).amp (2.0f, 2.0f, 1.0f, 4.0f)
            .reverb (0.55f, 0.9f).delay ("1/4D", 0.4f, 0.2f));

    add (P ("Dark Matter", "Pad").master (0.27f).oscA ("Reso LP Saw", 0.2f).uni ('A', 4, 0.1f).osc ('A', "oct", -1)
            .oscB ("Sub Shapes", 0.3f).osc ('B', "oct", -1).osc ('B', "level", 0.5f)
            .filter (FT::lp24, 900.0f, 0.2f).lfo (0, LS::triangle, 0.08f).mod (Src::lfo1, Dst::oscAPos, 0.3f)
            .noise (NoiseType::brown, 0.1f).amp (2.5f, 2.0f, 1.0f, 5.0f).reverb (0.6f, 0.9f));

    add (P ("Shimmer", "Pad").master (0.29f).oscA ("Harmonic Pluck", 0.1f).uni ('A', 7, 0.1f).osc ('A', "oct", 1)
            .oscB ("Basic Shapes", 0.0f).osc ('B', "oct", 2).osc ('B', "level", 0.2f)
            .amp (0.8f, 2.0f, 0.9f, 4.0f).chorus (0.5f).reverb (0.6f, 0.9f).eq (0.0f, 0.0f, 3.0f));

    add (P ("Strings Ensemble", "Pad").master (0.42f).oscA ("Basic Shapes", sawPos).uni ('A', 8, 0.12f, 0.9f)
            .filter (FT::lp12, 4500.0f, 0.05f).set ("filter_keytrack", 0.3f)
            .amp (0.4f, 1.0f, 0.9f, 1.2f).chorus (0.5f).reverb (0.3f, 0.7f));

    add (P ("Breathing Pad", "Pad").master (0.68f).oscA ("Formant Sweep", 0.3f).uni ('A', 4, 0.1f)
            .noise (NoiseType::pink, 0.15f).filter (FT::lp12, 3000.0f, 0.1f)
            .lfo (0, LS::sine, 0.25f).mod (Src::lfo1, Dst::oscAPos, 0.4f).mod (Src::lfo1, Dst::noiseLevel, 0.1f)
            .amp (1.0f, 2.0f, 0.8f, 3.0f).reverb (0.5f, 0.8f).phaser (0.3f, 0.2f));

    add (P ("Future Bass Chord", "Pad").master (0.23f).oscA ("Basic Shapes", sawPos).uni ('A', 7, 0.25f)
            .oscB ("Square Harmonics", 0.8f).osc ('B', "level", 0.4f)
            .lfoSync (0, LS::sawUp, "1/4").mod (Src::lfo1, Dst::oscALevel, 0.4f).mod (Src::lfo1, Dst::oscBLevel, 0.3f)
            .filter (FT::lp12, 5000.0f, 0.1f).amp (0.02f, 1.0f, 0.9f, 0.5f).chorus (0.3f).reverb (0.35f));

    add (P ("Lo-Fi Chord", "Pad").master (0.70f).oscA ("Organ", 0.4f).oscB ("Half Sine", 0.6f).osc ('B', "level", 0.5f)
            .dist (DistType::bitcrush, 0.4f, 0.5f).filter (FT::lp12, 2500.0f, 0.1f)
            .noise (NoiseType::crackle, 0.1f).set ("filter_routeNoise", 0)
            .lfo (0, LS::sine, 0.5f).mod (Src::lfo1, Dst::oscAFine, 0.04f).mod (Src::lfo1, Dst::oscBFine, 0.04f)
            .amp (0.05f, 1.0f, 0.8f, 0.8f).chorus (0.4f, 0.5f));

    // ---- Pluck -----------------------------------------------------------------------
    add (P ("Basic Pluck", "Pluck").master (0.39f).oscA ("Basic Shapes", sawPos).uni ('A', 3, 0.1f)
            .filter (FT::lp24, 400.0f, 0.25f).env (1, 0.0f, 0.25f, 0.0f, 0.2f).mod (Src::env2, Dst::filterCutoff, 0.55f)
            .amp (0.0f, 0.5f, 0.0f, 0.3f).delay ("1/8D", 0.35f, 0.2f).reverb (0.2f));

    add (P ("Bell Pluck", "Pluck").master (0.33f).oscA ("FM 3:1", 0.6f).env (1, 0.0f, 0.4f, 0.0f, 0.3f).mod (Src::env2, Dst::oscAPos, 0.35f)
            .amp (0.0f, 1.5f, 0.0f, 0.8f).reverb (0.3f, 0.7f));

    add (P ("Kalimba", "Pluck").master (0.32f).oscA ("Harmonic Pluck", 0.7f).oscB ("FM 1:4", 0.3f).osc ('B', "level", 0.25f)
            .env (1, 0.0f, 0.3f, 0.0f, 0.2f).mod (Src::env2, Dst::oscAPos, -0.6f).mod (Src::env2, Dst::oscBLevel, 0.3f)
            .amp (0.0f, 0.6f, 0.0f, 0.4f).reverb (0.25f));

    add (P ("Synth Harp", "Pluck").master (0.52f).oscA ("Basic Shapes", sawPos).oscB ("Basic Shapes", squarePos).osc ('B', "level", 0.4f).osc ('B', "fine", 6.0f)
            .filter (FT::lp12, 1200.0f, 0.15f).env (1, 0.0f, 0.5f, 0.0f, 0.4f).mod (Src::env2, Dst::filterCutoff, 0.4f)
            .amp (0.0f, 1.0f, 0.0f, 1.0f).chorus (0.3f).reverb (0.35f));

    add (P ("Digital Pluck", "Pluck").master (0.64f).oscA ("Digital Steps", 0.5f).osc ('A', "warp", (float) (int) Warp::quantize).osc ('A', "warpAmt", 0.2f)
            .env (1, 0.0f, 0.3f, 0.0f, 0.2f).mod (Src::env2, Dst::oscAPos, -0.4f)
            .amp (0.0f, 0.4f, 0.0f, 0.2f).delay ("1/16", 0.45f, 0.3f));

    add (P ("Marimba", "Pluck").master (0.14f).oscA ("Basic Shapes", 0.0f).oscB ("FM 1:4", 0.5f).osc ('B', "level", 0.4f)
            .env (1, 0.0f, 0.06f, 0.0f, 0.05f).mod (Src::env2, Dst::oscBLevel, 0.6f)
            .amp (0.0f, 0.35f, 0.0f, 0.25f).reverb (0.2f));

    add (P ("House Stab", "Pluck").master (0.32f).oscA ("Organ", 0.6f).uni ('A', 3, 0.08f)
            .filter (FT::lp24, 1500.0f, 0.2f).env (1, 0.0f, 0.3f, 0.0f, 0.2f).mod (Src::env2, Dst::filterCutoff, 0.3f)
            .amp (0.0f, 0.4f, 0.0f, 0.15f).reverb (0.25f));

    add (P ("Arp Sparkle", "Pluck").master (0.34f).oscA ("Glass", 0.3f).oscB ("Basic Shapes", 0.0f).osc ('B', "oct", 1).osc ('B', "level", 0.3f)
            .amp (0.0f, 0.3f, 0.0f, 0.2f).delay ("1/16", 0.5f, 0.35f).reverb (0.3f));

    // ---- Keys -----------------------------------------------------------------------
    add (P ("E-Piano", "Keys").master (0.33f).oscA ("FM 1:1", 0.2f).env (1, 0.0f, 0.8f, 0.1f, 0.4f).mod (Src::env2, Dst::oscAPos, 0.4f)
            .mod (Src::velocity, Dst::oscAPos, 0.3f).oscB ("Basic Shapes", 0.0f).osc ('B', "level", 0.5f)
            .lfo (0, LS::sine, 4.0f).lfoMode (0, LfoMode::free).mod (Src::lfo1, Dst::oscALevel, 0.08f)
            .amp (0.0f, 2.5f, 0.2f, 0.4f).set ("vel_sens", 0.8f).chorus (0.3f).reverb (0.2f));

    add (P ("Drawbar Organ", "Keys").master (0.63f).oscA ("Organ", 0.0f).amp (0.005f, 0.1f, 1.0f, 0.08f)
            .chorus (0.4f, 6.0f, 0.2f).set ("vel_sens", 0.0f).mod (Src::modWheel, Dst::oscAPos, 1.0f));

    add (P ("Clav", "Keys").master (1.25f).oscA ("Pulse Width", 0.7f).filter (FT::bp12, 1500.0f, 0.3f)
            .env (1, 0.0f, 0.15f, 0.0f, 0.1f).mod (Src::env2, Dst::filterCutoff, 0.2f)
            .amp (0.0f, 0.3f, 0.3f, 0.05f).set ("vel_sens", 0.8f));

    add (P ("Poly Brass", "Keys").master (0.30f).oscA ("Basic Shapes", sawPos).uni ('A', 3, 0.12f).oscB ("Basic Shapes", sawPos).osc ('B', "fine", 7.0f)
            .filter (FT::lp24, 700.0f, 0.15f).env (1, 0.08f, 0.5f, 0.4f, 0.3f).mod (Src::env2, Dst::filterCutoff, 0.4f)
            .amp (0.05f, 0.5f, 0.9f, 0.3f).chorus (0.25f).reverb (0.2f));

    add (P ("Tape Keys", "Keys").master (0.59f).oscA ("Saw Harmonics", 0.2f).oscB ("Basic Shapes", 0.0f).osc ('B', "level", 0.5f)
            .lfo (0, LS::smoothRandom, 0.5f).lfoMode (0, LfoMode::free).mod (Src::lfo1, Dst::oscAFine, 0.05f).mod (Src::lfo1, Dst::oscBFine, 0.05f)
            .filter (FT::lp12, 3000.0f, 0.05f).amp (0.0f, 2.0f, 0.3f, 0.5f).chorus (0.3f, 0.4f).noise (NoiseType::crackle, 0.05f));

    // ---- FX & atmosphere -------------------------------------------------------------
    add (P ("Riser Noise", "FX").master (1.25f).noise (NoiseType::white, 0.6f).oscA ("Sync Sweep", 0.0f).osc ('A', "level", 0.4f)
            .filter (FT::bp12, 400.0f, 0.5f).env (1, 8.0f, 1.0f, 1.0f, 2.0f)
            .mod (Src::env2, Dst::filterCutoff, 0.6f).mod (Src::env2, Dst::oscAPos, 1.0f)
            .amp (6.0f, 1.0f, 1.0f, 2.0f).reverb (0.5f).delay ("1/8", 0.4f, 0.3f));

    add (P ("Laser Zap", "FX").master (0.42f).oscA ("Basic Shapes", 0.0f).env (1, 0.0f, 0.15f, 0.0f, 0.1f).mod (Src::env2, Dst::oscAPitch, 1.0f)
            .amp (0.0f, 0.3f, 0.0f, 0.1f).delay ("1/16", 0.4f, 0.25f));

    add (P ("Alien Radio", "FX").master (0.32f).oscA ("Spectral B", 0.5f).lfo (0, LS::sampleHold, 8.0f).mod (Src::lfo1, Dst::oscAPos, 0.8f)
            .oscB ("FM 1:4", 0.5f).osc ('B', "warp", (float) (int) Warp::rm).osc ('B', "warpAmt", 0.6f)
            .filter (FT::combPlus, 800.0f, 0.6f).delay ("1/8D", 0.5f, 0.3f).reverb (0.3f));

    add (P ("Wind", "FX").master (1.03f).noA().noise (NoiseType::pink, 0.6f).filter (FT::bp24, 900.0f, 0.6f)
            .lfo (0, LS::smoothRandom, 0.3f).mod (Src::lfo1, Dst::filterCutoff, 0.35f)
            .amp (2.0f, 1.0f, 1.0f, 3.0f).reverb (0.5f, 0.9f));

    add (P ("Metal Hit", "FX").master (0.33f).oscA ("Metallic", 0.8f).oscB ("Glass", 0.7f).osc ('B', "semi", 7).osc ('B', "level", 0.5f)
            .amp (0.0f, 2.0f, 0.0f, 2.0f).filter (FT::combMinus, 1200.0f, 0.4f).set ("filter_mix", 0.5f).reverb (0.45f));

    add (P ("Vinyl Dreams", "FX").master (0.46f).oscA ("Harmonic Pluck", 0.3f).uni ('A', 4, 0.1f).noise (NoiseType::crackle, 0.3f)
            .set ("filter_routeNoise", 0).filter (FT::lp12, 2000.0f, 0.1f)
            .amp (1.0f, 2.0f, 0.8f, 2.0f).chorus (0.4f).reverb (0.4f, 0.8f));

    // ---- Sequence / rhythmic -----------------------------------------------------------
    add (P ("Trance Gate", "Sequence").master (0.18f).oscA ("Basic Shapes", sawPos).uni ('A', 7, 0.25f)
            .oscB ("Basic Shapes", sawPos).osc ('B', "oct", 1).uni ('B', 3, 0.2f).osc ('B', "level", 0.4f)
            .lfoSync (0, LS::square, "1/16").lfoMode (0, LfoMode::free)
            .mod (Src::lfo1, Dst::oscALevel, 0.75f).mod (Src::lfo1, Dst::oscBLevel, 0.4f)
            .amp (0.02f, 1.0f, 1.0f, 0.4f).delay ("1/8D", 0.3f, 0.2f).reverb (0.3f));

    add (P ("Sidechain Pad", "Sequence").master (0.21f).oscA ("Basic Shapes", sawPos).uni ('A', 6, 0.2f)
            .oscB ("Saw Harmonics", 0.6f).osc ('B', "level", 0.4f)
            .lfoSync (0, LS::sawUp, "1/4").lfoMode (0, LfoMode::free)
            .mod (Src::lfo1, Dst::oscALevel, 0.5f).mod (Src::lfo1, Dst::oscBLevel, 0.3f)
            .filter (FT::lp12, 3500.0f, 0.1f).amp (0.3f, 1.0f, 1.0f, 1.0f).reverb (0.35f));

    add (P ("Triplet Wobble", "Sequence").master (0.92f).oscA ("Square Harmonics", 0.6f).osc ('A', "oct", -1).sub (SubShape::sine, -1, 0.5f)
            .filter (FT::lp24, 250.0f, 0.5f, 0.3f).lfoSync (0, LS::sine, "1/8T")
            .mod (Src::lfo1, Dst::filterCutoff, 0.5f).mono (0.02f).dist (DistType::softClip, 0.3f));

    add (P ("Pulse Arp", "Sequence").master (0.71f).oscA ("Pulse Width", 0.3f).lfo (0, LS::triangle, 0.2f).lfoMode (0, LfoMode::free)
            .mod (Src::lfo1, Dst::oscAPos, 0.4f).filter (FT::lp24, 1800.0f, 0.3f)
            .env (1, 0.0f, 0.15f, 0.0f, 0.1f).mod (Src::env2, Dst::filterCutoff, 0.3f)
            .amp (0.0f, 0.25f, 0.0f, 0.15f).delay ("1/16D", 0.45f, 0.3f));

    return list;
}
}

const std::vector<FactoryPreset>& getFactoryPresets()
{
    static const std::vector<FactoryPreset> presets = buildPresets();
    return presets;
}

// ---- PresetManager ------------------------------------------------------------------------
PresetManager::PresetManager (juce::AudioProcessorValueTreeState& state) : apvts (state)
{
    loadFactoryPreset (0);
}

int PresetManager::getNumFactoryPresets() const                  { return (int) getFactoryPresets().size(); }

juce::String PresetManager::getFactoryPresetName (int index) const
{
    const auto& list = getFactoryPresets();
    if (! juce::isPositiveAndBelow (index, (int) list.size()))
        return {};
    return list[(size_t) index].category + ": " + list[(size_t) index].name;
}

void PresetManager::resetToDefaults()
{
    for (auto* p : apvts.processor.getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (p))
            ranged->setValueNotifyingHost (ranged->getDefaultValue());
}

void PresetManager::loadFactoryPreset (int index)
{
    const auto& list = getFactoryPresets();
    if (! juce::isPositiveAndBelow (index, (int) list.size()))
        return;

    resetToDefaults();

    for (const auto& [id, value] : list[(size_t) index].values)
        if (auto* p = apvts.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
        else
            jassertfalse;   // preset refers to an unknown parameter

    currentFactory = index;
    currentUserFile = juce::File();
    currentName = list[(size_t) index].name;
    sendChangeMessage();
}

juce::File PresetManager::getUserPresetFolder()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
               .getChildFile ("ImPoor").getChildFile ("Presets");
}

juce::Array<juce::File> PresetManager::getUserPresets() const
{
    auto files = getUserPresetFolder().findChildFiles (juce::File::findFiles, false, "*.impoor");
    files.sort();
    return files;
}

bool PresetManager::saveUserPreset (const juce::String& name)
{
    const auto clean = juce::File::createLegalFileName (name.trim());
    if (clean.isEmpty())
        return false;

    auto folder = getUserPresetFolder();
    if (! folder.createDirectory())
        return false;

    auto state = apvts.copyState();
    state.setProperty ("presetName", clean, nullptr);
    auto xml = state.createXml();
    if (xml == nullptr)
        return false;

    const auto file = folder.getChildFile (clean + ".impoor");
    if (! xml->writeTo (file))
        return false;

    currentFactory = -1;
    currentUserFile = file;
    currentName = clean;
    sendChangeMessage();
    return true;
}

void PresetManager::loadUserPreset (const juce::File& file)
{
    auto xml = juce::XmlDocument::parse (file);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        return;

    resetToDefaults();
    apvts.replaceState (juce::ValueTree::fromXml (*xml));

    currentFactory = -1;
    currentUserFile = file;
    currentName = file.getFileNameWithoutExtension();
    sendChangeMessage();
}

void PresetManager::step (int delta)
{
    const int numFactory = getNumFactoryPresets();
    const auto user = getUserPresets();
    const int total = numFactory + user.size();
    if (total == 0)
        return;

    int current = currentFactory;
    if (current < 0)
    {
        const int u = user.indexOf (currentUserFile);
        current = u >= 0 ? numFactory + u : 0;
    }

    const int next = ((current + delta) % total + total) % total;
    if (next < numFactory) loadFactoryPreset (next);
    else                   loadUserPreset (user[next - numFactory]);
}
