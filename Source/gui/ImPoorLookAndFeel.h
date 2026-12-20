#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace Colours_
{
    const juce::Colour background   { 0xff121419 };
    const juce::Colour panel        { 0xff1b1e25 };
    const juce::Colour panelEdge    { 0xff2a2e38 };
    const juce::Colour header       { 0xff23272f };
    const juce::Colour text         { 0xffd8dde6 };
    const juce::Colour textDim      { 0xff8a92a0 };
    const juce::Colour accent       { 0xff3fd1ff };   // cyan
    const juce::Colour accent2      { 0xffff8a3d };   // orange
    const juce::Colour accent3      { 0xffb48cff };   // violet (modulation)
    const juce::Colour knobBody     { 0xff2b2f38 };
    const juce::Colour track        { 0xff383d48 };
}

class ImPoorLookAndFeel : public juce::LookAndFeel_V4
{
public:
    ImPoorLookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height, float sliderPos,
                           float rotaryStartAngle, float rotaryEndAngle, juce::Slider&) override;

    void drawLinearSlider (juce::Graphics&, int x, int y, int width, int height, float sliderPos,
                           float minSliderPos, float maxSliderPos, juce::Slider::SliderStyle, juce::Slider&) override;

    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;

    void drawComboBox (juce::Graphics&, int width, int height, bool isButtonDown, int buttonX, int buttonY,
                       int buttonW, int buttonH, juce::ComboBox&) override;

    juce::Font getComboBoxFont (juce::ComboBox&) override;
    juce::Font getLabelFont (juce::Label&) override;
    juce::Font getPopupMenuFont() override;
    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;

    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour& backgroundColour,
                               bool highlighted, bool down) override;

    static juce::Font font (float height, bool bold = false);
};
