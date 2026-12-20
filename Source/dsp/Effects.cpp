#include "Effects.h"

// ---- Biquad ---------------------------------------------------------------------
void Biquad::set (double nb0, double nb1, double nb2, double na0, double na1, double na2)
{
    b0 = (float) (nb0 / na0); b1 = (float) (nb1 / na0); b2 = (float) (nb2 / na0);
    a1 = (float) (na1 / na0); a2 = (float) (na2 / na0);
}

void Biquad::setLowShelf (double sr, double f, double gainDb)
{
    const double A = std::pow (10.0, gainDb / 40.0);
    const double w0 = juce::MathConstants<double>::twoPi * f / sr;
    const double cw = std::cos (w0), alpha = std::sin (w0) / 2.0 * std::sqrt (2.0);
    const double s = 2.0 * std::sqrt (A) * alpha;
    set (A * ((A + 1) - (A - 1) * cw + s), 2 * A * ((A - 1) - (A + 1) * cw), A * ((A + 1) - (A - 1) * cw - s),
         (A + 1) + (A - 1) * cw + s, -2 * ((A - 1) + (A + 1) * cw), (A + 1) + (A - 1) * cw - s);
}

void Biquad::setHighShelf (double sr, double f, double gainDb)
{
    const double A = std::pow (10.0, gainDb / 40.0);
    const double w0 = juce::MathConstants<double>::twoPi * f / sr;
    const double cw = std::cos (w0), alpha = std::sin (w0) / 2.0 * std::sqrt (2.0);
    const double s = 2.0 * std::sqrt (A) * alpha;
    set (A * ((A + 1) + (A - 1) * cw + s), -2 * A * ((A - 1) + (A + 1) * cw), A * ((A + 1) + (A - 1) * cw - s),
         (A + 1) - (A - 1) * cw + s, 2 * ((A - 1) - (A + 1) * cw), (A + 1) - (A - 1) * cw - s);
}

void Biquad::setPeak (double sr, double f, double q, double gainDb)
{
    const double A = std::pow (10.0, gainDb / 40.0);
    const double w0 = juce::MathConstants<double>::twoPi * f / sr;
    const double alpha = std::sin (w0) / (2.0 * q);
    const double cw = std::cos (w0);
    set (1 + alpha * A, -2 * cw, 1 - alpha * A, 1 + alpha / A, -2 * cw, 1 - alpha / A);
}

// ---- Effects ----------------------------------------------------------------------
void Effects::prepare (double sr, int maxBlockSize)
{
    sampleRate = sr;
    const juce::dsp::ProcessSpec spec { sr, (juce::uint32) juce::jmax (1, maxBlockSize), 2 };

    phaser.prepare (spec);
    chorus.prepare (spec);
    compressor.prepare (spec);
    reverb.prepare (spec);

    for (auto& b : flangerBuffer) b.assign ((size_t) (sr * 0.03) + 4, 0.0f);
    for (auto& b : delayBuffer)   b.assign ((size_t) (sr * 4.1) + 4, 0.0f);

    reset();
}

void Effects::reset()
{
    phaser.reset(); chorus.reset(); compressor.reset(); reverb.reset();
    for (auto& b : flangerBuffer) std::fill (b.begin(), b.end(), 0.0f);
    for (auto& b : delayBuffer)   std::fill (b.begin(), b.end(), 0.0f);
    flangerPos = delayPos = 0;
    flangerPhase = 0.0;
    delayLp[0] = delayLp[1] = 0.0f;
    holdSample[0] = holdSample[1] = 0.0f;
    holdCounter = 0;
    smoothedDelaySamples = 0.0f;
    eqLow.reset(); eqMid.reset(); eqHigh.reset();
}

