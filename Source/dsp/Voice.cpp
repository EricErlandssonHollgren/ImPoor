#include "Voice.h"

using Params::ModDest;
using Params::ModSource;
using Params::Warp;

namespace
{
inline double midiToHz (double note) noexcept { return 440.0 * std::pow (2.0, (note - 69.0) / 12.0); }

inline float polyBlep (double t, double dt) noexcept
{
    if (t < dt)       { t /= dt;               return (float) (t + t - t * t - 1.0); }
    if (t > 1.0 - dt) { t = (t - 1.0) / dt;    return (float) (t * t + t + t + 1.0); }
    return 0.0f;
}

inline void panGains (float pan, float& l, float& r) noexcept
{
    const float angle = (juce::jlimit (-1.0f, 1.0f, pan) + 1.0f) * juce::MathConstants<float>::pi * 0.25f;
    l = std::cos (angle) * juce::MathConstants<float>::sqrt2;
    r = std::sin (angle) * juce::MathConstants<float>::sqrt2;
}

constexpr ModDest oscDest[2][9] {
    { ModDest::oscAPos, ModDest::oscAWarp, ModDest::oscAPitch, ModDest::oscAFine, ModDest::oscALevel,
      ModDest::oscAPan, ModDest::oscADetune, ModDest::oscABlend, ModDest::oscAWidth },
    { ModDest::oscBPos, ModDest::oscBWarp, ModDest::oscBPitch, ModDest::oscBFine, ModDest::oscBLevel,
      ModDest::oscBPan, ModDest::oscBDetune, ModDest::oscBBlend, ModDest::oscBWidth } };
enum OscDestIndex { dPos, dWarp, dPitch, dFine, dLevel, dPan, dDetune, dBlend, dWidth };

constexpr ModDest lfoRateDest[Params::numLfos] { ModDest::lfo1Rate, ModDest::lfo2Rate, ModDest::lfo3Rate, ModDest::lfo4Rate };

constexpr ModDest envDest[Params::numEnvelopes][4] {
    { ModDest::env1Attack, ModDest::env1Decay, ModDest::env1Sustain, ModDest::env1Release },
    { ModDest::env2Attack, ModDest::env2Decay, ModDest::env2Sustain, ModDest::env2Release },
    { ModDest::env3Attack, ModDest::env3Decay, ModDest::env3Sustain, ModDest::env3Release },
    { ModDest::env4Attack, ModDest::env4Decay, ModDest::env4Sustain, ModDest::env4Release } };
}

void Voice::prepare (double sr, const WavetableBank* wavetables, int voiceIndex)
{
    sampleRate = sr;
    bank = wavetables;
    ampEnv.setSampleRate (sr);
    for (auto& e : modEnv)
        e.setSampleRate (sr);
    filter.setSampleRate (sr);
    rngState = (juce::uint32) (0x9E3779B9u * (juce::uint32) (voiceIndex + 1)) | 1u;
    rng.setSeed (1234 + voiceIndex * 7919);
    kill();
}

void Voice::start (int midiNote, float vel, float startPitch, bool retrigger,
                   const EngineParams& p, const GlobalModState& g)
{
    const bool wasActive = isActive();

    note = midiNote;
    velocity = vel;
    keyDown = true;
    sustained = false;
    age = ++ageCounter;
    noteRandom = rng.nextFloat() * 2.0f - 1.0f;
    targetPitch = (float) midiNote;
    currentPitch = startPitch;

    if (retrigger || ! wasActive)
    {
        ampEnv.trigger();
        for (auto& e : modEnv)
            e.trigger();

        for (int i = 0; i < Params::numLfos; ++i)
            lfos[i].start (p.lfo[i], g.freeLfoPhase[i], rng);

        for (int o = 0; o < 2; ++o)
            for (int u = 0; u < maxUnison; ++u)
            {
                const double ph = p.osc[o].phase + p.osc[o].randPhase * rng.nextDouble();
                osc[o].phase[u] = ph - std::floor (ph);
            }
    }

    if (! wasActive)
    {
        filter.reset();
        subPhase = 0.0;
        brown = 0.0f;
        std::fill (std::begin (pink), std::end (pink), 0.0f);
    }

    samplesUntilControl = 0;
}

