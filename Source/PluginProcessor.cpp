#include "PluginProcessor.h"
#include "PluginEditor.h"

ImPoorProcessor::ImPoorProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "ImPoorState", Params::createLayout()),
      presets (apvts)
{
    cacheParameters();
}

void ImPoorProcessor::cacheParameters()
{
    auto ref = [this] (const juce::String& id)
    {
        auto* p = apvts.getRawParameterValue (id);
        jassert (p != nullptr);
        return p;
    };

    for (int o = 0; o < 2; ++o)
    {
        auto r = [&] (const char* n) { return ref (Params::osc (o, n)); };
        oscRefs[o] = { r ("on"), r ("wt"), r ("pos"), r ("warp"), r ("warpAmt"), r ("oct"), r ("semi"), r ("fine"),
                       r ("unison"), r ("detune"), r ("blend"), r ("width"), r ("phase"), r ("rand"), r ("level"), r ("pan") };
    }

    for (int n = 0; n < Params::numEnvelopes; ++n)
        envRefs[n] = { ref (Params::env (n, "attack")), ref (Params::env (n, "hold")), ref (Params::env (n, "decay")),
                       ref (Params::env (n, "sustain")), ref (Params::env (n, "release")) };

    for (int n = 0; n < Params::numLfos; ++n)
        lfoRefs[n] = { ref (Params::lfo (n, "shape")), ref (Params::lfo (n, "rate")), ref (Params::lfo (n, "sync")),
                       ref (Params::lfo (n, "div")), ref (Params::lfo (n, "mode")), ref (Params::lfo (n, "phase")),
                       ref (Params::lfo (n, "smooth")) };

    for (int s = 0; s < Params::numModSlots; ++s)
        modRefs[s] = { ref (Params::mod (s, "src")), ref (Params::mod (s, "dst")), ref (Params::mod (s, "amt")) };

    for (int m = 0; m < Params::numMacros; ++m)
        macroRefs[m] = ref (Params::macro (m));

   #define IMPOOR_CACHE_REF(name) flat.name = ref (#name);
    IMPOOR_FLAT_PARAMS (IMPOOR_CACHE_REF)
   #undef IMPOOR_CACHE_REF

    for (int d = 1; d < (int) Params::ModDest::count; ++d)
    {
        const auto id = Params::modDestParamID ((Params::ModDest) d);
        engineParams.destParam[d] = id.isNotEmpty() ? apvts.getParameter (id) : nullptr;
    }
}

bool ImPoorProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void ImPoorProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, &wavetables.get());
    effects.prepare (sampleRate, samplesPerBlock);
    keyboardState.reset();
    lastMaster = -1.0f;
}

