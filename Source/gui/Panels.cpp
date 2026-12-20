#include "Panels.h"
#include "dsp/Voice.h"
#include <complex>

using namespace Colours_;

// ======================================================================================
// Knob / Choice / Toggle
// ======================================================================================
Knob::Knob (APVTS& s, const juce::String& paramID, const juce::String& labelText, juce::Colour colour)
    : state (s), name (labelText), param (s.getParameter (paramID))
{
    jassert (param != nullptr);
    setComponentID (paramID);

    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setColour (juce::Slider::rotarySliderFillColourId, colour);
    slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.2f, juce::MathConstants<float>::pi * 2.8f, true);
    slider.setMouseDragSensitivity (220);
    slider.setVelocityBasedMode (false);
    slider.addMouseListener (this, false);
    addAndMakeVisible (slider);

    attachment = std::make_unique<APVTS::SliderAttachment> (state, paramID, slider);
    slider.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
    slider.onValueChange = [this] { updateLabel(); };
    slider.setTooltip (param->getName (64));

    label.setJustificationType (juce::Justification::centred);
    label.setInterceptsMouseClicks (false, false);
    label.setFont (ImPoorLookAndFeel::font (11.5f));
    addAndMakeVisible (label);
    updateLabel();

    dest = Params::modDestForParam (paramID);
    if (dest != Params::ModDest::none)
    {
        matrix = std::make_unique<ModLinks::Matrix> (s);
        display = dynamic_cast<ModulationDisplay*> (&s.processor);
        slider.setTooltip (param->getName (64) + "\nDrop an LFO, envelope or macro here to modulate it");
        addAndMakeVisible (ring);
        refreshLinks();
        startTimerHz (20);
    }
}

void Knob::setModSource (int source)
{
    handle = std::make_unique<ModHandle> (source);
    addAndMakeVisible (*handle);
    resized();
}

void Knob::refreshLinks()
{
    auto now = matrix->linksTo (dest);
    if (now == links)
        return;

    // A newly added link becomes the one the ring edits.
    for (const auto& l : now)
        if (std::none_of (links.begin(), links.end(), [&l] (const ModLinks::Link& o) { return o.slot == l.slot; }))
            selectedSlot = l.slot;

    links = std::move (now);
    if (selectedLink() == nullptr)
        selectedSlot = links.empty() ? -1 : links.front().slot;

    if (auto* link = selectedLink())
        ring.setTooltip (ModLinks::nameOf (link->source) + " " + juce::String (juce::roundToInt (link->amount * 100.0f)) + "%"
                         + (links.size() > 1 ? " (+" + juce::String ((int) links.size() - 1) + " more)" : juce::String())
                         + "\nDrag the ring to change the depth, double-click it to remove, right-click for more");
    else
        ring.setTooltip ({});
    ring.repaint();
}

const ModLinks::Link* Knob::selectedLink() const
{
    for (const auto& l : links)
        if (l.slot == selectedSlot)
            return &l;
    return nullptr;
}

void Knob::timerCallback()
{
    if (! isShowing())
        return;

    refreshLinks();

    // Keep the live-modulation dot moving.
    if (! links.empty() && display != nullptr)
    {
        const float offset = display->getModulationOffset ((int) dest);
        if (std::abs (offset - lastOffset) > 1.0e-4f)
        {
            lastOffset = offset;
            ring.repaint();
        }
    }
}

void Knob::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu() && ! links.empty())
        showModMenu();
}

void Knob::showModMenu()
{
    juce::PopupMenu menu;
    menu.addSectionHeader ("Modulation");
    int id = 1;
    std::vector<std::function<void()>> actions;
    juce::Component::SafePointer<Knob> safe (this);

    for (const auto& l : links)
    {
        const auto name_ = ModLinks::nameOf (l.source) + " (" + juce::String (juce::roundToInt (l.amount * 100.0f)) + "%)";
        juce::PopupMenu sub;
        const int slot = l.slot;
        const float amount = l.amount;
        sub.addItem (id++, "Edit with the ring", true, slot == selectedSlot);
        actions.push_back ([safe, slot] { if (safe != nullptr) { safe->selectedSlot = slot; safe->links.clear(); safe->refreshLinks(); } });
        sub.addItem (id++, "Invert");
        actions.push_back ([safe, slot, amount] { if (safe != nullptr) safe->matrix->setAmount (slot, -amount); });
        sub.addItem (id++, "Remove");
        actions.push_back ([safe, slot] { if (safe != nullptr) safe->matrix->remove (slot); });
        menu.addSubMenu (name_, sub, true, nullptr, slot == selectedSlot);
    }

    menu.addSeparator();
    menu.addItem (id++, "Remove all modulation");
    actions.push_back ([safe] { if (safe != nullptr) for (const auto& l : safe->matrix->linksTo (safe->dest)) safe->matrix->remove (l.slot); });

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&slider),
                        [actions = std::move (actions)] (int result)
                        {
                            if (result > 0 && result <= (int) actions.size())
                                actions[(size_t) result - 1]();
                        });
}

bool Knob::isInterestedInDragSource (const SourceDetails& details)
{
    return dest != Params::ModDest::none && ModLinks::sourceFromDrag (details.description) > 0;
}

void Knob::itemDragEnter (const SourceDetails&)  { dropHighlight = true; ring.repaint(); }
void Knob::itemDragExit (const SourceDetails&)   { dropHighlight = false; ring.repaint(); }

void Knob::itemDropped (const SourceDetails& details)
{
    dropHighlight = false;
    const int source = ModLinks::sourceFromDrag (details.description);
    const int slot = matrix->add (source, dest, 0.35f);

    if (slot < 0)
    {
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, "Modulation slots full",
            "All " + juce::String (Params::numModSlots) + " modulation slots are in use. "
            "Remove one on the MATRIX page (or right-click a modulated knob) and try again.", "OK", this);
    }
    else
    {
        selectedSlot = slot;
        links.clear();
        refreshLinks();
    }
    ring.repaint();
}

// ---- Modulation ring ----------------------------------------------------------------
namespace
{
    struct RingGeometry
    {
        juce::Point<float> centre;
        float radius, trackWidth, arcRadius;
    };

    // Must match ImPoorLookAndFeel::drawRotarySlider.
    RingGeometry ringGeometry (juce::Rectangle<int> sliderArea)
    {
        const auto bounds = sliderArea.toFloat().reduced (3.0f);
        RingGeometry r;
        r.radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
        r.centre = bounds.getCentre();
        r.trackWidth = juce::jmax (2.5f, r.radius * 0.14f);
        r.arcRadius = r.radius - r.trackWidth * 0.5f;
        return r;
    }
}