void Voice::release() noexcept
{
    keyDown = false;
    sustained = false;
    ampEnv.release();
    for (auto& e : modEnv)
        e.release();
}

void Voice::kill() noexcept
{
    keyDown = false;
    sustained = false;
    ampEnv.reset();
    for (auto& e : modEnv)
        e.reset();
}

float Voice::modded (ModDest d, float base, const EngineParams& p) const noexcept
{
    const float m = modSum[(int) d];
    if (m == 0.0f)
        return base;

    auto* param = p.destParam[(int) d];
    if (param == nullptr)
        return base;

    const float norm = juce::jlimit (0.0f, 1.0f, param->convertTo0to1 (base) + m);
    return param->convertFrom0to1 (norm);
}

void Voice::updateControl (const EngineParams& p, const GlobalModState& g, int samples) noexcept
{
    const double dt = samples / sampleRate;

    // ---- Modulation sources ------------------------------------------------
    float* src = sources;
    src[(int) ModSource::env1] = ampEnv.getValue();
    src[(int) ModSource::env2] = modEnv[0].getValue();
    src[(int) ModSource::env3] = modEnv[1].getValue();
    src[(int) ModSource::env4] = modEnv[2].getValue();

    for (int i = 0; i < Params::numLfos; ++i)
    {
        const auto& ls = p.lfo[i];
        const float rate = ls.sync ? (float) (p.bpm / 60.0 / Params::syncDivisionBeats (ls.division))
                                   : modded (lfoRateDest[i], ls.rate, p);
        lfoValues[i] = lfos[i].advance (ls, rate, dt, rng);
        src[(int) ModSource::lfo1 + i] = lfoValues[i];
    }

    src[(int) ModSource::velocity]   = velocity;
    src[(int) ModSource::note]       = (float) (note - 60) / 60.0f;
    src[(int) ModSource::modWheel]   = g.modWheel;
    src[(int) ModSource::aftertouch] = g.aftertouch;
    src[(int) ModSource::random]     = noteRandom;
    for (int m = 0; m < Params::numMacros; ++m)
        src[(int) ModSource::macro1 + m] = p.macros[m];

    std::fill (std::begin (modSum), std::end (modSum), 0.0f);

    if (p.anyModulation)
        for (const auto& slot : p.mods)
            if (slot.source > 0 && slot.dest > 0 && slot.amount != 0.0f
                && slot.source < (int) ModSource::count && slot.dest < numDest)
                modSum[slot.dest] += slot.amount * src[slot.source];

    // ---- Envelope settings ----------------------------------------------------
    for (int e = 0; e < Params::numEnvelopes; ++e)
    {
        envSet[e] = p.env[e];
        if (p.anyModulation)
        {
            envSet[e].attack  = modded (envDest[e][0], p.env[e].attack, p);
            envSet[e].decay   = modded (envDest[e][1], p.env[e].decay, p);
            envSet[e].sustain = modded (envDest[e][2], p.env[e].sustain, p);
            envSet[e].release = modded (envDest[e][3], p.env[e].release, p);
        }
    }

    // ---- Pitch & glide ------------------------------------------------------
    if (p.glide > 0.0005f)
        currentPitch = targetPitch + (currentPitch - targetPitch) * (float) std::exp (-dt * 4.6 / p.glide);
    else
        currentPitch = targetPitch;

    const float basePitch = currentPitch + g.pitchBend * (float) p.bendRange;

    // ---- Wavetable oscillators ------------------------------------------------
    for (int o = 0; o < 2; ++o)
    {
        const auto& set = p.osc[o];
        auto& s = osc[o];
        oscOn[o] = set.on ? 1.0f : 0.0f;
        if (! set.on)
            continue;

        const auto& wt = bank->getTable (set.table);
        const auto* d = oscDest[o];

        const float pitch = basePitch + (float) (set.octave * 12 + set.semi)
                          + modded (d[dFine], set.fine, p) / 100.0f
                          + modSum[(int) d[dPitch]] * Params::pitchModRangeSemitones;
        const float level  = modded (d[dLevel],  set.level, p);
        const float pan    = modded (d[dPan],    set.pan, p);
        const float detune = modded (d[dDetune], set.detune, p);
        const float blend  = modded (d[dBlend],  set.blend, p);
        const float width  = modded (d[dWidth],  set.width, p);

        s.framePos = modded (d[dPos], set.pos, p) * (float) (wt.numFrames - 1);
        s.warpAmt  = modded (d[dWarp], set.warpAmt, p);
        s.voices   = juce::jlimit (1, maxUnison, set.unison);

        const double freq = midiToHz (pitch);
        const int n = s.voices;

        // Unison: spread voices across -1..1, centre voice(s) weighted by blend.
        float weights[maxUnison];
        float power = 0.0f;
        for (int u = 0; u < n; ++u)
        {
            const float spread = n == 1 ? 0.0f : -1.0f + 2.0f * (float) u / (float) (n - 1);
            const bool centre = n == 1 || std::abs (spread) < 1.0f / (float) (n - 1) + 1.0e-4f;
            weights[u] = n == 1 ? 1.0f : (centre ? 1.0f - 0.7f * blend : 0.3f + 0.7f * blend);
            power += weights[u] * weights[u];

            const double detSemis = spread * detune;     // up to +/-1 semitone
            s.inc[u] = juce::jmin (0.49, freq * std::pow (2.0, detSemis / 12.0) / sampleRate);

            float l, r;
            panGains (pan + spread * width, l, r);
            s.gainL[u] = l;
            s.gainR[u] = r;
        }

        const float norm = level / std::sqrt (juce::jmax (power, 1.0e-6f));
        for (int u = 0; u < n; ++u)
        {
            s.gainL[u] *= weights[u] * norm;
            s.gainR[u] *= weights[u] * norm;
        }

        // Pick a band-limited level that matches the highest pitch being played.
        double maxInc = freq * std::pow (2.0, detune / 12.0) / sampleRate;
        if (set.warp == (int) Warp::sync)        maxInc *= 1.0 + 7.0 * s.warpAmt;
        else if (set.warp == (int) Warp::mirror) maxInc *= 1.0 + s.warpAmt;
        s.level = Wavetable::levelForIncrement (maxInc);
    }

    // ---- Sub & noise --------------------------------------------------------------
    if (p.subOn)
    {
        subInc = juce::jmin (0.49, midiToHz (basePitch + p.subOctave * 12.0f) / sampleRate);
        const float lv = modded (ModDest::subLevel, p.subLevel, p);
        panGains (modded (ModDest::subPan, p.subPan, p), subGainL, subGainR);
        subGainL *= lv;
        subGainR *= lv;
    }

    if (p.noiseOn)
    {
        const float lv = modded (ModDest::noiseLevel, p.noiseLevel, p);
        panGains (modded (ModDest::noisePan, p.noisePan, p), noiseGainL, noiseGainR);
        noiseGainL *= lv;
        noiseGainR *= lv;
    }

    // ---- Filter ---------------------------------------------------------------------
    if (p.filterOn)
    {
        float cutoff = modded (ModDest::filterCutoff, p.cutoff, p);
        cutoff *= std::pow (2.0f, (currentPitch - 60.0f) / 12.0f * modded (ModDest::filterKeytrack, p.keytrack, p));
        filter.setup (p.filterType, cutoff,
                      modded (ModDest::filterReso, p.reso, p),
                      modded (ModDest::filterDrive, p.drive, p));
        filterMix = modded (ModDest::filterMix, p.filterMix, p);
    }

    ampGain = 1.0f - p.velSens + p.velSens * velocity;
}

