#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Parameters.h"

// One factory preset: a name, a category and the parameters that differ from
// the defaults (plain values; choices are given as indices).
struct FactoryPreset
{
    juce::String name;
    juce::String category;
    std::vector<std::pair<juce::String, float>> values;
};

const std::vector<FactoryPreset>& getFactoryPresets();

class PresetManager : public juce::ChangeBroadcaster
{
public:
    explicit PresetManager (juce::AudioProcessorValueTreeState& state);

    int getNumFactoryPresets() const;
    juce::String getFactoryPresetName (int index) const;
    int getCurrentFactoryIndex() const noexcept         { return currentFactory; }

    void loadFactoryPreset (int index);
    void loadUserPreset (const juce::File& file);
    bool saveUserPreset (const juce::String& name);

    static juce::File getUserPresetFolder();
    juce::Array<juce::File> getUserPresets() const;

    // Steps through factory presets followed by user presets.
    void step (int delta);

    juce::String getCurrentPresetName() const          { return currentName; }
    void setCurrentPresetName (const juce::String& n)  { currentName = n; currentFactory = -1; sendChangeMessage(); }

private:
    void resetToDefaults();

    juce::AudioProcessorValueTreeState& apvts;
    juce::String currentName { "Init" };
    int currentFactory = 0;
    juce::File currentUserFile;
};
