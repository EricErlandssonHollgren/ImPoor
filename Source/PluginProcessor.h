#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include "Parameters.h"
#include "Presets.h"
#include "dsp/SynthEngine.h"
#include "dsp/Effects.h"
#include "ModulationDisplay.h"

class ImPoorProcessor : public juce::AudioProcessor,
                        public ModulationDisplay
{
public:
    ImPoorProcessor();
    ~ImPoorProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override                         { return true; }

    const juce::String getName() const override             { return "ImPoor"; }
    bool acceptsMidi() const override                       { return true; }
    bool producesMidi() const override                      { return false; }
    bool isMidiEffect() const override                      { return false; }
    double getTailLengthSeconds() const override            { return 4.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;
    juce::MidiKeyboardState keyboardState;
    PresetManager presets;

    const WavetableBank& getWavetables() const noexcept     { return *wavetables; }
    int getActiveVoiceCount() const noexcept                { return activeVoices.load(); }
    float getOutputLevel() const noexcept                   { return outputLevel.load(); }

    float getModulationOffset (int dest) const noexcept override
    {
        return juce::isPositiveAndBelow (dest, (int) Params::ModDest::count) ? modDisplay[dest].load (std::memory_order_relaxed) : 0.0f;
    }

private:
    void cacheParameters();
    void readParameters();
    void applyGlobalModulation (bool storeDisplay);

    juce::SharedResourcePointer<WavetableBank> wavetables;
    SynthEngine engine;
    Effects effects;

    EngineParams engineParams;
    FxParams fxParams;

    // Raw parameter pointers, looked up once.
    struct OscRefs { std::atomic<float> *on, *wt, *pos, *warp, *warpAmt, *oct, *semi, *fine, *unison,
                                        *detune, *blend, *width, *phase, *rand, *level, *pan; };
    OscRefs oscRefs[2] {};

    struct EnvRefs { std::atomic<float> *attack, *hold, *decay, *sustain, *release; };
    struct LfoRefs { std::atomic<float> *shape, *rate, *sync, *div, *mode, *phase, *smooth; };
    struct ModRefs { std::atomic<float> *src, *dst, *amt; };
    EnvRefs envRefs[Params::numEnvelopes] {};
    LfoRefs lfoRefs[Params::numLfos] {};
    ModRefs modRefs[Params::numModSlots] {};
    std::atomic<float>* macroRefs[Params::numMacros] {};

   #define IMPOOR_FLAT_PARAMS(X) \
        X(sub_on) X(sub_shape) X(sub_oct) X(sub_level) X(sub_pan) \
        X(noise_on) X(noise_type) X(noise_level) X(noise_pan) \
        X(filter_on) X(filter_type) X(filter_cutoff) X(filter_reso) X(filter_drive) X(filter_mix) X(filter_keytrack) \
        X(filter_routeA) X(filter_routeB) X(filter_routeSub) X(filter_routeNoise) \
        X(poly) X(legato) X(glide) X(bend_range) X(vel_sens) X(master) \
        X(dist_on) X(dist_type) X(dist_drive) X(dist_mix) \
        X(flanger_on) X(flanger_rate) X(flanger_depth) X(flanger_fb) X(flanger_mix) \
        X(phaser_on) X(phaser_rate) X(phaser_depth) X(phaser_freq) X(phaser_fb) X(phaser_mix) \
        X(chorus_on) X(chorus_rate) X(chorus_depth) X(chorus_delay) X(chorus_fb) X(chorus_mix) \
        X(delay_on) X(delay_time) X(delay_sync) X(delay_div) X(delay_fb) X(delay_pingpong) X(delay_tone) X(delay_mix) \
        X(comp_on) X(comp_threshold) X(comp_ratio) X(comp_attack) X(comp_release) X(comp_gain) \
        X(eq_on) X(eq_lowGain) X(eq_lowFreq) X(eq_midGain) X(eq_midFreq) X(eq_midQ) X(eq_highGain) X(eq_highFreq) \
        X(reverb_on) X(reverb_size) X(reverb_damp) X(reverb_width) X(reverb_mix)

    struct FlatRefs
    {
       #define IMPOOR_DECLARE_REF(name) std::atomic<float>* name = nullptr;
        IMPOOR_FLAT_PARAMS (IMPOOR_DECLARE_REF)
       #undef IMPOOR_DECLARE_REF
    } flat;

    static constexpr int modChunk = 64;   // effects modulation is updated every 64 samples
    FxParams fxModulated;
    float masterModulated = 0.7f;
    std::atomic<float> modDisplay[(int) Params::ModDest::count] {};

    float lastMaster = -1.0f;
    std::atomic<int> activeVoices { 0 };
    std::atomic<float> outputLevel { 0.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ImPoorProcessor)
};
