#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include "Voice.h"

// Voice allocation, MIDI handling, glide and mono/legato behaviour.
class SynthEngine
{
public:
    void prepare (double sampleRate, const WavetableBank* bank);
    // Renders samples [start, start + num) and handles the MIDI events that fall in that range.
    void process (juce::AudioBuffer<float>& buffer, const juce::MidiBuffer& midi, int start, int num, const EngineParams& params);

    // Modulation source values for global destinations (effects, master): taken from the
    // most recently played voice that is still sounding. Returns false if no voice is sounding.
    bool getGlobalSources (float* out, const EngineParams& params) noexcept;
    void allNotesOff();

    int getNumActiveVoices() const noexcept;

private:
    void handleMidi (const juce::MidiMessage& m, const EngineParams& p);
    void noteOn (int note, float velocity, const EngineParams& p);
    void noteOff (int note, const EngineParams& p);
    void renderVoices (juce::AudioBuffer<float>& buffer, int start, int num, const EngineParams& p);
    Voice* findVoiceToUse (int note, const EngineParams& p);

    double sampleRate = 44100.0;
    std::array<Voice, Params::maxPolyphony> voices;
    GlobalModState global;
    std::vector<int> heldNotes;      // for mono / legato note priority
    bool sustainPedal = false;
    float lastPitch = 60.0f;
    float lastSources[(int) Params::ModSource::count] {};
};