void Effects::process (juce::AudioBuffer<float>& buffer, const FxParams& p)
{
    if (buffer.getNumChannels() < 2)
        return;

    juce::dsp::AudioBlock<float> block (buffer);
    juce::dsp::ProcessContextReplacing<float> ctx (block);

    if (p.distOn)    processDistortion (buffer, p);
    if (p.flangerOn) processFlanger (buffer, p);

    if (p.phaserOn)
    {
        phaser.setRate (p.phaserRate);
        phaser.setDepth (p.phaserDepth);
        phaser.setCentreFrequency (p.phaserFreq);
        phaser.setFeedback (p.phaserFb);
        phaser.setMix (p.phaserMix);
        phaser.process (ctx);
    }

    if (p.chorusOn)
    {
        chorus.setRate (p.chorusRate);
        chorus.setDepth (p.chorusDepth);
        chorus.setCentreDelay (p.chorusDelay);
        chorus.setFeedback (p.chorusFb);
        chorus.setMix (p.chorusMix);
        chorus.process (ctx);
    }

    if (p.delayOn) processDelay (buffer, p);

    if (p.compOn)
    {
        compressor.setThreshold (p.compThreshold);
        compressor.setRatio (p.compRatio);
        compressor.setAttack (p.compAttack);
        compressor.setRelease (p.compRelease);
        compressor.process (ctx);
        buffer.applyGain (juce::Decibels::decibelsToGain (p.compGain));
    }

    if (p.eqOn) processEq (buffer, p);

    if (p.reverbOn)
    {
        juce::Reverb::Parameters rp;
        rp.roomSize   = p.reverbSize;
        rp.damping    = p.reverbDamp;
        rp.width      = p.reverbWidth;
        rp.wetLevel   = p.reverbMix;
        rp.dryLevel   = 1.0f - p.reverbMix * 0.5f;
        rp.freezeMode = 0.0f;
        reverb.setParameters (rp);
        reverb.process (ctx);
    }
}

void Effects::processDistortion (juce::AudioBuffer<float>& buffer, const FxParams& p)
{
    const float drive = p.distDrive;
    const float gain = 1.0f + drive * 30.0f;
    const float comp = 1.0f / (1.0f + drive * 1.5f);
    const auto type = (Params::DistType) p.distType;
    const float bits = 16.0f - 14.0f * drive;
    const float steps = std::pow (2.0f, bits);
    const int holdLength = 1 + (int) (drive * drive * 40.0f);

    for (int i = 0; i < buffer.getNumSamples(); ++i)
    {
        const bool takeSample = holdCounter <= 0;
        if (takeSample) holdCounter = holdLength;
        --holdCounter;

        for (int ch = 0; ch < 2; ++ch)
        {
            float* d = buffer.getWritePointer (ch);
            const float x = d[i];
            float y = x;

            switch (type)
            {
                case Params::DistType::tube:
                {
                    const float bias = 0.3f * drive;
                    y = (std::tanh (gain * x + bias) - std::tanh (bias)) * comp;
                    break;
                }
                case Params::DistType::softClip: y = std::tanh (gain * x) * comp; break;
                case Params::DistType::hardClip: y = juce::jlimit (-1.0f, 1.0f, gain * x) * comp; break;
                case Params::DistType::fold:     y = std::sin (gain * x * juce::MathConstants<float>::halfPi) * 0.8f; break;
                case Params::DistType::bitcrush: y = std::round (x * steps) / steps; break;
                case Params::DistType::downsample:
                    if (takeSample) holdSample[ch] = x;
                    y = holdSample[ch];
                    break;
            }

            d[i] = x + p.distMix * (y - x);
        }
    }
}

void Effects::processFlanger (juce::AudioBuffer<float>& buffer, const FxParams& p)
{
    const int size = (int) flangerBuffer[0].size();
    const double inc = p.flangerRate / sampleRate;
    const float minDelay = 0.0005f * (float) sampleRate;
    const float sweep = (0.0005f + 0.0045f * p.flangerDepth) * (float) sampleRate;

    for (int i = 0; i < buffer.getNumSamples(); ++i)
    {
        for (int ch = 0; ch < 2; ++ch)
        {
            float* d = buffer.getWritePointer (ch);
            const double lfo = 0.5 + 0.5 * std::sin (juce::MathConstants<double>::twoPi * (flangerPhase + ch * 0.25));
            const float delay = minDelay + sweep * (float) lfo;

            float pos = (float) flangerPos - delay;
            while (pos < 0.0f) pos += (float) size;
            const int i0 = (int) pos % size;
            const int i1 = (i0 + 1) % size;
            const float f = pos - std::floor (pos);
            const float delayed = flangerBuffer[ch][(size_t) i0] + f * (flangerBuffer[ch][(size_t) i1] - flangerBuffer[ch][(size_t) i0]);

            const float x = d[i];
            flangerBuffer[ch][(size_t) flangerPos] = std::tanh (x + p.flangerFb * delayed);
            d[i] = x * (1.0f - 0.5f * p.flangerMix) + delayed * 0.5f * p.flangerMix;
        }

        flangerPos = (flangerPos + 1) % size;
        flangerPhase += inc;
        if (flangerPhase >= 1.0) flangerPhase -= 1.0;
    }
}

