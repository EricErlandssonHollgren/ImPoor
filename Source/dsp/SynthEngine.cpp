#include "SynthEngine.h"

void SynthEngine::prepare (double sr, const WavetableBank* bank)
{
    sampleRate = sr;
    for (size_t i = 0; i < voices.size(); ++i)
        voices[i].prepare (sr, bank, (int) i);
    global = {};
    lastPitch = 60.0f;
    heldNotes.clear();
    heldNotes.reserve (128);
    sustainPedal = false;
}

void SynthEngine::allNotesOff()
{
    for (auto& v : voices)
        v.kill();
    heldNotes.clear();
    sustainPedal = false;
}

int SynthEngine::getNumActiveVoices() const noexcept
{
    int n = 0;
    for (const auto& v : voices)
        n += v.isActive() ? 1 : 0;
    return n;
}

void SynthEngine::process (juce::AudioBuffer<float>& buffer, const juce::MidiBuffer& midi, int start, int num, const EngineParams& p)
{
    const int end = start + num;
    const int lastSample = buffer.getNumSamples() - 1;
    int position = start;

    for (const auto metadata : midi)
    {
        const int eventPos = juce::jlimit (0, lastSample, metadata.samplePosition);
        if (eventPos < start || eventPos >= end)
            continue;
        if (eventPos > position)
        {
            renderVoices (buffer, position, eventPos - position, p);
            position = eventPos;
        }
        handleMidi (metadata.getMessage(), p);
    }

    if (position < end)
        renderVoices (buffer, position, end - position, p);

    // Free-running LFO phases (used when an LFO is in "Free" mode).
    const double seconds = num / sampleRate;
    for (int i = 0; i < Params::numLfos; ++i)
    {
        const auto& ls = p.lfo[i];
        const double rate = ls.sync ? p.bpm / 60.0 / Params::syncDivisionBeats (ls.division) : ls.rate;
        global.freeLfoPhase[i] += rate * seconds;
        global.freeLfoPhase[i] -= std::floor (global.freeLfoPhase[i]);
    }

    buffer.applyGain (start, num, 0.5f);   // headroom; master volume is applied after the effects
}

bool SynthEngine::getGlobalSources (float* out, const EngineParams& p) noexcept
{
    const Voice* newest = nullptr;
    for (const auto& v : voices)
        if (v.isActive() && (newest == nullptr || v.getAge() > newest->getAge()))
            newest = &v;

    constexpr int n = (int) Params::ModSource::count;
    if (newest != nullptr)
        std::copy (newest->getSources(), newest->getSources() + n, lastSources);

    // Controllers and macros don't need a voice.
    lastSources[(int) Params::ModSource::modWheel] = global.modWheel;
    lastSources[(int) Params::ModSource::aftertouch] = global.aftertouch;
    for (int m = 0; m < Params::numMacros; ++m)
        lastSources[(int) Params::ModSource::macro1 + m] = p.macros[m];

    std::copy (lastSources, lastSources + n, out);
    return newest != nullptr;
}

void SynthEngine::renderVoices (juce::AudioBuffer<float>& buffer, int start, int num, const EngineParams& p)
{
    float* left = buffer.getWritePointer (0, start);
    float* right = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1, start) : nullptr;

    if (right == nullptr)
    {
        // Mono output: render to a temporary right channel and fold down.
        float scratch[512];
        for (int done = 0; done < num; done += 512)
        {
            const int n = juce::jmin (512, num - done);
            std::fill (scratch, scratch + n, 0.0f);
            for (auto& v : voices)
                v.render (left + done, scratch, n, p, global);
            for (int i = 0; i < n; ++i)
                left[done + i] = 0.5f * (left[done + i] + scratch[i]);
        }
        return;
    }

    for (auto& v : voices)
        v.render (left, right, num, p, global);
}