void Knob::Ring::paint (juce::Graphics& g)
{
    const auto geo = ringGeometry (getLocalBounds());
    const auto rotary = owner.slider.getRotaryParameters();
    auto angleOf = [&] (float norm) { return rotary.startAngleRadians + juce::jlimit (0.0f, 1.0f, norm) * (rotary.endAngleRadians - rotary.startAngleRadians); };

    if (owner.dropHighlight)
    {
        g.setColour (Colours_::text.withAlpha (0.25f));
        g.fillEllipse (juce::Rectangle<float> (geo.radius * 2.0f + 4.0f, geo.radius * 2.0f + 4.0f).withCentre (geo.centre));
        g.setColour (Colours_::text);
        g.drawEllipse (juce::Rectangle<float> (geo.radius * 2.0f + 3.0f, geo.radius * 2.0f + 3.0f).withCentre (geo.centre), 1.5f);
    }

    const auto* link = owner.selectedLink();
    if (link == nullptr)
        return;

    const float base = owner.param->getValue();
    const bool bipolar = Params::isBipolarSource (link->source);
    const float from = bipolar ? base - link->amount : base;
    const float to = base + link->amount;
    const auto colour = ModLinks::colourFor (link->source);

    // Depth ring just outside the knob's track.
    const float ringRadius = geo.arcRadius + geo.trackWidth * 0.5f + 1.3f;
    juce::Path arc;
    const float a0 = angleOf (juce::jmin (from, to)), a1 = angleOf (juce::jmax (from, to));
    arc.addCentredArc (geo.centre.x, geo.centre.y, ringRadius, ringRadius, 0.0f, a0, juce::jmax (a1, a0 + 0.04f), true);
    g.setColour (colour);
    g.strokePath (arc, juce::PathStrokeType (2.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // Live position: where the modulation is moving the knob right now.
    if (owner.display != nullptr)
    {
        const float now = base + owner.display->getModulationOffset ((int) owner.dest);
        const float angle = angleOf (now);
        const auto p = geo.centre.getPointOnCircumference (geo.arcRadius, angle);
        g.setColour (juce::Colours::white);
        g.fillEllipse (juce::Rectangle<float> (geo.trackWidth + 1.5f, geo.trackWidth + 1.5f).withCentre (p));
    }

    if (owner.links.size() > 1)
    {
        const auto badge = juce::Rectangle<float> (12.0f, 12.0f).withCentre ({ geo.centre.x + geo.radius * 0.8f, geo.centre.y - geo.radius * 0.8f });
        g.setColour (colour);
        g.fillEllipse (badge);
        g.setColour (Colours_::background);
        g.setFont (ImPoorLookAndFeel::font (9.5f, true));
        g.drawText (juce::String ((int) owner.links.size()), badge, juce::Justification::centred);
    }
}

bool Knob::Ring::hitTest (int x, int y)
{
    if (owner.links.empty())
        return false;
    // Only the outer band (the ring and the track under it); the middle still turns the knob.
    const auto geo = ringGeometry (getLocalBounds());
    const float d = geo.centre.getDistanceFrom ({ (float) x, (float) y });
    return d >= geo.arcRadius - geo.trackWidth * 0.9f && d <= geo.radius + 3.0f;
}

void Knob::Ring::mouseDown (const juce::MouseEvent& e)
{
    editingSlot = -1;
    if (e.mods.isPopupMenu())
    {
        owner.showModMenu();
        return;
    }
    if (const auto* link = owner.selectedLink())
    {
        editingSlot = link->slot;
        startAmount = link->amount;
        owner.matrix->beginAmountGesture (editingSlot);
    }
}

void Knob::Ring::mouseDrag (const juce::MouseEvent& e)
{
    if (editingSlot < 0)
        return;
    // Up or right increases the depth; hold Shift for fine control.
    const float pixels = (float) (e.getDistanceFromDragStartX() - e.getDistanceFromDragStartY());
    const float sensitivity = e.mods.isShiftDown() ? 1.0f / 1000.0f : 1.0f / 200.0f;
    owner.matrix->setAmount (editingSlot, startAmount + pixels * sensitivity);
    owner.refreshLinks();
}

void Knob::Ring::mouseUp (const juce::MouseEvent&)
{
    if (editingSlot >= 0)
        owner.matrix->endAmountGesture (editingSlot);
    editingSlot = -1;
}

void Knob::Ring::mouseDoubleClick (const juce::MouseEvent&)
{
    if (const auto* link = owner.selectedLink())
        owner.matrix->remove (link->slot);
    owner.refreshLinks();
}

void Knob::updateLabel()
{
    const bool showValue = hovering || slider.isMouseButtonDown();
    label.setText (showValue ? param->getCurrentValueAsText() : name, juce::dontSendNotification);
    label.setColour (juce::Label::textColourId, showValue ? Colours_::text : Colours_::textDim);
}

void Knob::resized()
{
    auto r = getLocalBounds();
    label.setBounds (r.removeFromBottom (15));
    if (handle != nullptr)
    {
        // Macro knobs: drag handle in the top-right corner, knob made a little smaller to fit.
        handle->setBounds (getWidth() - 14, 0, 14, 14);
        r = r.withTrimmedTop (6);
    }
    const int size = juce::jmin (r.getWidth(), r.getHeight());
    slider.setBounds (r.withSizeKeepingCentre (size, size));
    ring.setBounds (slider.getBounds());
}

Choice::Choice (APVTS& state, const juce::String& paramID)
{
    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (state.getParameter (paramID)))
        addItemList (choice->choices, 1);
    else
        jassertfalse;

    attachment = std::make_unique<APVTS::ComboBoxAttachment> (state, paramID, *this);
    setComponentID (paramID);
}

Toggle::Toggle (APVTS& state, const juce::String& paramID, const juce::String& text, juce::Colour colour)
{
    setButtonText (text);
    setColour (juce::ToggleButton::tickColourId, colour);
    attachment = std::make_unique<APVTS::ButtonAttachment> (state, paramID, *this);
    setComponentID (paramID);
}

// ======================================================================================
// Panel / FlowPanel
// ======================================================================================
Panel::Panel (const juce::String& t, juce::Colour c) : title (t), colour (c) {}

void Panel::setPowerToggle (APVTS& state, const juce::String& paramID)
{
    power = std::make_unique<Toggle> (state, paramID, juce::String(), colour);
    addAndMakeVisible (*power);
}

juce::Rectangle<int> Panel::getHeaderArea() const  { return getLocalBounds().removeFromTop (headerHeight); }
juce::Rectangle<int> Panel::getContentArea() const { return getLocalBounds().withTrimmedTop (headerHeight).reduced (6, 4); }

void Panel::layoutHeader()
{
    if (power != nullptr)
        power->setBounds (getHeaderArea().reduced (5, 3).withWidth (20));
}

void Panel::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (panel);
    g.fillRoundedRectangle (r, 6.0f);

    auto headerRect = r.withHeight ((float) headerHeight);
    g.setColour (Colours_::header);
    g.fillRoundedRectangle (headerRect, 6.0f);
    g.fillRect (headerRect.withTrimmedTop (6.0f));

    g.setColour (colour);
    g.fillRect (headerRect.withHeight (2.0f).reduced (6.0f, 0.0f).withY (headerRect.getBottom() - 2.0f));

    g.setColour (panelEdge);
    g.drawRoundedRectangle (r, 6.0f, 1.0f);

    g.setColour (Colours_::text);
    g.setFont (ImPoorLookAndFeel::font (12.5f, true));
    g.drawText (title, headerRect.toNearestInt().withTrimmedLeft (power != nullptr ? 30 : 10), juce::Justification::centredLeft);
}