float Voice::renderOsc (int index, const EngineParams& p, float other, float& outL, float& outR) noexcept
{
    auto& s = osc[index];
    const auto& wt = bank->getTable (p.osc[index].table);
    const auto warp = (Warp) p.osc[index].warp;
    const float a = s.warpAmt;

    float l = 0.0f, r = 0.0f, mono = 0.0f;

    for (int u = 0; u < s.voices; ++u)
    {
        const double ph = s.phase[u];
        double wp = ph;

        switch (warp)
        {
            case Warp::sync:      wp = ph * (1.0 + 7.0 * a); wp -= std::floor (wp); break;
            case Warp::bendPlus:  wp = std::pow (ph, 1.0 / (1.0 + 4.0 * a)); break;
            case Warp::bendMinus: wp = std::pow (ph, 1.0 + 4.0 * a); break;
            case Warp::pwm:       { const double w = 1.0 - 0.95 * a; wp = ph < w ? ph / w : 0.0; break; }
            case Warp::asym:      { const double m = 0.5 + 0.45 * a; wp = ph < m ? 0.5 * ph / m : 0.5 + 0.5 * (ph - m) / (1.0 - m); break; }
            case Warp::quantize:  { const double steps = std::max (2.0, std::round (256.0 * std::pow (1.0 / 128.0, (double) a))); wp = std::floor (ph * steps) / steps; break; }
            case Warp::fm:        wp = ph + a * 0.75 * other; wp -= std::floor (wp); break;
            case Warp::off: case Warp::mirror: case Warp::am: case Warp::rm: break;
        }

        float v = wt.read (s.level, s.framePos, wp);

        switch (warp)
        {
            case Warp::mirror:
            {
                const double mp = ph < 0.5 ? ph * 2.0 : (1.0 - ph) * 2.0;
                v += a * (wt.read (s.level, s.framePos, juce::jmin (mp, 0.999999)) - v);
                break;
            }
            case Warp::am: v *= 1.0f - a + a * (0.5f + 0.5f * other); break;
            case Warp::rm: v *= 1.0f - a + a * other; break;
            default: break;
        }

        l += v * s.gainL[u];
        r += v * s.gainR[u];
        mono += v;

        double next = ph + s.inc[u];
        if (next >= 1.0) next -= 1.0;
        s.phase[u] = next;
    }

    outL = l;
    outR = r;
    s.lastOut = mono / (float) s.voices;
    return s.lastOut;
}

