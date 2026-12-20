#pragma once

#include "PluginProcessor.h"
#include "gui/Panels.h"

class ImPoorEditor : public juce::AudioProcessorEditor,
                     public juce::DragAndDropContainer,    // drag LFOs/envelopes/macros onto knobs
                     private juce::ChangeListener,
                     private juce::Timer
{
public:
    explicit ImPoorEditor (ImPoorProcessor&);
    ~ImPoorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void showPage (int index);

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void timerCallback() override;
    void showPresetMenu();
    void savePresetDialog();

    ImPoorProcessor& processor;
    ImPoorLookAndFeel lookAndFeel;
    juce::TooltipWindow tooltips { this, 600 };

    juce::TextButton pageButtons[3] { juce::TextButton ("OSC"), juce::TextButton ("MATRIX"), juce::TextButton ("FX") };
    juce::TextButton prevPreset { "<" }, nextPreset { ">" }, presetName, savePreset { "SAVE" };
    juce::Label voicesLabel;
    Knob master;

    OscPage oscPage;
    MatrixPage matrixPage;
    FxPage fxPage;
    juce::MidiKeyboardComponent keyboard;

    float meterLevel = 0.0f;
    juce::Rectangle<int> meterArea;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ImPoorEditor)
};