Knob& FlowPanel::addKnob (APVTS& s, const juce::String& id, const juce::String& label)
{
    auto* k = knobs.add (new Knob (s, id, label, colour));
    addAndMakeVisible (k);
    return *k;
}

Choice& FlowPanel::addChoice (APVTS& s, const juce::String& id)
{
    auto* c = new Choice (s, id);
    rowItems.add (c);
    addAndMakeVisible (c);
    return *c;
}

Toggle& FlowPanel::addToggle (APVTS& s, const juce::String& id, const juce::String& label)
{
    auto* t = new Toggle (s, id, label, colour);
    rowItems.add (t);
    addAndMakeVisible (t);
    return *t;
}

void FlowPanel::resized()
{
    layoutHeader();
    auto area = getContentArea();

    if (! rowItems.isEmpty())
    {
        // Choices count double; each row holds up to 6 units, at most 90 px per unit.
        auto weightOf = [] (juce::Component* c)
        {
            if (dynamic_cast<Choice*> (c) != nullptr) return 2;
            if (auto* t = dynamic_cast<Toggle*> (c)) return t->getButtonText().length() > 2 ? 2 : 1;
            return 1;
        };
        const int unit = juce::jmax (40, juce::jmin (90, area.getWidth() / 6));
        auto line = area.removeFromTop (24);
        int used = 0;

        for (auto* item : rowItems)
        {
            const int w = weightOf (item);
            if (used + w > 6)
            {
                area.removeFromTop (4);
                line = area.removeFromTop (24);
                used = 0;
            }
            item->setBounds (line.removeFromLeft (unit * w).reduced (2, 0));
            used += w;
        }
        area.removeFromTop (6);
    }

    if (knobs.isEmpty())
    {
        if (display != nullptr)
            display->setBounds (area);
        return;
    }

    const int columns = juce::jmax (1, juce::jmin (knobs.size(), area.getWidth() / knobW));
    const int rows = (knobs.size() + columns - 1) / columns;

    if (display != nullptr)
    {
        auto knobArea = area.removeFromBottom (rows * knobH);
        display->setBounds (area.reduced (0, 2));
        area = knobArea;
    }

    const int w = area.getWidth() / columns;
    const int h = juce::jmin (knobH, area.getHeight() / juce::jmax (1, rows));

    for (int i = 0; i < knobs.size(); ++i)
    {
        const int c = i % columns, r = i / columns;
        knobs[i]->setBounds (area.getX() + c * w, area.getY() + r * h, w, h);
    }
}

FilterResponseView::FilterResponseView (APVTS& s)
    : on (s.getRawParameterValue ("filter_on")), type (s.getRawParameterValue ("filter_type")),
      cutoff (s.getRawParameterValue ("filter_cutoff")), reso (s.getRawParameterValue ("filter_reso"))
{
    startTimerHz (25);
}

void FilterResponseView::timerCallback()
{
    const float now[4] { on->load(), type->load(), cutoff->load(), reso->load() };
    if (! std::equal (std::begin (now), std::end (now), std::begin (last)))
    {
        std::copy (std::begin (now), std::end (now), std::begin (last));
        repaint();
    }
}

float FilterResponseView::magnitudeAt (float freq) const
{
    using FT = Params::FilterType;
    using C = std::complex<float>;
    const auto t = (FT) juce::roundToInt (type->load());
    const float fc = cutoff->load();
    const float r = reso->load();
    const float k = 2.0f - 1.96f * r;

    const C s (0.0f, freq / fc);
    const C den = s * s + k * s + 1.0f;
    const C butter = s * s + 1.414f * s + 1.0f;

    switch (t)
    {
        case FT::lp12:    return std::abs (1.0f / den);
        case FT::hp12:    return std::abs (s * s / den);
        case FT::bp12:    return std::abs (s / den);
        case FT::notch:   return std::abs ((s * s + 1.0f) / den);
        case FT::peak:    return std::abs ((1.0f - s * s) / den);
        case FT::lp24:
        case FT::dirtyLp: return std::abs (1.0f / (den * butter));
        case FT::hp24:    return std::abs (s * s * s * s / (den * butter));
        case FT::bp24:    return std::abs (2.0f * s * s / (den * butter));
        case FT::combPlus:
        case FT::combMinus:
        {
            const float fb = 0.98f * r * (t == FT::combPlus ? 1.0f : -1.0f);
            const C e = std::polar (1.0f, -juce::MathConstants<float>::twoPi * freq / fc);
            return std::abs (1.0f / (1.0f - fb * e)) * (1.0f - 0.49f * r);
        }
        case FT::formant:
        {
            static constexpr float formants[5][3] { { 800, 1150, 2900 }, { 530, 1840, 2480 }, { 270, 2290, 3010 },
                                                    { 450, 800, 2830 }, { 325, 700, 2530 } };
            const float pos = juce::jlimit (0.0f, 1.0f, std::log2 (fc / 20.0f) / std::log2 (1000.0f)) * 4.0f;
            const int i = juce::jlimit (0, 3, (int) pos);
            const float f = pos - (float) i;
            const float damping = 0.35f - 0.3f * r;
            static constexpr float gains[3] { 1.0f, 0.6f, 0.35f };
            C sum;
            for (int n = 0; n < 3; ++n)
            {
                const float centre = formants[i][n] + (formants[i + 1][n] - formants[i][n]) * f;
                const C sn (0.0f, freq / centre);
                sum += gains[n] * sn / (sn * sn + damping * sn + 1.0f);
            }
            return std::abs (sum) * 1.5f;
        }
    }
    return 1.0f;
}

