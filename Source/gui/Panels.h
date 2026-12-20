#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "ImPoorLookAndFeel.h"
#include "ModLinks.h"
#include "ModulationDisplay.h"
#include "Parameters.h"
#include "dsp/Wavetables.h"

using APVTS = juce::AudioProcessorValueTreeState;

// ---- Basic controls --------------------------------------------------------------

// Rotary knob with a name underneath that turns into the value while you touch it.
// Knobs that can be modulated accept a dragged LFO, envelope or macro, and then show a
// coloured ring for the modulation depth (drag the ring to change it, right-click for options).
class Knob : public juce::Component,
             public juce::DragAndDropTarget,
             private juce::Timer
{
public:
    Knob (APVTS& state, const juce::String& paramID, const juce::String& label, juce::Colour colour = Colours_::accent);

    void resized() override;
    void mouseEnter (const juce::MouseEvent&) override  { hovering = true; updateLabel(); }
    void mouseExit (const juce::MouseEvent&) override   { hovering = false; updateLabel(); }
    void mouseDown (const juce::MouseEvent&) override;

    // Shows a drag handle that makes this knob's value a modulation source (used by the macros).
    void setModSource (int source);

    bool isInterestedInDragSource (const SourceDetails&) override;
    void itemDragEnter (const SourceDetails&) override;
    void itemDragExit (const SourceDetails&) override;
    void itemDropped (const SourceDetails&) override;

    Params::ModDest getModDest() const noexcept { return dest; }

    juce::Slider slider;

private:
    // Transparent layer over the slider that draws the modulation ring and lets you drag it.
    struct Ring : public juce::Component, public juce::SettableTooltipClient
    {
        explicit Ring (Knob& k) : owner (k) {}
        void paint (juce::Graphics&) override;
        bool hitTest (int x, int y) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;
        Knob& owner;
        float startAmount = 0.0f;
        int editingSlot = -1;
    };

    void updateLabel();
    void timerCallback() override;
    void refreshLinks();
    const ModLinks::Link* selectedLink() const;
    void showModMenu();

    APVTS& state;
    juce::Label label;
    juce::String name;
    juce::RangedAudioParameter* param = nullptr;
    bool hovering = false;
    std::unique_ptr<APVTS::SliderAttachment> attachment;

    Params::ModDest dest = Params::ModDest::none;
    std::unique_ptr<ModLinks::Matrix> matrix;
    ModulationDisplay* display = nullptr;
    std::vector<ModLinks::Link> links;
    int selectedSlot = -1;
    bool dropHighlight = false;
    float lastOffset = 0.0f;
    Ring ring { *this };
    std::unique_ptr<ModHandle> handle;
};

class Choice : public juce::ComboBox
{
public:
    Choice (APVTS& state, const juce::String& paramID);
private:
    std::unique_ptr<APVTS::ComboBoxAttachment> attachment;
};

class Toggle : public juce::ToggleButton
{
public:
    Toggle (APVTS& state, const juce::String& paramID, const juce::String& text = {}, juce::Colour colour = Colours_::accent);
private:
    std::unique_ptr<APVTS::ButtonAttachment> attachment;
};

// ---- Panels -----------------------------------------------------------------------

// A rounded box with a title bar. Optional power toggle in the title bar.
class Panel : public juce::Component
{
public:
    Panel (const juce::String& title, juce::Colour colour = Colours_::accent);

    void paint (juce::Graphics&) override;
    void setPowerToggle (APVTS& state, const juce::String& paramID);

protected:
    juce::Rectangle<int> getContentArea() const;
    juce::Rectangle<int> getHeaderArea() const;
    void layoutHeader();

    juce::String title;
    juce::Colour colour;
    std::unique_ptr<Toggle> power;
    static constexpr int headerHeight = 24;
};

// Panel that lays out choices/toggles in a row and knobs in a grid automatically.
class FlowPanel : public Panel
{
public:
    using Panel::Panel;

    Knob& addKnob (APVTS& s, const juce::String& id, const juce::String& label);
    Choice& addChoice (APVTS& s, const juce::String& id);
    Toggle& addToggle (APVTS& s, const juce::String& id, const juce::String& label);
    void setKnobSize (int w, int h) { knobW = w; knobH = h; }
    void setDisplay (std::unique_ptr<juce::Component> d) { display = std::move (d); addAndMakeVisible (*display); }

    void resized() override;

private:
    juce::OwnedArray<Knob> knobs;
    juce::OwnedArray<juce::Component> rowItems;
    std::unique_ptr<juce::Component> display;
    int knobW = 64, knobH = 66;
};