void Effects::processDelay (juce::AudioBuffer<float>& buffer, const FxParams& p)
{
    const int size = (int) delayBuffer[0].size();
    const double ms = p.delaySync ? 60000.0 / juce::jmax (20.0, p.bpm) * Params::syncDivisionBeats (p.delayDiv)
                                  : (double) p.delayTimeMs;
    const float target = juce::jlimit (1.0f, (float) size - 2.0f, (float) (ms * 0.001 * sampleRate));
    if (smoothedDelaySamples <= 0.0f)
        smoothedDelaySamples = target;

    const float lpCoef = std::exp (-juce::MathConstants<float>::twoPi * p.delayTone / (float) sampleRate);
    float* l = buffer.getWritePointer (0);
    float* r = buffer.getWritePointer (1);

    for (int i = 0; i < buffer.getNumSamples(); ++i)
    {
        smoothedDelaySamples += 0.0005f * (target - smoothedDelaySamples);

        float pos = (float) delayPos - smoothedDelaySamples;
        while (pos < 0.0f) pos += (float) size;
        const int i0 = (int) pos % size;
        const int i1 = (i0 + 1) % size;
        const float f = pos - std::floor (pos);

        float wet[2];
        for (int ch = 0; ch < 2; ++ch)
        {
            const auto& b = delayBuffer[ch];
            wet[ch] = b[(size_t) i0] + f * (b[(size_t) i1] - b[(size_t) i0]);
            delayLp[ch] = wet[ch] + lpCoef * (delayLp[ch] - wet[ch]);
            wet[ch] = delayLp[ch];
        }

        const float inL = l[i], inR = r[i];
        if (p.delayPingPong)
        {
            delayBuffer[0][(size_t) delayPos] = 0.5f * (inL + inR) + p.delayFb * wet[1];
            delayBuffer[1][(size_t) delayPos] = p.delayFb * wet[0];
        }
        else
        {
            delayBuffer[0][(size_t) delayPos] = inL + p.delayFb * wet[0];
            delayBuffer[1][(size_t) delayPos] = inR + p.delayFb * wet[1];
        }

        l[i] = inL + p.delayMix * wet[0];
        r[i] = inR + p.delayMix * wet[1];
        delayPos = (delayPos + 1) % size;
    }
}

void Effects::processEq (juce::AudioBuffer<float>& buffer, const FxParams& p)
{
    const float now[7] { p.eqLowGain, p.eqLowFreq, p.eqMidGain, p.eqMidFreq, p.eqMidQ, p.eqHighGain, p.eqHighFreq };
    if (! std::equal (std::begin (now), std::end (now), std::begin (lastEq)))
    {
        eqLow.setLowShelf (sampleRate, p.eqLowFreq, p.eqLowGain);
        eqMid.setPeak (sampleRate, p.eqMidFreq, p.eqMidQ, p.eqMidGain);
        eqHigh.setHighShelf (sampleRate, juce::jmin ((double) p.eqHighFreq, sampleRate * 0.45), p.eqHighGain);
        std::copy (std::begin (now), std::end (now), std::begin (lastEq));
    }

    for (int ch = 0; ch < 2; ++ch)
    {
        float* d = buffer.getWritePointer (ch);
        for (int i = 0; i < buffer.getNumSamples(); ++i)
            d[i] = eqHigh.process (ch, eqMid.process (ch, eqLow.process (ch, d[i])));
    }
}
