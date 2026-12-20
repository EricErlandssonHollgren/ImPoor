#include "ModLinks.h"
#include "ImPoorLookAndFeel.h"

namespace ModLinks
{
namespace
{
    const juce::String dragPrefix = "impoor-mod-source:";

    void drawMoveIcon (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour colour)
    {
        const auto c = r.getCentre();
        const float s = juce::jmin (r.getWidth(), r.getHeight()) * 0.5f;
        const float head = s * 0.42f;
        juce::Path p;
        p.startNewSubPath (c.x - s + head * 0.5f, c.y); p.lineTo (c.x + s - head * 0.5f, c.y);
        p.startNewSubPath (c.x, c.y - s + head * 0.5f); p.lineTo (c.x, c.y + s - head * 0.5f);
        g.setColour (colour);
        g.strokePath (p, juce::PathStrokeType (1.4f));

        for (int i = 0; i < 4; ++i)
        {
            juce::Path arrow;
            arrow.addTriangle (0.0f, -s, -head * 0.6f, -s + head, head * 0.6f, -s + head);
            g.fillPath (arrow, juce::AffineTransform::rotation ((float) i * juce::MathConstants<float>::halfPi).translated (c));
        }
    }
}

Matrix::Matrix (juce::AudioProcessorValueTreeState& state)
{
    for (int s = 0; s < Params::numModSlots; ++s)
    {
        src[s] = state.getParameter (Params::mod (s, "src"));
        dst[s] = state.getParameter (Params::mod (s, "dst"));
        amt[s] = state.getParameter (Params::mod (s, "amt"));
        jassert (src[s] != nullptr && dst[s] != nullptr && amt[s] != nullptr);
    }
}

std::vector<Link> Matrix::linksTo (Params::ModDest dest) const
{
    std::vector<Link> links;
    if (dest == Params::ModDest::none)
        return links;

    for (int s = 0; s < Params::numModSlots; ++s)
    {
        const int d = juce::roundToInt (dst[s]->convertFrom0to1 (dst[s]->getValue()));
        const int source = juce::roundToInt (src[s]->convertFrom0to1 (src[s]->getValue()));
        if (d == (int) dest && source > 0)
            links.push_back ({ s, source, amt[s]->convertFrom0to1 (amt[s]->getValue()) });
    }
    return links;
}

void Matrix::set (juce::RangedAudioParameter* p, float value)
{
    p->beginChangeGesture();
    p->setValueNotifyingHost (p->convertTo0to1 (value));
    p->endChangeGesture();
}

int Matrix::add (int source, Params::ModDest dest, float amount)
{
    for (const auto& link : linksTo (dest))
        if (link.source == source)
            return link.slot;

    auto valueOf = [] (juce::RangedAudioParameter* p) { return juce::roundToInt (p->convertFrom0to1 (p->getValue())); };

    // Prefer a completely empty slot, then one that is only half filled in.
    int slot = -1;
    for (int pass = 0; pass < 2 && slot < 0; ++pass)
        for (int s = 0; s < Params::numModSlots && slot < 0; ++s)
        {
            const bool srcEmpty = valueOf (src[s]) == 0, dstEmpty = valueOf (dst[s]) == 0;
            if (pass == 0 ? (srcEmpty && dstEmpty) : (srcEmpty || dstEmpty))
                slot = s;
        }

    if (slot < 0)
        return -1;

    set (src[slot], (float) source);
    set (dst[slot], (float) (int) dest);
    set (amt[slot], amount);
    return slot;
}

void Matrix::setAmount (int slot, float amount)
{
    amt[slot]->setValueNotifyingHost (amt[slot]->convertTo0to1 (juce::jlimit (-1.0f, 1.0f, amount)));
}

void Matrix::remove (int slot)
{
    set (amt[slot], 0.0f);
    set (dst[slot], 0.0f);
    set (src[slot], 0.0f);
}

juce::Colour colourFor (int source)
{
    using S = Params::ModSource;
    if (source >= (int) S::lfo1 && source <= (int) S::lfo4)      return Colours_::accent3;            // violet
    if ((source >= (int) S::env2 && source <= (int) S::env4) || source == (int) S::env1)
                                                                 return juce::Colour (0xff5ee08a);    // green
    if (source >= (int) S::macro1 && source <= (int) S::macro4)  return juce::Colour (0xffff5c9d);    // pink
    return juce::Colour (0xffffd24a);                                                                 // yellow
}

juce::String nameOf (int source)
{
    return juce::isPositiveAndBelow (source, Params::modSourceNames.size()) ? Params::modSourceNames[source] : juce::String();
}

void startDrag (juce::Component& from, int source)
{
    auto* container = juce::DragAndDropContainer::findParentDragContainerFor (&from);
    if (container == nullptr || container->isDragAndDropActive())
        return;

    // A small label that follows the mouse.
    const auto text = nameOf (source);
    const auto font = ImPoorLookAndFeel::font (12.0f, true);
    const int w = juce::GlyphArrangement::getStringWidthInt (font, text) + 30, h = 20;
    juce::Image image (juce::Image::ARGB, w, h, true);
    {
        juce::Graphics g (image);
        const auto colour = colourFor (source);
        g.setColour (Colours_::panel.withAlpha (0.92f));
        g.fillRoundedRectangle (0.5f, 0.5f, (float) w - 1.0f, (float) h - 1.0f, 5.0f);
        g.setColour (colour);
        g.drawRoundedRectangle (0.5f, 0.5f, (float) w - 1.0f, (float) h - 1.0f, 5.0f, 1.2f);
        drawMoveIcon (g, { 5.0f, 4.0f, 12.0f, 12.0f }, colour);
        g.setFont (font);
        g.setColour (Colours_::text);
        g.drawText (text, 22, 0, w - 24, h, juce::Justification::centredLeft);
    }

    const juce::Point<int> offset (-w / 2, -h - 6);   // keep the label above the mouse
    container->startDragging (dragPrefix + juce::String (source), &from, juce::ScaledImage (image), false, &offset);
}

int sourceFromDrag (const juce::var& description)
{
    const auto s = description.toString();
    if (! s.startsWith (dragPrefix))
        return 0;
    const int source = s.fromFirstOccurrenceOf (dragPrefix, false, false).getIntValue();
    return juce::isPositiveAndBelow (source, (int) Params::ModSource::count) ? source : 0;
}
}