float Voice::noiseSample (int type) noexcept
{
    rngState ^= rngState << 13;
    rngState ^= rngState >> 17;
    rngState ^= rngState << 5;
    const float white = (float) rngState * (2.0f / 4294967295.0f) - 1.0f;

    switch ((Params::NoiseType) type)
    {
        case Params::NoiseType::white: return white * 0.5f;

        case Params::NoiseType::pink:
        {
            pink[0] = 0.99886f * pink[0] + white * 0.0555179f;
            pink[1] = 0.99332f * pink[1] + white * 0.0750759f;
            pink[2] = 0.96900f * pink[2] + white * 0.1538520f;
            pink[3] = 0.86650f * pink[3] + white * 0.3104856f;
            pink[4] = 0.55000f * pink[4] + white * 0.5329522f;
            pink[5] = -0.7616f * pink[5] - white * 0.0168980f;
            const float out = pink[0] + pink[1] + pink[2] + pink[3] + pink[4] + pink[5] + pink[6] + white * 0.5362f;
            pink[6] = white * 0.115926f;
            return out * 0.12f;
        }

        case Params::NoiseType::brown:
            brown = (brown + 0.02f * white) / 1.02f;
            return brown * 3.0f;

        case Params::NoiseType::digital:
        {
            // Pitched stepped noise: a new 4-bit value 16 times per note cycle.
            digitalCounter += midiToHz (currentPitch) * 16.0 / sampleRate;
            if (digitalCounter >= 1.0)
            {
                digitalCounter -= std::floor (digitalCounter);
                digitalHold = std::round (white * 7.0f) / 7.0f;
            }
            return digitalHold * 0.5f;
        }

        case Params::NoiseType::crackle:
            if (std::abs (white) > 0.997f)
                digitalHold = white;
            else
                digitalHold *= 0.6f;
            return digitalHold;
    }
    return 0.0f;
}