void FilterResponseView::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    g.setColour (background);
    g.fillRoundedRectangle (r, 4.0f);

    const auto area = r.reduced (6.0f, 6.0f);
    auto xFor = [&] (float f) { return area.getX() + area.getWidth() * std::log (f / 20.0f) / std::log (1000.0f); };
    auto yFor = [&] (float db) { return area.getY() + area.getHeight() * (1.0f - (db + 36.0f) / 54.0f); };

    g.setColour (panelEdge);
    for (float f : { 100.0f, 1000.0f, 10000.0f })
        g.drawVerticalLine ((int) xFor (f), area.getY(), area.getBottom());
    g.drawHorizontalLine ((int) yFor (0.0f), area.getX(), area.getRight());

    const bool enabled = on->load() >= 0.5f;
    juce::Path p;
    constexpr int points = 140;
    for (int i = 0; i <= points; ++i)
    {
        const float f = 20.0f * std::pow (1000.0f, (float) i / points);
        const float db = juce::jlimit (-36.0f, 18.0f, juce::Decibels::gainToDecibels (magnitudeAt (f), -60.0f));
        if (i == 0) p.startNewSubPath (xFor (f), yFor (db)); else p.lineTo (xFor (f), yFor (db));
    }

    auto fill = p;
    fill.lineTo (area.getRight(), area.getBottom());
    fill.lineTo (area.getX(), area.getBottom());
    fill.closeSubPath();
    const auto colour = enabled ? accent2 : textDim;
    g.setColour (colour.withAlpha (0.15f));
    g.fillPath (fill);
    g.setColour (colour);
    g.strokePath (p, juce::PathStrokeType (1.8f));
}

// ======================================================================================
// Displays
// ======================================================================================
WavetableView::WavetableView (APVTS& state, const WavetableBank& b, int o, juce::Colour c)
    : bank (b),
      tableParam (state.getRawParameterValue (Params::osc (o, "wt"))),
      posParam (state.getRawParameterValue (Params::osc (o, "pos"))),
      warpParam (state.getRawParameterValue (Params::osc (o, "warp"))),
      warpAmtParam (state.getRawParameterValue (Params::osc (o, "warpAmt"))),
      colour (c)
{
    startTimerHz (30);
}

void WavetableView::timerCallback()
{
    const float t = tableParam->load(), p = posParam->load(), w = warpParam->load(), wa = warpAmtParam->load();
    if (t != lastTable || p != lastPos || w != lastWarp || wa != lastWarpAmt)
    {
        lastTable = t; lastPos = p; lastWarp = w; lastWarpAmt = wa;
        repaint();
    }
}

void WavetableView::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    g.setColour (background);
    g.fillRoundedRectangle (r, 4.0f);

    const auto& table = bank.getTable (juce::roundToInt (tableParam->load()));
    const int frames = table.numFrames;
    const auto& level = table.levels[0];
    constexpr int points = 120;

    const float depthX = r.getWidth() * 0.22f, depthY = r.getHeight() * 0.32f;
    const float waveW = r.getWidth() - depthX - 16.0f;
    const float amp = (r.getHeight() - depthY) * 0.38f;
    const float baseY = r.getBottom() - (r.getHeight() - depthY) * 0.5f;

    auto framePath = [&] (float framePos, float xOff, float yOff)
    {
        juce::Path p;
        for (int i = 0; i <= points; ++i)
        {
            const double phase = juce::jmin (0.999999, (double) i / points);
            const float v = table.read (0, framePos, phase);
            const float x = r.getX() + 8.0f + xOff + waveW * (float) i / points;
            const float y = baseY - yOff - v * amp;
            if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
        }
        return p;
    };
    juce::ignoreUnused (level);

    // Stack of frames going back into the screen.
    for (int f = frames - 1; f >= 0; f -= 2)
    {
        const float t = (float) f / (float) (frames - 1);
        g.setColour (colour.withAlpha (0.08f + 0.06f * (1.0f - t)));
        g.strokePath (framePath ((float) f, depthX * t, depthY * t), juce::PathStrokeType (1.0f));
    }

    // Current frame, highlighted.
    const float pos = posParam->load();
    const float fp = pos * (float) (frames - 1);
    auto current = framePath (fp, depthX * pos, depthY * pos);
    g.setColour (colour.withAlpha (0.25f));
    g.strokePath (current, juce::PathStrokeType (4.0f));
    g.setColour (colour);
    g.strokePath (current, juce::PathStrokeType (1.8f));

    g.setColour (textDim);
    g.setFont (ImPoorLookAndFeel::font (11.0f));
    g.drawText ("Frame " + juce::String (juce::roundToInt (fp) + 1) + " / " + juce::String (frames),
                r.reduced (6.0f, 3.0f).toNearestInt(), juce::Justification::topRight);
}

EnvelopeView::EnvelopeView (APVTS& state, int e, juce::Colour c) : colour (c)
{
    const char* names[] { "attack", "hold", "decay", "sustain", "release" };
    for (int i = 0; i < 5; ++i)
        values[i] = state.getRawParameterValue (Params::env (e, names[i]));
    startTimerHz (20);
}

void EnvelopeView::timerCallback()
{
    bool changed = false;
    for (int i = 0; i < 5; ++i)
        if (values[i]->load() != last[i]) { last[i] = values[i]->load(); changed = true; }
    if (changed) repaint();
}