// ======================================================================================
ModHandle::ModHandle (int src) : source (src)
{
    setTooltip ("Drag onto a knob to modulate it with " + ModLinks::nameOf (source));
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
}

void ModHandle::paint (juce::Graphics& g)
{
    ModLinks::drawMoveIcon (g, getLocalBounds().toFloat().reduced (1.0f),
                            ModLinks::colourFor (source).withAlpha (isMouseOver() ? 1.0f : 0.75f));
}

void ModHandle::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragging && e.getDistanceFromDragStart() > 3)
    {
        dragging = true;
        ModLinks::startDrag (*this, source);
    }
}

// ======================================================================================
ModSourceTab::ModSourceTab (const juce::String& text, int src) : juce::TextButton (text), source (src)
{
    setTooltip ("Click to show " + text + ". Drag it onto a knob to modulate that knob.");
}

void ModSourceTab::mouseDown (const juce::MouseEvent& e)
{
    dragging = false;
    juce::TextButton::mouseDown (e);
}

void ModSourceTab::mouseDrag (const juce::MouseEvent& e)
{
    juce::TextButton::mouseDrag (e);
    if (! dragging && e.getDistanceFromDragStart() > 5)
    {
        dragging = true;
        ModLinks::startDrag (*this, source);
    }
}

void ModSourceTab::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    auto& lf = getLookAndFeel();
    const bool on = getToggleState();
    lf.drawButtonBackground (g, *this, findColour (on ? buttonOnColourId : buttonColourId), highlighted, down);

    // Drag icon on the left so it's clear the tab can be dragged, text in the rest.
    auto r = getLocalBounds();
    auto iconArea = r.removeFromLeft (16).toFloat();
    ModLinks::drawMoveIcon (g, iconArea.withSizeKeepingCentre (9.0f, 9.0f).translated (2.0f, 0.0f),
                            ModLinks::colourFor (source).withAlpha (highlighted || on ? 0.95f : 0.6f));

    g.setFont (lf.getTextButtonFont (*this, getHeight()));
    g.setColour (findColour (on ? textColourOnId : textColourOffId).withMultipliedAlpha (isEnabled() ? 1.0f : 0.5f));
    g.drawFittedText (getButtonText(), r.withTrimmedRight (3), juce::Justification::centred, 1, 0.8f);
}