void Voice::render (float* left, float* right, int numSamples, const EngineParams& p, const GlobalModState& g) noexcept
{
    if (! isActive())
        return;

    for (int i = 0; i < numSamples; ++i)
    {
        if (samplesUntilControl <= 0)
        {
            updateControl (p, g, controlBlock);
            samplesUntilControl = controlBlock;
        }
        --samplesUntilControl;

        const float amp = ampEnv.process (envSet[0]) * ampGain;
        for (int e = 0; e < Params::numEnvelopes - 1; ++e)
            modEnv[e].process (envSet[e + 1]);

        // Osc B runs first so Osc A can use it for FM/AM/RM; B uses A's previous sample.
        float bL = 0.0f, bR = 0.0f, aL = 0.0f, aR = 0.0f;
        const float bMono = oscOn[1] > 0.0f ? renderOsc (1, p, osc[0].lastOut, bL, bR) : 0.0f;
        if (oscOn[0] > 0.0f)
            renderOsc (0, p, bMono, aL, aR);

        float subL = 0.0f, subR = 0.0f;
        if (p.subOn)
        {
            const double t = subPhase;
            float v = 0.0f;
            switch ((Params::SubShape) p.subShape)
            {
                case Params::SubShape::sine:     v = std::sin ((float) t * juce::MathConstants<float>::twoPi); break;
                case Params::SubShape::triangle: v = (float) (t < 0.5 ? 4.0 * t - 1.0 : 3.0 - 4.0 * t); break;
                case Params::SubShape::saw:      v = (float) (2.0 * t - 1.0) - polyBlep (t, subInc); break;
                case Params::SubShape::square:
                {
                    double t2 = t + 0.5; if (t2 >= 1.0) t2 -= 1.0;
                    v = (t < 0.5 ? 1.0f : -1.0f) + polyBlep (t, subInc) - polyBlep (t2, subInc);
                    v *= 0.8f;
                    break;
                }
            }
            subPhase += subInc;
            if (subPhase >= 1.0) subPhase -= 1.0;
            subL = v * subGainL;
            subR = v * subGainR;
        }

        float noiseL = 0.0f, noiseR = 0.0f;
        if (p.noiseOn)
        {
            const float n = noiseSample (p.noiseType);
            noiseL = n * noiseGainL;
            noiseR = n * noiseGainR;
        }

        float outL, outR;
        if (p.filterOn)
        {
            const float fl = (p.routeA ? aL : 0.0f) + (p.routeB ? bL : 0.0f) + (p.routeSub ? subL : 0.0f) + (p.routeNoise ? noiseL : 0.0f);
            const float fr = (p.routeA ? aR : 0.0f) + (p.routeB ? bR : 0.0f) + (p.routeSub ? subR : 0.0f) + (p.routeNoise ? noiseR : 0.0f);
            const float dl = (aL + bL + subL + noiseL) - fl;
            const float dr = (aR + bR + subR + noiseR) - fr;
            outL = dl + fl + filterMix * (filter.process (0, fl) - fl);
            outR = dr + fr + filterMix * (filter.process (1, fr) - fr);
        }
        else
        {
            outL = aL + bL + subL + noiseL;
            outR = aR + bR + subR + noiseR;
        }

        left[i]  += outL * amp;
        right[i] += outR * amp;

        if (! ampEnv.isActive())
            break;
    }
}