void EnvelopeView::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    g.setColour (background);
    g.fillRoundedRectangle (r, 4.0f);

    const float a = values[0]->load(), h = values[1]->load(), d = values[2]->load(), s = values[3]->load(), rel = values[4]->load();
    // Square-root time scaling keeps short and long envelopes readable.
    auto w = [] (float sec) { return std::sqrt (sec) + 0.02f; };
    const float sustainWidth = 0.5f;
    const float total = w (a) + w (h) + w (d) + sustainWidth + w (rel);
    const auto area = r.reduced (8.0f, 8.0f);
    const float scale = area.getWidth() / total;

    float x = area.getX();
    const float top = area.getY(), bottom = area.getBottom();
    auto yFor = [&] (float level) { return bottom - level * (bottom - top); };

    juce::Path p;
    p.startNewSubPath (x, bottom);
    x += w (a) * scale; p.lineTo (x, top);
    x += w (h) * scale; p.lineTo (x, top);
    const float dEnd = x + w (d) * scale;
    for (int i = 1; i <= 16; ++i)
    {
        const float t = (float) i / 16.0f;
        p.lineTo (x + (dEnd - x) * t, yFor (s + (1.0f - s) * std::pow (1.0f - t, 3.0f)));
    }
    x = dEnd;
    x += sustainWidth * scale; p.lineTo (x, yFor (s));
    const float rEnd = x + w (rel) * scale;
    for (int i = 1; i <= 16; ++i)
    {
        const float t = (float) i / 16.0f;
        p.lineTo (x + (rEnd - x) * t, yFor (s * std::pow (1.0f - t, 3.0f)));
    }

    auto fill = p;
    fill.lineTo (rEnd, bottom);
    fill.closeSubPath();
    g.setColour (colour.withAlpha (0.15f));
    g.fillPath (fill);
    g.setColour (colour);
    g.strokePath (p, juce::PathStrokeType (1.8f));
}

LfoView::LfoView (APVTS& state, int l, juce::Colour c)
    : shape (state.getRawParameterValue (Params::lfo (l, "shape"))),
      phase (state.getRawParameterValue (Params::lfo (l, "phase"))),
      colour (c)
{
    startTimerHz (20);
}

void LfoView::timerCallback()
{
    if (shape->load() != lastShape || phase->load() != lastPhase)
    {
        lastShape = shape->load();
        lastPhase = phase->load();
        repaint();
    }
}

void LfoView::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    g.setColour (background);
    g.fillRoundedRectangle (r, 4.0f);

    const auto area = r.reduced (8.0f, 10.0f);
    g.setColour (panelEdge);
    g.drawHorizontalLine ((int) area.getCentreY(), area.getX(), area.getRight());

    const int s = juce::roundToInt (shape->load());
    juce::Random rnd (42);
    float held = rnd.nextFloat() * 2.0f - 1.0f, next = rnd.nextFloat() * 2.0f - 1.0f;

    juce::Path p;
    constexpr int points = 160;
    double prevPhase = phase->load();
    for (int i = 0; i <= points; ++i)
    {
        double ph = phase->load() + 2.0 * i / points;   // two cycles
        ph -= std::floor (ph);
        if (ph < prevPhase) { held = next; next = rnd.nextFloat() * 2.0f - 1.0f; }
        prevPhase = ph;

        const float v = Lfo::shapeAt (s, ph, held, next);
        const float x = area.getX() + area.getWidth() * (float) i / points;
        const float y = area.getCentreY() - v * area.getHeight() * 0.5f;
        if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
    }
    g.setColour (colour);
    g.strokePath (p, juce::PathStrokeType (1.8f));
}

// ======================================================================================
// Oscillator panel
// ======================================================================================
OscPanel::OscPanel (APVTS& s, const WavetableBank& bank, int o)
    : Panel (o == 0 ? "OSC A" : "OSC B", o == 0 ? accent : juce::Colour (0xff57e39b)),
      table (s, Params::osc (o, "wt")),
      view (s, bank, o, colour),
      warp (s, Params::osc (o, "warp")),
      pos (s, Params::osc (o, "pos"), "WT POS", colour),
      warpAmt (s, Params::osc (o, "warpAmt"), "WARP", colour)
{
    setPowerToggle (s, Params::osc (o, "on"));
    addAndMakeVisible (table);
    addAndMakeVisible (view);
    addAndMakeVisible (warp);
    addAndMakeVisible (pos);
    addAndMakeVisible (warpAmt);

    const std::pair<const char*, const char*> controls[] {
        { "oct", "OCT" }, { "semi", "SEMI" }, { "fine", "FINE" }, { "unison", "UNISON" }, { "detune", "DETUNE" }, { "blend", "BLEND" },
        { "width", "WIDTH" }, { "phase", "PHASE" }, { "rand", "RAND" }, { "pan", "PAN" }, { "level", "LEVEL" } };

    for (const auto& [id, label] : controls)
        addAndMakeVisible (knobs.add (new Knob (s, Params::osc (o, id), label, colour)));
}

void OscPanel::resized()
{
    layoutHeader();
    table.setBounds (getHeaderArea().reduced (4, 2).removeFromRight (200));

    auto area = getContentArea();
    auto top = area.removeFromTop (juce::roundToInt (area.getHeight() * 0.52f));
    auto right = top.removeFromRight (150);
    view.setBounds (top.reduced (0, 2));

    right.removeFromLeft (6);
    warp.setBounds (right.removeFromBottom (24));
    right.removeFromBottom (4);
    pos.setBounds (right.removeFromLeft (right.getWidth() / 2));
    warpAmt.setBounds (right);

    area.removeFromTop (4);
    const int perRow = 6;
    const int w = area.getWidth() / perRow;
    const int h = area.getHeight() / 2;
    for (int i = 0; i < knobs.size(); ++i)
        knobs[i]->setBounds (area.getX() + (i % perRow) * w, area.getY() + (i / perRow) * h, w, h);
}

// ======================================================================================
// Envelopes
// ======================================================================================
EnvelopePanel::Page::Page (APVTS& s, int index) : view (s, index, accent3)
{
    addAndMakeVisible (view);
    const std::pair<const char*, const char*> controls[] {
        { "attack", "ATTACK" }, { "hold", "HOLD" }, { "decay", "DECAY" }, { "sustain", "SUSTAIN" }, { "release", "RELEASE" } };
    for (const auto& [id, label] : controls)
        addAndMakeVisible (knobs.add (new Knob (s, Params::env (index, id), label, index == 0 ? accent : accent3)));
}

void EnvelopePanel::Page::resized()
{
    auto r = getLocalBounds();
    auto knobRow = r.removeFromBottom (68);
    view.setBounds (r.reduced (0, 4));
    const int w = knobRow.getWidth() / knobs.size();
    for (auto* k : knobs)
        k->setBounds (knobRow.removeFromLeft (w));
}