void ImPoorProcessor::readParameters()
{
    auto f = [] (const std::atomic<float>* p) { return p->load (std::memory_order_relaxed); };
    auto i = [&] (const std::atomic<float>* p) { return juce::roundToInt (f (p)); };
    auto b = [&] (const std::atomic<float>* p) { return f (p) >= 0.5f; };

    auto& e = engineParams;

    for (int o = 0; o < 2; ++o)
    {
        const auto& r = oscRefs[o];
        auto& s = e.osc[o];
        s.on = r.on->load() >= 0.5f;
        s.table = juce::roundToInt (r.wt->load());
        s.pos = r.pos->load();
        s.warp = juce::roundToInt (r.warp->load());
        s.warpAmt = r.warpAmt->load();
        s.octave = juce::roundToInt (r.oct->load());
        s.semi = juce::roundToInt (r.semi->load());
        s.fine = r.fine->load();
        s.unison = juce::roundToInt (r.unison->load());
        s.detune = r.detune->load();
        s.blend = r.blend->load();
        s.width = r.width->load();
        s.phase = r.phase->load();
        s.randPhase = r.rand->load();
        s.level = r.level->load();
        s.pan = r.pan->load();
    }

    e.subOn = b (flat.sub_on); e.subShape = i (flat.sub_shape); e.subOctave = i (flat.sub_oct);
    e.subLevel = f (flat.sub_level); e.subPan = f (flat.sub_pan);
    e.noiseOn = b (flat.noise_on); e.noiseType = i (flat.noise_type); e.noiseLevel = f (flat.noise_level); e.noisePan = f (flat.noise_pan);

    e.filterOn = b (flat.filter_on); e.filterType = i (flat.filter_type);
    e.cutoff = f (flat.filter_cutoff); e.reso = f (flat.filter_reso); e.drive = f (flat.filter_drive);
    e.filterMix = f (flat.filter_mix); e.keytrack = f (flat.filter_keytrack);
    e.routeA = b (flat.filter_routeA); e.routeB = b (flat.filter_routeB);
    e.routeSub = b (flat.filter_routeSub); e.routeNoise = b (flat.filter_routeNoise);

    for (int n = 0; n < Params::numEnvelopes; ++n)
        e.env[n] = { f (envRefs[n].attack), f (envRefs[n].hold), f (envRefs[n].decay),
                     f (envRefs[n].sustain), f (envRefs[n].release) };

    for (int n = 0; n < Params::numLfos; ++n)
        e.lfo[n] = { i (lfoRefs[n].shape), f (lfoRefs[n].rate), b (lfoRefs[n].sync),
                     i (lfoRefs[n].div), i (lfoRefs[n].mode), f (lfoRefs[n].phase), f (lfoRefs[n].smooth) };

    e.polyphony = i (flat.poly); e.legato = b (flat.legato); e.glide = f (flat.glide);
    e.bendRange = i (flat.bend_range); e.velSens = f (flat.vel_sens); e.master = f (flat.master);

    for (int m = 0; m < Params::numMacros; ++m)
        e.macros[m] = f (macroRefs[m]);

    e.anyModulation = false;
    for (int s = 0; s < Params::numModSlots; ++s)
    {
        e.mods[s] = { i (modRefs[s].src), i (modRefs[s].dst), f (modRefs[s].amt) };
        e.anyModulation |= (e.mods[s].source > 0 && e.mods[s].dest > 0 && e.mods[s].amount != 0.0f);
    }

    double bpm = 120.0;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto hostBpm = pos->getBpm())
                bpm = *hostBpm;
    e.bpm = bpm;

    auto& x = fxParams;
    x.bpm = bpm;
    x.distOn = b (flat.dist_on); x.distType = i (flat.dist_type); x.distDrive = f (flat.dist_drive); x.distMix = f (flat.dist_mix);
    x.flangerOn = b (flat.flanger_on); x.flangerRate = f (flat.flanger_rate); x.flangerDepth = f (flat.flanger_depth);
    x.flangerFb = f (flat.flanger_fb); x.flangerMix = f (flat.flanger_mix);
    x.phaserOn = b (flat.phaser_on); x.phaserRate = f (flat.phaser_rate); x.phaserDepth = f (flat.phaser_depth);
    x.phaserFreq = f (flat.phaser_freq); x.phaserFb = f (flat.phaser_fb); x.phaserMix = f (flat.phaser_mix);
    x.chorusOn = b (flat.chorus_on); x.chorusRate = f (flat.chorus_rate); x.chorusDepth = f (flat.chorus_depth);
    x.chorusDelay = f (flat.chorus_delay); x.chorusFb = f (flat.chorus_fb); x.chorusMix = f (flat.chorus_mix);
    x.delayOn = b (flat.delay_on); x.delayTimeMs = f (flat.delay_time); x.delaySync = b (flat.delay_sync); x.delayDiv = i (flat.delay_div);
    x.delayFb = f (flat.delay_fb); x.delayPingPong = b (flat.delay_pingpong); x.delayTone = f (flat.delay_tone); x.delayMix = f (flat.delay_mix);
    x.compOn = b (flat.comp_on); x.compThreshold = f (flat.comp_threshold); x.compRatio = f (flat.comp_ratio);
    x.compAttack = f (flat.comp_attack); x.compRelease = f (flat.comp_release); x.compGain = f (flat.comp_gain);
    x.eqOn = b (flat.eq_on); x.eqLowGain = f (flat.eq_lowGain); x.eqLowFreq = f (flat.eq_lowFreq); x.eqMidGain = f (flat.eq_midGain);
    x.eqMidFreq = f (flat.eq_midFreq); x.eqMidQ = f (flat.eq_midQ); x.eqHighGain = f (flat.eq_highGain); x.eqHighFreq = f (flat.eq_highFreq);
    x.reverbOn = b (flat.reverb_on); x.reverbSize = f (flat.reverb_size); x.reverbDamp = f (flat.reverb_damp);
    x.reverbWidth = f (flat.reverb_width); x.reverbMix = f (flat.reverb_mix);
}

void ImPoorProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;

    buffer.clear();
    keyboardState.processNextMidiBuffer (midi, 0, buffer.getNumSamples(), true);

    readParameters();

    // Render in short chunks so modulation of the effects and master volume moves smoothly.
    const int total = buffer.getNumSamples();
    for (int start = 0; start < total; start += modChunk)
    {
        const int num = juce::jmin (modChunk, total - start);
        engine.process (buffer, midi, start, num, engineParams);
        applyGlobalModulation (start + num >= total);

        juce::AudioBuffer<float> chunk (buffer.getArrayOfWritePointers(), buffer.getNumChannels(), start, num);
        effects.process (chunk, fxModulated);

        // Master volume after the effects, ramped to avoid zipper noise.
        if (lastMaster < 0.0f) lastMaster = masterModulated;
        chunk.applyGainRamp (0, num, lastMaster, masterModulated);
        lastMaster = masterModulated;
    }

    // Safety: never let a runaway patch blast the speakers.
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
    {
        auto* d = buffer.getWritePointer (ch);
        for (int n = 0; n < buffer.getNumSamples(); ++n)
            if (! std::isfinite (d[n])) { d[n] = 0.0f; engine.allNotesOff(); effects.reset(); }
    }
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
        juce::FloatVectorOperations::clip (buffer.getWritePointer (ch), buffer.getReadPointer (ch), -2.0f, 2.0f, buffer.getNumSamples());

    activeVoices.store (engine.getNumActiveVoices());
    outputLevel.store (buffer.getMagnitude (0, buffer.getNumSamples()));
    midi.clear();
}

void ImPoorProcessor::applyGlobalModulation (bool storeDisplay)
{
    using Params::ModDest;
    constexpr int numDest = (int) ModDest::count;

    fxModulated = fxParams;
    masterModulated = engineParams.master;

    if (! engineParams.anyModulation)
    {
        if (storeDisplay)
            for (auto& d : modDisplay)
                d.store (0.0f, std::memory_order_relaxed);
        return;
    }

    float sources[(int) Params::ModSource::count];
    const bool voiceSounding = engine.getGlobalSources (sources, engineParams);

    float sum[numDest] {};
    for (const auto& slot : engineParams.mods)
        if (slot.source > 0 && slot.dest > 0 && slot.amount != 0.0f
            && slot.source < (int) Params::ModSource::count && slot.dest < numDest)
            sum[slot.dest] += slot.amount * sources[slot.source];

    auto modded = [&] (ModDest d, float base)
    {
        auto* param = engineParams.destParam[(int) d];
        if (param == nullptr || sum[(int) d] == 0.0f)
            return base;
        return param->convertFrom0to1 (juce::jlimit (0.0f, 1.0f, param->convertTo0to1 (base) + sum[(int) d]));
    };

   #define IMPOOR_APPLY_FX(e, n, id, field) fxModulated.field = modded (ModDest::e, fxParams.field);
    IMPOOR_FX_DESTS (IMPOOR_APPLY_FX)
   #undef IMPOOR_APPLY_FX
    masterModulated = modded (ModDest::masterVolume, engineParams.master);

    if (storeDisplay)
        for (int d = 0; d < numDest; ++d)
        {
            // Per-voice destinations only move while a note is sounding.
            const bool global = d >= (int) Params::firstGlobalDest;
            modDisplay[d].store (global || voiceSounding ? sum[d] : 0.0f, std::memory_order_relaxed);
        }
}

juce::AudioProcessorEditor* ImPoorProcessor::createEditor()
{
    return new ImPoorEditor (*this);
}

int ImPoorProcessor::getNumPrograms()                          { return juce::jmax (1, presets.getNumFactoryPresets()); }
int ImPoorProcessor::getCurrentProgram()                       { return juce::jmax (0, presets.getCurrentFactoryIndex()); }
void ImPoorProcessor::setCurrentProgram (int index)            { presets.loadFactoryPreset (index); }
const juce::String ImPoorProcessor::getProgramName (int index) { return presets.getFactoryPresetName (index); }

void ImPoorProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("presetName", presets.getCurrentPresetName(), nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void ImPoorProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto state = juce::ValueTree::fromXml (*xml);
            presets.setCurrentPresetName (state.getProperty ("presetName", "Init").toString());
            apvts.replaceState (state);
        }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ImPoorProcessor();
}