void SynthEngine::handleMidi (const juce::MidiMessage& m, const EngineParams& p)
{
    if (m.isNoteOn())
        noteOn (m.getNoteNumber(), m.getFloatVelocity(), p);
    else if (m.isNoteOff())
        noteOff (m.getNoteNumber(), p);
    else if (m.isPitchWheel())
        global.pitchBend = (float) (m.getPitchWheelValue() - 8192) / 8192.0f;
    else if (m.isChannelPressure())
        global.aftertouch = (float) m.getChannelPressureValue() / 127.0f;
    else if (m.isAftertouch())
        global.aftertouch = (float) m.getAfterTouchValue() / 127.0f;
    else if (m.isController())
    {
        const int cc = m.getControllerNumber();
        const int value = m.getControllerValue();

        if (cc == 1)
            global.modWheel = (float) value / 127.0f;
        else if (cc == 64)
        {
            sustainPedal = value >= 64;
            if (! sustainPedal)
                for (auto& v : voices)
                    if (v.sustained)
                        v.release();
        }
    }
    else if (m.isAllNotesOff() || m.isAllSoundOff())
    {
        for (auto& v : voices)
            v.release();
        heldNotes.clear();
    }
}

Voice* SynthEngine::findVoiceToUse (int note, const EngineParams& p)
{
    const int poly = juce::jlimit (1, Params::maxPolyphony, p.polyphony);

    // Same note already sounding: reuse it.
    for (int i = 0; i < poly; ++i)
        if (voices[(size_t) i].isActive() && voices[(size_t) i].getNote() == note)
            return &voices[(size_t) i];

    for (int i = 0; i < poly; ++i)
        if (! voices[(size_t) i].isActive())
            return &voices[(size_t) i];

    // Steal: prefer the oldest released voice, otherwise the oldest voice.
    Voice* oldest = nullptr;
    Voice* oldestReleased = nullptr;
    for (int i = 0; i < poly; ++i)
    {
        auto& v = voices[(size_t) i];
        if (oldest == nullptr || v.getAge() < oldest->getAge())
            oldest = &v;
        if (v.isReleasing() && (oldestReleased == nullptr || v.getAge() < oldestReleased->getAge()))
            oldestReleased = &v;
    }
    return oldestReleased != nullptr ? oldestReleased : oldest;
}

void SynthEngine::noteOn (int note, float velocity, const EngineParams& p)
{
    heldNotes.erase (std::remove (heldNotes.begin(), heldNotes.end(), note), heldNotes.end());
    heldNotes.push_back (note);

    const bool useGlide = p.glide > 0.0005f;

    if (p.polyphony <= 1)
    {
        // Mono: one voice; legato glides without restarting envelopes.
        auto& v = voices[0];
        const bool legatoMove = p.legato && v.isActive() && heldNotes.size() > 1;

        if (legatoMove)
            v.glideTo (note);
        else
            v.start (note, velocity, useGlide && v.isActive() ? v.getCurrentPitch() : (useGlide ? lastPitch : (float) note),
                     true, p, global);

        if (! useGlide && legatoMove)
            v.start (note, velocity, (float) note, false, p, global);

        lastPitch = (float) note;
        return;
    }

    if (auto* v = findVoiceToUse (note, p))
        v->start (note, velocity, useGlide ? lastPitch : (float) note, true, p, global);

    lastPitch = (float) note;
}

void SynthEngine::noteOff (int note, const EngineParams& p)
{
    heldNotes.erase (std::remove (heldNotes.begin(), heldNotes.end(), note), heldNotes.end());

    if (p.polyphony <= 1)
    {
        auto& v = voices[0];
        if (! v.isActive() || v.getNote() != note)
            return;

        if (! heldNotes.empty())
        {
            // Fall back to the last key still held.
            const int previous = heldNotes.back();
            if (p.glide > 0.0005f)
                v.glideTo (previous);
            else
                v.start (previous, v.getVelocity(), (float) previous, ! p.legato, p, global);
            lastPitch = (float) previous;
            return;
        }

        if (sustainPedal) v.holdBySustain();
        else              v.release();
        return;
    }

    for (auto& v : voices)
        if (v.isActive() && v.isKeyDown() && v.getNote() == note)
        {
            if (sustainPedal) v.holdBySustain();
            else              v.release();
        }
}