EnvelopePanel::EnvelopePanel (APVTS& s) : Panel ("ENVELOPES", accent3)
{
    for (int i = 0; i < Params::numEnvelopes; ++i)
    {
        const int source = i == 0 ? (int) Params::ModSource::env1 : (int) Params::ModSource::env2 + i - 1;
        auto* tab = tabs.add (new ModSourceTab (i == 0 ? "ENV 1 (AMP)" : "ENV " + juce::String (i + 1), source));
        tab->setClickingTogglesState (false);
        tab->onClick = [this, i] { show (i); };
        addAndMakeVisible (tab);
        addChildComponent (pages.add (new Page (s, i)));
    }
    show (0);
}

void EnvelopePanel::show (int index)
{
    for (int i = 0; i < pages.size(); ++i)
    {
        pages[i]->setVisible (i == index);
        tabs[i]->setToggleState (i == index, juce::dontSendNotification);
    }
}

void EnvelopePanel::resized()
{
    auto area = getContentArea();
    auto tabRow = area.removeFromTop (22);
    const int w = tabRow.getWidth() / tabs.size();
    for (int i = 0; i < tabs.size(); ++i)
        tabs[i]->setBounds (tabRow.removeFromLeft (i == tabs.size() - 1 ? tabRow.getWidth() : (i == 0 ? w + 20 : w - 7)).reduced (1, 0));
    area.removeFromTop (4);
    for (auto* p : pages)
        p->setBounds (area);
}

// ======================================================================================
// LFOs
// ======================================================================================
LfoPanel::Page::Page (APVTS& s, int index)
    : view (s, index, accent3),
      shape (s, Params::lfo (index, "shape")),
      mode (s, Params::lfo (index, "mode")),
      division (s, Params::lfo (index, "div")),
      sync (s, Params::lfo (index, "sync"), "SYNC", accent3),
      rate (s, Params::lfo (index, "rate"), "RATE", accent3),
      phase (s, Params::lfo (index, "phase"), "PHASE", accent3),
      smooth (s, Params::lfo (index, "smooth"), "SMOOTH", accent3),
      syncParam (s.getRawParameterValue (Params::lfo (index, "sync")))
{
    for (auto* c : std::initializer_list<juce::Component*> { &view, &shape, &mode, &division, &sync, &rate, &phase, &smooth })
        addAndMakeVisible (c);
}

void LfoPanel::Page::resized()
{
    auto r = getLocalBounds();
    auto controls = r.removeFromTop (24);
    const int w = (controls.getWidth() - 62) / 3;
    shape.setBounds (controls.removeFromLeft (w + 10).reduced (2, 0));
    mode.setBounds (controls.removeFromLeft (w - 2).reduced (2, 0));
    sync.setBounds (controls.removeFromLeft (62).reduced (2, 0));
    division.setBounds (controls.reduced (2, 0));

    auto knobRow = r.removeFromBottom (68);
    view.setBounds (r.reduced (0, 4));
    const int kw = knobRow.getWidth() / 3;
    rate.setBounds (knobRow.removeFromLeft (kw));
    phase.setBounds (knobRow.removeFromLeft (kw));
    smooth.setBounds (knobRow);
}

LfoPanel::LfoPanel (APVTS& s) : Panel ("LFOS", accent3)
{
    for (int i = 0; i < Params::numLfos; ++i)
    {
        auto* tab = tabs.add (new ModSourceTab ("LFO " + juce::String (i + 1), (int) Params::ModSource::lfo1 + i));
        tab->onClick = [this, i] { show (i); };
        addAndMakeVisible (tab);
        addChildComponent (pages.add (new Page (s, i)));
    }
    show (0);
    startTimerHz (10);
}

void LfoPanel::timerCallback()
{
    for (auto* p : pages)
    {
        const bool synced = p->syncParam->load() >= 0.5f;
        p->rate.setEnabled (! synced);
        p->division.setEnabled (synced);
    }
}

void LfoPanel::show (int index)
{
    for (int i = 0; i < pages.size(); ++i)
    {
        pages[i]->setVisible (i == index);
        tabs[i]->setToggleState (i == index, juce::dontSendNotification);
    }
}

void LfoPanel::resized()
{
    auto area = getContentArea();
    auto tabRow = area.removeFromTop (22);
    const int w = tabRow.getWidth() / tabs.size();
    for (auto* t : tabs)
        t->setBounds (tabRow.removeFromLeft (w).reduced (1, 0));
    area.removeFromTop (4);
    for (auto* p : pages)
        p->setBounds (area);
}

// ======================================================================================
// Matrix
// ======================================================================================
namespace
{
    // Rebuilds the destination list with group headings. Item IDs stay "index + 1",
    // which is what the parameter attachment expects.
    void fillDestinationMenu (juce::ComboBox& box)
    {
        using D = Params::ModDest;
        const int selected = box.getSelectedId();
        const auto& names = Params::modDestNames();
        box.clear (juce::dontSendNotification);

        auto addRange = [&] (const char* heading, D first, D last)
        {
            if (heading != nullptr)
                box.addSectionHeading (heading);
            for (int d = (int) first; d <= (int) last; ++d)
                box.addItem (names[d], d + 1);
        };

        addRange (nullptr, D::none, D::none);
        addRange ("Oscillator A", D::oscAPos, D::oscAWidth);
        addRange ("Oscillator B", D::oscBPos, D::oscBWidth);
        addRange ("Sub & Noise", D::subLevel, D::noiseLevel);
        addRange (nullptr, D::subPan, D::noisePan);
        addRange ("Filter", D::filterCutoff, D::filterMix);
        addRange (nullptr, D::filterKeytrack, D::filterKeytrack);
        addRange ("LFOs", D::lfo1Rate, D::lfo4Rate);
        addRange ("Envelopes", D::env1Attack, D::env4Release);
        addRange ("Effects", Params::firstGlobalDest, D::reverbMix);
        addRange ("Output", D::masterVolume, D::masterVolume);
        jassert (box.getNumItems() == (int) D::count);

        box.setSelectedId (selected, juce::dontSendNotification);
    }
}

