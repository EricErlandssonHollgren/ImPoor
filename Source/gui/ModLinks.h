#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "Parameters.h"

// Drag-and-drop modulation. A "link" is simply a filled-in slot of the modulation
// matrix, so everything made by dragging also shows up (and can be edited) on the MATRIX page.
namespace ModLinks
{
    struct Link
    {
        int slot = -1;
        int source = 0;
        float amount = 0.0f;
        bool operator== (const Link& o) const { return slot == o.slot && source == o.source && amount == o.amount; }
    };

    // Cached pointers to the matrix parameters.
    class Matrix
    {
    public:
        explicit Matrix (juce::AudioProcessorValueTreeState& state);

        std::vector<Link> linksTo (Params::ModDest dest) const;

        // Links `source` to `dest` in a free slot (or returns the slot that already does). -1 if all slots are used.
        int add (int source, Params::ModDest dest, float amount);
        void setAmount (int slot, float amount);
        void remove (int slot);

        void beginAmountGesture (int slot)  { amt[slot]->beginChangeGesture(); }
        void endAmountGesture (int slot)    { amt[slot]->endChangeGesture(); }

    private:
        static void set (juce::RangedAudioParameter* p, float value);
        juce::RangedAudioParameter* src[Params::numModSlots] {};
        juce::RangedAudioParameter* dst[Params::numModSlots] {};
        juce::RangedAudioParameter* amt[Params::numModSlots] {};
    };

    juce::Colour colourFor (int source);
    juce::String nameOf (int source);

    // Starts dragging a modulation source from a component (an LFO tab, a macro handle...).
    void startDrag (juce::Component& from, int source);

    // The source carried by a drag, or 0 if the drag isn't a modulation source.
    int sourceFromDrag (const juce::var& description);
}

// Small four-way arrow handle that drags a modulation source.
class ModHandle : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit ModHandle (int source);
    void paint (juce::Graphics&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override  { dragging = false; }

private:
    int source;
    bool dragging = false;
};

// Tab button (LFO 1, ENV 2...) that also drags its modulation source.
class ModSourceTab : public juce::TextButton
{
public:
    ModSourceTab (const juce::String& text, int source);
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;

private:
    int source;
    bool dragging = false;
};
