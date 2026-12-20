#include "PluginEditor.h"

using namespace Colours_;

namespace
{
// Knobs, menus and buttons must never take keyboard focus, otherwise the
// computer keyboard stops playing notes after you touch a control.
void removeKeyboardFocus (juce::Component& c)
{
    c.setWantsKeyboardFocus (false);
    c.setMouseClickGrabsKeyboardFocus (false);
    for (auto* child : c.getChildren())
        removeKeyboardFocus (*child);
}

constexpr int editorWidth = 1180;
constexpr int editorHeight = 790;
constexpr int topBarHeight = 52;
constexpr int keyboardHeight = 78;
}

ImPoorEditor::ImPoorEditor (ImPoorProcessor& p)
    : AudioProcessorEditor (p),
      processor (p),
      master (p.apvts, "master", "MASTER"),
      oscPage (p.apvts, p.getWavetables()),
      matrixPage (p.apvts),
      fxPage (p.apvts),
      keyboard (p.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard)
{
    setLookAndFeel (&lookAndFeel);

    for (int i = 0; i < 3; ++i)
    {
        pageButtons[i].onClick = [this, i] { showPage (i); };
        addAndMakeVisible (pageButtons[i]);
    }

    prevPreset.onClick = [this] { processor.presets.step (-1); };
    nextPreset.onClick = [this] { processor.presets.step (1); };
    presetName.onClick = [this] { showPresetMenu(); };
    savePreset.onClick = [this] { savePresetDialog(); };
    presetName.setTooltip ("Browse presets");
    savePreset.setTooltip ("Save the current sound as a user preset");

    for (auto* c : std::initializer_list<juce::Component*> { &prevPreset, &nextPreset, &presetName, &savePreset, &voicesLabel, &master })
        addAndMakeVisible (c);

    voicesLabel.setJustificationType (juce::Justification::centredRight);
    voicesLabel.setColour (juce::Label::textColourId, textDim);

    addChildComponent (oscPage);
    addChildComponent (matrixPage);
    addChildComponent (fxPage);

    keyboard.setLowestVisibleKey (24);
    keyboard.setKeyWidth (16.0f);
    keyboard.setColour (juce::MidiKeyboardComponent::whiteNoteColourId, juce::Colour (0xffd9dde4));
    keyboard.setColour (juce::MidiKeyboardComponent::blackNoteColourId, juce::Colour (0xff1b1e25));
    keyboard.setColour (juce::MidiKeyboardComponent::keySeparatorLineColourId, juce::Colour (0xff7d8491));
    keyboard.setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, accent.withAlpha (0.6f));
    keyboard.setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, accent.withAlpha (0.25f));
    addAndMakeVisible (keyboard);

    // In the standalone app the on-screen keyboard plays from the computer keys, so it
    // keeps focus. Inside a DAW the keys are left to the host (e.g. FL Studio's typing keyboard).
    const bool standalone = processor.wrapperType == juce::AudioProcessor::wrapperType_Standalone;

    processor.presets.addChangeListener (this);
    changeListenerCallback (nullptr);
    showPage (0);

    setSize (editorWidth, editorHeight);
    setResizable (true, true);
    setResizeLimits (editorWidth * 3 / 4, editorHeight * 3 / 4, editorWidth * 2, editorHeight * 2);
    getConstrainer()->setFixedAspectRatio ((double) editorWidth / editorHeight);

    // Done last so it also covers the resize corner and the keyboard's octave buttons.
    removeKeyboardFocus (*this);
    keyboard.setWantsKeyboardFocus (standalone);
    keyboard.setMouseClickGrabsKeyboardFocus (standalone);
    startTimerHz (20);
}

ImPoorEditor::~ImPoorEditor()
{
    processor.presets.removeChangeListener (this);
    setLookAndFeel (nullptr);
}

void ImPoorEditor::showPage (int index)
{
    oscPage.setVisible (index == 0);
    matrixPage.setVisible (index == 1);
    fxPage.setVisible (index == 2);
    for (int i = 0; i < 3; ++i)
        pageButtons[i].setToggleState (i == index, juce::dontSendNotification);
}

void ImPoorEditor::changeListenerCallback (juce::ChangeBroadcaster*)
{
    presetName.setButtonText (processor.presets.getCurrentPresetName());
}

void ImPoorEditor::timerCallback()
{
    // Standalone: hand focus back to the on-screen keyboard unless the user is typing in a text box.
    if (keyboard.getWantsKeyboardFocus() && keyboard.isShowing() && ! keyboard.hasKeyboardFocus (true)
        && juce::ModalComponentManager::getInstance()->getNumModalComponents() == 0
        && getPeer() != nullptr && getPeer()->isFocused())
    {
        auto* focused = juce::Component::getCurrentlyFocusedComponent();
        if (focused == nullptr || dynamic_cast<juce::TextEditor*> (focused) == nullptr)
            keyboard.grabKeyboardFocus();
    }

    voicesLabel.setText ("VOICES " + juce::String (processor.getActiveVoiceCount()), juce::dontSendNotification);

    const float level = processor.getOutputLevel();
    meterLevel = juce::jmax (level, meterLevel * 0.85f);
    const float scale = (float) getWidth() / (float) editorWidth;
    repaint (meterArea.toFloat().transformedBy (juce::AffineTransform::scale (scale)).getSmallestIntegerContainer().expanded (2));
}

