#include "ImPoorLookAndFeel.h"

using namespace Colours_;

ImPoorLookAndFeel::ImPoorLookAndFeel()
{
    setColour (juce::ResizableWindow::backgroundColourId, background);
    setColour (juce::Label::textColourId, text);
    setColour (juce::ComboBox::backgroundColourId, knobBody);
    setColour (juce::ComboBox::textColourId, text);
    setColour (juce::ComboBox::outlineColourId, panelEdge);
    setColour (juce::ComboBox::arrowColourId, accent);
    setColour (juce::PopupMenu::backgroundColourId, panel);
    setColour (juce::PopupMenu::textColourId, text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, accent.withAlpha (0.25f));
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
    setColour (juce::PopupMenu::headerTextColourId, accent);
    setColour (juce::TextButton::buttonColourId, knobBody);
    setColour (juce::TextButton::buttonOnColourId, accent.withAlpha (0.3f));
    setColour (juce::TextButton::textColourOffId, text);
    setColour (juce::TextButton::textColourOnId, juce::Colours::white);
    setColour (juce::Slider::textBoxTextColourId, text);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::BubbleComponent::backgroundColourId, header);
    setColour (juce::BubbleComponent::outlineColourId, accent);
    setColour (juce::TooltipWindow::backgroundColourId, header);
    setColour (juce::TooltipWindow::textColourId, text);
    setColour (juce::AlertWindow::backgroundColourId, panel);
    setColour (juce::AlertWindow::textColourId, text);
    setColour (juce::TextEditor::backgroundColourId, knobBody);
    setColour (juce::TextEditor::textColourId, text);
    setColour (juce::TextEditor::outlineColourId, panelEdge);
    setColour (juce::TextEditor::focusedOutlineColourId, accent);
}

juce::Font ImPoorLookAndFeel::font (float height, bool bold)
{
    return juce::Font (juce::FontOptions (height, bold ? juce::Font::bold : juce::Font::plain));
}

juce::Font ImPoorLookAndFeel::getComboBoxFont (juce::ComboBox&)         { return font (12.5f); }
juce::Font ImPoorLookAndFeel::getLabelFont (juce::Label& l)             { return font (juce::jmin (13.0f, (float) l.getHeight() * 0.85f)); }
juce::Font ImPoorLookAndFeel::getPopupMenuFont()                        { return font (13.0f); }
juce::Font ImPoorLookAndFeel::getTextButtonFont (juce::TextButton&, int h) { return font (juce::jmin (13.0f, (float) h * 0.6f), true); }

void ImPoorLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
                                          float startAngle, float endAngle, juce::Slider& slider)
{
    const auto bounds = juce::Rectangle<int> (x, y, width, height).toFloat().reduced (3.0f);
    const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto centre = bounds.getCentre();
    const float trackWidth = juce::jmax (2.5f, radius * 0.14f);
    const float arcRadius = radius - trackWidth * 0.5f;
    const float angle = startAngle + sliderPos * (endAngle - startAngle);

    const auto colour = slider.findColour (juce::Slider::rotarySliderFillColourId);

    // Background track
    juce::Path trackPath;
    trackPath.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f, startAngle, endAngle, true);
    g.setColour (Colours_::track);
    g.strokePath (trackPath, juce::PathStrokeType (trackWidth, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // Value arc (bipolar sliders start from the centre)
    const bool bipolar = slider.getMinimum() < 0.0 && slider.getMaximum() > 0.0;
    const float fromAngle = bipolar ? (startAngle + endAngle) * 0.5f : startAngle;
    if (slider.isEnabled() && std::abs (angle - fromAngle) > 0.001f)
    {
        juce::Path value;
        value.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f,
                             juce::jmin (fromAngle, angle), juce::jmax (fromAngle, angle), true);
        g.setColour (colour);
        g.strokePath (value, juce::PathStrokeType (trackWidth, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // Knob body
    const float bodyRadius = arcRadius - trackWidth * 1.1f;
    g.setGradientFill (juce::ColourGradient (Colours_::knobBody.brighter (0.25f), centre.x, centre.y - bodyRadius,
                                             Colours_::knobBody.darker (0.4f), centre.x, centre.y + bodyRadius, false));
    g.fillEllipse (centre.x - bodyRadius, centre.y - bodyRadius, bodyRadius * 2.0f, bodyRadius * 2.0f);
    g.setColour (Colours_::panelEdge);
    g.drawEllipse (centre.x - bodyRadius, centre.y - bodyRadius, bodyRadius * 2.0f, bodyRadius * 2.0f, 1.0f);

    // Pointer
    juce::Path pointer;
    const float pointerLength = bodyRadius * 0.75f;
    pointer.addRoundedRectangle (-1.25f, -bodyRadius + 2.0f, 2.5f, pointerLength, 1.0f);
    g.setColour (slider.isEnabled() ? Colours_::text : Colours_::textDim);
    g.fillPath (pointer, juce::AffineTransform::rotation (angle).translated (centre));
}

void ImPoorLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
                                          float, float, juce::Slider::SliderStyle style, juce::Slider& slider)
{
    if (style != juce::Slider::LinearHorizontal)
    {
        LookAndFeel_V4::drawLinearSlider (g, x, y, width, height, sliderPos, 0, 0, style, slider);
        return;
    }

    const auto r = juce::Rectangle<int> (x, y, width, height).toFloat();
    const float h = juce::jmin (8.0f, r.getHeight() * 0.5f);
    const auto trackRect = r.withSizeKeepingCentre (r.getWidth(), h);

    g.setColour (Colours_::track);
    g.fillRoundedRectangle (trackRect, h * 0.5f);

    const bool bipolar = slider.getMinimum() < 0.0 && slider.getMaximum() > 0.0;
    const float from = bipolar ? trackRect.getCentreX() : trackRect.getX();
    const float to = sliderPos;
    g.setColour (slider.findColour (juce::Slider::trackColourId));
    g.fillRoundedRectangle (juce::Rectangle<float> (juce::jmin (from, to), trackRect.getY(), std::abs (to - from), h), h * 0.5f);

    g.setColour (Colours_::text);
    g.fillEllipse (juce::Rectangle<float> (h * 1.6f, h * 1.6f).withCentre ({ sliderPos, trackRect.getCentreY() }));
}

void ImPoorLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool highlighted, bool)
{
    const auto r = b.getLocalBounds().toFloat();
    const float led = juce::jmin (r.getHeight() - 4.0f, 14.0f);
    const auto ledRect = juce::Rectangle<float> (r.getX() + 2.0f, r.getCentreY() - led * 0.5f, led, led);
    const auto colour = b.findColour (juce::ToggleButton::tickColourId);

    g.setColour (Colours_::knobBody);
    g.fillRoundedRectangle (ledRect, 3.0f);
    if (b.getToggleState())
    {
        g.setColour (colour);
        g.fillRoundedRectangle (ledRect.reduced (3.0f), 2.0f);
    }
    g.setColour (highlighted ? colour : Colours_::panelEdge);
    g.drawRoundedRectangle (ledRect, 3.0f, 1.0f);

    if (b.getButtonText().isNotEmpty())
    {
        g.setColour (b.getToggleState() ? Colours_::text : Colours_::textDim);
        g.setFont (font (12.0f, true));
        g.drawFittedText (b.getButtonText(), r.withTrimmedLeft (led + 7.0f).toNearestInt(), juce::Justification::centredLeft, 1);
    }
}

void ImPoorLookAndFeel::drawComboBox (juce::Graphics& g, int width, int height, bool, int, int, int, int, juce::ComboBox& box)
{
    const auto r = juce::Rectangle<float> (0.0f, 0.0f, (float) width, (float) height);
    g.setColour (Colours_::knobBody);
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (box.hasKeyboardFocus (false) ? Colours_::accent : Colours_::panelEdge);
    g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, 1.0f);

    juce::Path arrow;
    const float ax = (float) width - 12.0f, ay = (float) height * 0.5f;
    arrow.addTriangle (ax - 4.0f, ay - 2.0f, ax + 4.0f, ay - 2.0f, ax, ay + 3.0f);
    g.setColour (box.findColour (juce::ComboBox::arrowColourId));
    g.fillPath (arrow);
}

void ImPoorLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool highlighted, bool down)
{
    const auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    auto base = b.getToggleState() ? Colours_::accent.withAlpha (0.28f) : Colours_::knobBody;
    if (highlighted) base = base.brighter (0.15f);
    if (down) base = base.brighter (0.3f);
    g.setColour (base);
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (b.getToggleState() ? Colours_::accent : Colours_::panelEdge);
    g.drawRoundedRectangle (r, 4.0f, 1.0f);
}