// Approximate frequency response of the voice filter.
class FilterResponseView : public juce::Component, private juce::Timer
{
public:
    explicit FilterResponseView (APVTS& state);
    void paint (juce::Graphics&) override;
private:
    void timerCallback() override;
    float magnitudeAt (float freq) const;
    std::atomic<float> *on, *type, *cutoff, *reso;
    float last[4] { -1, -1, -1, -1 };
};

// ---- Displays -------------------------------------------------------------------------

class WavetableView : public juce::Component, private juce::Timer
{
public:
    WavetableView (APVTS& state, const WavetableBank& bank, int oscIndex, juce::Colour colour);
    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;

    const WavetableBank& bank;
    std::atomic<float>* tableParam;
    std::atomic<float>* posParam;
    std::atomic<float>* warpParam;
    std::atomic<float>* warpAmtParam;
    juce::Colour colour;
    float lastTable = -1.0f, lastPos = -1.0f, lastWarp = -1.0f, lastWarpAmt = -1.0f;
};

class EnvelopeView : public juce::Component, private juce::Timer
{
public:
    EnvelopeView (APVTS& state, int envIndex, juce::Colour colour);
    void paint (juce::Graphics&) override;
private:
    void timerCallback() override;
    std::atomic<float>* values[5];
    float last[5] {};
    juce::Colour colour;
};

class LfoView : public juce::Component, private juce::Timer
{
public:
    LfoView (APVTS& state, int lfoIndex, juce::Colour colour);
    void paint (juce::Graphics&) override;
private:
    void timerCallback() override;
    std::atomic<float>* shape;
    std::atomic<float>* phase;
    float lastShape = -1.0f, lastPhase = -1.0f;
    juce::Colour colour;
};

// ---- Sections ----------------------------------------------------------------------------

class OscPanel : public Panel
{
public:
    OscPanel (APVTS& state, const WavetableBank& bank, int oscIndex);
    void resized() override;

private:
    Choice table;
    WavetableView view;
    Choice warp;
    Knob pos, warpAmt;
    juce::OwnedArray<Knob> knobs;
};

class EnvelopePanel : public Panel
{
public:
    explicit EnvelopePanel (APVTS& state);
    void resized() override;

private:
    struct Page : public juce::Component
    {
        Page (APVTS& state, int index);
        void resized() override;
        EnvelopeView view;
        juce::OwnedArray<Knob> knobs;
    };

    void show (int index);
    juce::OwnedArray<juce::TextButton> tabs;
    juce::OwnedArray<Page> pages;
};

class LfoPanel : public Panel, private juce::Timer
{
public:
    explicit LfoPanel (APVTS& state);
    void resized() override;

private:
    struct Page : public juce::Component
    {
        Page (APVTS& state, int index);
        void resized() override;
        LfoView view;
        Choice shape, mode, division;
        Toggle sync;
        Knob rate, phase, smooth;
        std::atomic<float>* syncParam;
    };

    void timerCallback() override;
    void show (int index);
    juce::OwnedArray<juce::TextButton> tabs;
    juce::OwnedArray<Page> pages;
};

class MatrixPage : public juce::Component
{
public:
    explicit MatrixPage (APVTS& state);
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Row
    {
        std::unique_ptr<juce::Label> number;
        std::unique_ptr<Choice> source, dest;
        std::unique_ptr<juce::Slider> amount;
        std::unique_ptr<APVTS::SliderAttachment> amountAttachment;
    };
    std::vector<Row> rows;
    juce::Label help;
};

class OscPage : public juce::Component
{
public:
    OscPage (APVTS& state, const WavetableBank& bank);
    void resized() override;

private:
    OscPanel oscA, oscB;
    FlowPanel sub { "SUB", Colours_::accent2 }, noise { "NOISE", Colours_::accent2 };
    FlowPanel filter { "FILTER", Colours_::accent2 };
    EnvelopePanel envelopes;
    LfoPanel lfos;
    FlowPanel voicing { "VOICING", Colours_::accent3 }, macros { "MACROS", Colours_::accent3 };
};

class FxPage : public juce::Component, private juce::Timer
{
public:
    explicit FxPage (APVTS& state);
    void resized() override;

private:
    void timerCallback() override;
    juce::OwnedArray<FlowPanel> modules;
    juce::Label sourcesLabel;
    juce::OwnedArray<ModSourceTab> sourceChips;   // the LFOs etc. live on the OSC page, so offer them here too
    Knob* delayTime = nullptr;
    Choice* delayDivision = nullptr;
    std::atomic<float>* delaySync = nullptr;
};