void ImPoorEditor::showPresetMenu()
{
    juce::PopupMenu menu;
    const auto& factory = getFactoryPresets();

    juce::StringArray categories;
    for (const auto& p : factory)
        categories.addIfNotAlreadyThere (p.category);

    for (const auto& category : categories)
    {
        juce::PopupMenu sub;
        for (int i = 0; i < (int) factory.size(); ++i)
            if (factory[(size_t) i].category == category)
                sub.addItem (1 + i, factory[(size_t) i].name, true, processor.presets.getCurrentFactoryIndex() == i);
        menu.addSubMenu (category, sub);
    }

    const auto userPresets = processor.presets.getUserPresets();
    juce::PopupMenu userMenu;
    for (int i = 0; i < userPresets.size(); ++i)
        userMenu.addItem (10000 + i, userPresets[i].getFileNameWithoutExtension());
    menu.addSeparator();
    menu.addSubMenu ("User", userMenu, ! userPresets.isEmpty());
    menu.addSeparator();
    menu.addItem (20000, "Save preset...");
    menu.addItem (20001, "Open preset folder");

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&presetName),
                        [this, userPresets] (int result)
                        {
                            if (result <= 0) return;
                            if (result < 10000)       processor.presets.loadFactoryPreset (result - 1);
                            else if (result < 20000)  processor.presets.loadUserPreset (userPresets[result - 10000]);
                            else if (result == 20000) savePresetDialog();
                            else if (result == 20001)
                            {
                                auto folder = PresetManager::getUserPresetFolder();
                                folder.createDirectory();
                                folder.revealToUser();
                            }
                        });
}

void ImPoorEditor::savePresetDialog()
{
    auto* window = new juce::AlertWindow ("Save preset", "Name your preset:", juce::MessageBoxIconType::NoIcon, this);
    window->addTextEditor ("name", processor.presets.getCurrentPresetName());
    window->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    window->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));

    juce::Component::SafePointer<ImPoorEditor> safeThis (this);
    window->enterModalState (true, juce::ModalCallbackFunction::create ([safeThis, window] (int result)
    {
        if (result == 1 && safeThis != nullptr)
            safeThis->processor.presets.saveUserPreset (window->getTextEditorContents ("name"));
    }), true);
}

void ImPoorEditor::paint (juce::Graphics& g)
{
    g.fillAll (background);

    const float scale = (float) getWidth() / (float) editorWidth;
    g.addTransform (juce::AffineTransform::scale (scale));

    // Top bar
    auto bar = juce::Rectangle<int> (0, 0, editorWidth, topBarHeight);
    g.setGradientFill (juce::ColourGradient (Colours_::header, 0, 0, background, 0, (float) topBarHeight, false));
    g.fillRect (bar);
    g.setColour (panelEdge);
    g.drawHorizontalLine (topBarHeight - 1, 0.0f, (float) editorWidth);

    g.setFont (ImPoorLookAndFeel::font (26.0f, true));
    g.setColour (accent);
    g.drawText ("Im", 16, 0, 40, topBarHeight, juce::Justification::centredLeft);
    g.setColour (Colours_::text);
    g.drawText ("Poor", 48, 0, 70, topBarHeight, juce::Justification::centredLeft);
    g.setFont (ImPoorLookAndFeel::font (10.0f));
    g.setColour (textDim);
    g.drawText ("WAVETABLE SYNTH", 112, 0, 110, topBarHeight, juce::Justification::centredLeft);

    // Output meter
    g.setColour (Colours_::knobBody);
    g.fillRoundedRectangle (meterArea.toFloat(), 3.0f);
    const float level = juce::jlimit (0.0f, 1.0f, meterLevel);
    auto filled = meterArea.toFloat().reduced (2.0f);
    filled = filled.withTrimmedTop (filled.getHeight() * (1.0f - level));
    g.setColour (level > 0.95f ? juce::Colours::red : accent);
    g.fillRoundedRectangle (filled, 2.0f);
}

void ImPoorEditor::resized()
{
    // Everything is laid out at the base size and scaled as a whole.
    const float scale = (float) getWidth() / (float) editorWidth;
    const auto transform = juce::AffineTransform::scale (scale);

    for (auto* c : getChildren())
        if (c != &tooltips)
            c->setTransform (transform);

    auto area = juce::Rectangle<int> (0, 0, editorWidth, editorHeight);
    auto bar = area.removeFromTop (topBarHeight).reduced (12, 10);

    bar.removeFromLeft (220);
    for (auto& b : pageButtons)
    {
        b.setBounds (bar.removeFromLeft (78));
        bar.removeFromLeft (4);
    }

    bar.removeFromLeft (30);
    prevPreset.setBounds (bar.removeFromLeft (28));
    bar.removeFromLeft (4);
    presetName.setBounds (bar.removeFromLeft (260));
    bar.removeFromLeft (4);
    nextPreset.setBounds (bar.removeFromLeft (28));
    bar.removeFromLeft (8);
    savePreset.setBounds (bar.removeFromLeft (60));

    auto right = bar.removeFromRight (240);
    meterArea = right.removeFromRight (10).expanded (0, 4);
    right.removeFromRight (6);
    master.setBounds (right.removeFromRight (60).expanded (0, 8));
    voicesLabel.setBounds (right);

    keyboard.setBounds (area.removeFromBottom (keyboardHeight));
    oscPage.setBounds (area);
    matrixPage.setBounds (area);
    fxPage.setBounds (area);
}