MatrixPage::MatrixPage (APVTS& s)
{
    for (int i = 0; i < Params::numModSlots; ++i)
    {
        Row row;
        row.number = std::make_unique<juce::Label> (juce::String(), juce::String (i + 1));
        row.number->setJustificationType (juce::Justification::centred);
        row.number->setColour (juce::Label::textColourId, textDim);
        row.source = std::make_unique<Choice> (s, Params::mod (i, "src"));
        row.dest = std::make_unique<Choice> (s, Params::mod (i, "dst"));
        fillDestinationMenu (*row.dest);
        row.amount = std::make_unique<juce::Slider> (juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight);
        row.amount->setColour (juce::Slider::trackColourId, accent3);
        row.amount->setTextBoxStyle (juce::Slider::TextBoxRight, false, 52, 20);
        row.amount->setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        row.amount->setColour (juce::Slider::textBoxBackgroundColourId, knobBody);
        row.amountAttachment = std::make_unique<APVTS::SliderAttachment> (s, Params::mod (i, "amt"), *row.amount);
        row.amount->setDoubleClickReturnValue (true, 0.0);
        row.amount->setComponentID (Params::mod (i, "amt"));

        addAndMakeVisible (*row.number);
        addAndMakeVisible (*row.source);
        addAndMakeVisible (*row.dest);
        addAndMakeVisible (*row.amount);
        rows.push_back (std::move (row));
    }

    help.setText ("Tip: on the OSC page, drag an LFO or ENV tab (or a macro's handle) onto any knob to fill in a slot here. "
                  "Amounts are bipolar: drag left for negative. Double-click an amount to reset it.",
                  juce::dontSendNotification);
    help.setColour (juce::Label::textColourId, textDim);
    help.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (help);
}

void MatrixPage::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().reduced (8);
    area.removeFromBottom (30);
    for (auto col : { area.removeFromLeft (area.getWidth() / 2).reduced (4, 0), area.reduced (4, 0) })
    {
        g.setColour (panel);
        g.fillRoundedRectangle (col.toFloat(), 6.0f);
        g.setColour (panelEdge);
        g.drawRoundedRectangle (col.toFloat().reduced (0.5f), 6.0f, 1.0f);

        auto titles = col.removeFromTop (26).reduced (10, 0);
        g.setColour (textDim);
        g.setFont (ImPoorLookAndFeel::font (12.0f, true));
        g.drawText ("#", titles.removeFromLeft (28), juce::Justification::centred);
        g.drawText ("SOURCE", titles.removeFromLeft (150), juce::Justification::centredLeft);
        g.drawText ("DESTINATION", titles.removeFromLeft (170), juce::Justification::centredLeft);
        g.drawText ("AMOUNT", titles, juce::Justification::centredLeft);
    }
}

void MatrixPage::resized()
{
    auto area = getLocalBounds().reduced (8);
    help.setBounds (area.removeFromBottom (30).reduced (6, 0));

    juce::Rectangle<int> columns[2] { area.removeFromLeft (area.getWidth() / 2).reduced (4, 0), area.reduced (4, 0) };
    const int perColumn = Params::numModSlots / 2;

    for (int c = 0; c < 2; ++c)
    {
        auto col = columns[c].reduced (10, 0);
        col.removeFromTop (30);
        const int h = juce::jmin (68, col.getHeight() / perColumn);
        for (int i = 0; i < perColumn; ++i)
        {
            auto& row = rows[(size_t) (c * perColumn + i)];
            auto line = col.removeFromTop (h).withSizeKeepingCentre (col.getWidth(), 28);
            row.number->setBounds (line.removeFromLeft (28));
            row.source->setBounds (line.removeFromLeft (145));
            line.removeFromLeft (5);
            row.dest->setBounds (line.removeFromLeft (165));
            line.removeFromLeft (8);
            row.amount->setBounds (line);
        }
    }
}

// ======================================================================================
// Pages
// ======================================================================================
OscPage::OscPage (APVTS& s, const WavetableBank& bank)
    : oscA (s, bank, 0), oscB (s, bank, 1), envelopes (s), lfos (s)
{
    sub.setPowerToggle (s, "sub_on");
    sub.addChoice (s, "sub_shape");
    sub.addKnob (s, "sub_oct", "OCT");
    sub.addKnob (s, "sub_level", "LEVEL");
    sub.addKnob (s, "sub_pan", "PAN");

    noise.setPowerToggle (s, "noise_on");
    noise.addChoice (s, "noise_type");
    noise.addKnob (s, "noise_level", "LEVEL");
    noise.addKnob (s, "noise_pan", "PAN");

    filter.setPowerToggle (s, "filter_on");
    filter.addChoice (s, "filter_type");
    filter.addToggle (s, "filter_routeA", "A");
    filter.addToggle (s, "filter_routeB", "B");
    filter.addToggle (s, "filter_routeSub", "S");
    filter.addToggle (s, "filter_routeNoise", "N");
    filter.addKnob (s, "filter_cutoff", "CUTOFF");
    filter.addKnob (s, "filter_reso", "RES");
    filter.addKnob (s, "filter_drive", "DRIVE");
    filter.addKnob (s, "filter_mix", "MIX");
    filter.addKnob (s, "filter_keytrack", "KEYTRK");
    filter.setKnobSize (56, 72);
    filter.setDisplay (std::make_unique<FilterResponseView> (s));

    voicing.addToggle (s, "legato", "LEGATO")
           .setTooltip ("Mono only (VOICES = 1): overlapping notes glide without restarting the envelopes");
    voicing.addKnob (s, "poly", "VOICES");
    voicing.addKnob (s, "glide", "GLIDE");
    voicing.addKnob (s, "bend_range", "BEND");
    voicing.addKnob (s, "vel_sens", "VELOCITY");
    voicing.setKnobSize (54, 66);

    for (int m = 0; m < Params::numMacros; ++m)
        macros.addKnob (s, Params::macro (m), "MACRO " + juce::String (m + 1))
              .setModSource ((int) Params::ModSource::macro1 + m);
    macros.setKnobSize (54, 66);

    for (auto* c : std::initializer_list<juce::Component*> { &oscA, &oscB, &sub, &noise, &filter, &envelopes, &lfos, &voicing, &macros })
        addAndMakeVisible (c);
}

void OscPage::resized()
{
    auto area = getLocalBounds().reduced (8);
    const int gap = 8;

    auto top = area.removeFromTop (juce::roundToInt (area.getHeight() * 0.5f));
    area.removeFromTop (gap);

    auto side = top.removeFromRight (230);
    top.removeFromRight (gap);
    oscA.setBounds (top.removeFromLeft ((top.getWidth() - gap) / 2));
    top.removeFromLeft (gap);
    oscB.setBounds (top);
    sub.setBounds (side.removeFromTop ((side.getHeight() - gap) / 2));
    side.removeFromTop (gap);
    noise.setBounds (side);

    filter.setBounds (area.removeFromLeft (300));
    area.removeFromLeft (gap);
    auto right = area.removeFromRight (230);
    area.removeFromRight (gap);
    envelopes.setBounds (area.removeFromLeft ((area.getWidth() - gap) / 2));
    area.removeFromLeft (gap);
    lfos.setBounds (area);
    voicing.setBounds (right.removeFromTop ((right.getHeight() - gap) / 2));
    right.removeFromTop (gap);
    macros.setBounds (right);
}

FxPage::FxPage (APVTS& s)
{
    auto make = [&] (const char* title, const char* onId) -> FlowPanel&
    {
        auto* p = modules.add (new FlowPanel (title, accent2));
        p->setPowerToggle (s, onId);
        p->setKnobSize (68, 84);
        addAndMakeVisible (p);
        return *p;
    };

    auto& dist = make ("DISTORTION", "dist_on");
    dist.addChoice (s, "dist_type");
    dist.addKnob (s, "dist_drive", "DRIVE");
    dist.addKnob (s, "dist_mix", "MIX");

    auto& flanger = make ("FLANGER", "flanger_on");
    flanger.addKnob (s, "flanger_rate", "RATE");
    flanger.addKnob (s, "flanger_depth", "DEPTH");
    flanger.addKnob (s, "flanger_fb", "FEEDBACK");
    flanger.addKnob (s, "flanger_mix", "MIX");

    auto& phaser = make ("PHASER", "phaser_on");
    phaser.addKnob (s, "phaser_rate", "RATE");
    phaser.addKnob (s, "phaser_depth", "DEPTH");
    phaser.addKnob (s, "phaser_freq", "FREQ");
    phaser.addKnob (s, "phaser_fb", "FEEDBACK");
    phaser.addKnob (s, "phaser_mix", "MIX");

    auto& chorus = make ("CHORUS", "chorus_on");
    chorus.addKnob (s, "chorus_rate", "RATE");
    chorus.addKnob (s, "chorus_depth", "DEPTH");
    chorus.addKnob (s, "chorus_delay", "DELAY");
    chorus.addKnob (s, "chorus_fb", "FEEDBACK");
    chorus.addKnob (s, "chorus_mix", "MIX");

    auto& delay = make ("DELAY", "delay_on");
    delay.addToggle (s, "delay_sync", "SYNC");
    delayDivision = &delay.addChoice (s, "delay_div");
    delay.addToggle (s, "delay_pingpong", "PING-PONG");
    delayTime = &delay.addKnob (s, "delay_time", "TIME");
    delaySync = s.getRawParameterValue ("delay_sync");
    delay.addKnob (s, "delay_fb", "FEEDBACK");
    delay.addKnob (s, "delay_tone", "HI CUT");
    delay.addKnob (s, "delay_mix", "MIX");

    auto& comp = make ("COMPRESSOR", "comp_on");
    comp.addKnob (s, "comp_threshold", "THRESH");
    comp.addKnob (s, "comp_ratio", "RATIO");
    comp.addKnob (s, "comp_attack", "ATTACK");
    comp.addKnob (s, "comp_release", "RELEASE");
    comp.addKnob (s, "comp_gain", "MAKEUP");

    auto& eq = make ("EQ", "eq_on");
    eq.addKnob (s, "eq_lowGain", "LOW");
    eq.addKnob (s, "eq_lowFreq", "LOW FRQ");
    eq.addKnob (s, "eq_midGain", "MID");
    eq.addKnob (s, "eq_midFreq", "MID FRQ");
    eq.addKnob (s, "eq_midQ", "MID Q");
    eq.addKnob (s, "eq_highGain", "HIGH");
    eq.addKnob (s, "eq_highFreq", "HI FRQ");

    using Src = Params::ModSource;
    const std::pair<const char*, Src> chips[] {
        { "ENV 1", Src::env1 }, { "ENV 2", Src::env2 }, { "ENV 3", Src::env3 }, { "ENV 4", Src::env4 },
        { "LFO 1", Src::lfo1 }, { "LFO 2", Src::lfo2 }, { "LFO 3", Src::lfo3 }, { "LFO 4", Src::lfo4 },
        { "MACRO 1", Src::macro1 }, { "MACRO 2", Src::macro2 }, { "MACRO 3", Src::macro3 }, { "MACRO 4", Src::macro4 } };
    for (const auto& [chipText, source] : chips)
    {
        auto* chip = sourceChips.add (new ModSourceTab (chipText, (int) source));
        chip->setTooltip ("Drag onto an effect knob to modulate it with " + ModLinks::nameOf ((int) source));
        addAndMakeVisible (chip);
    }
    sourcesLabel.setText ("MODULATE (drag onto a knob):", juce::dontSendNotification);
    sourcesLabel.setFont (ImPoorLookAndFeel::font (11.5f, true));
    sourcesLabel.setColour (juce::Label::textColourId, textDim);
    addAndMakeVisible (sourcesLabel);

    startTimerHz (10);

    auto& reverb = make ("REVERB", "reverb_on");
    reverb.addKnob (s, "reverb_size", "SIZE");
    reverb.addKnob (s, "reverb_damp", "DAMP");
    reverb.addKnob (s, "reverb_width", "WIDTH");
    reverb.addKnob (s, "reverb_mix", "MIX");
}

void FxPage::timerCallback()
{
    const bool synced = delaySync->load() >= 0.5f;
    delayTime->setEnabled (! synced);
    delayDivision->setEnabled (synced);
}

void FxPage::resized()
{
    auto area = getLocalBounds().reduced (8);

    auto strip = area.removeFromTop (24);
    area.removeFromTop (6);
    sourcesLabel.setBounds (strip.removeFromLeft (200));
    const int chipW = strip.getWidth() / sourceChips.size();
    for (auto* chip : sourceChips)
        chip->setBounds (strip.removeFromLeft (chipW).reduced (2, 0));

    const int gap = 8, cols = 2, rows = 4;
    const int w = (area.getWidth() - gap * (cols - 1)) / cols;
    const int h = (area.getHeight() - gap * (rows - 1)) / rows;
    for (int i = 0; i < modules.size(); ++i)
        modules[i]->setBounds (area.getX() + (i % cols) * (w + gap), area.getY() + (i / cols) * (h + gap), w, h);
}
