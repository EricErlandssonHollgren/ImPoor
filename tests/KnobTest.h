#pragma once

// Knob test: for every parameter, set up a patch where that parameter should be
// audible, render it at three positions (0%, 50%, 100%) and check the audio changes.
// Also checks that every parameter has a control in the editor and that no control
// can take keyboard focus (which would stop the computer keyboard playing notes).

#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <set>

namespace KnobTest
{
using Settings = std::vector<std::pair<juce::String, float>>;   // plain values

struct Context
{
    Settings settings;
    std::vector<int> notes { 72 };
    bool overlapPattern = false;   // two overlapping notes (mono, legato, glide)
    bool pitchBend = false;
    int velocity = 100;
};

inline void modRoute (Settings& s, int slot, Params::ModSource src, Params::ModDest dst, float amount)
{
    s.push_back ({ Params::mod (slot, "src"), (float) (int) src });
    s.push_back ({ Params::mod (slot, "dst"), (float) (int) dst });
    s.push_back ({ Params::mod (slot, "amt"), amount });
}

inline void filterOn (Settings& s, float cutoff)
{
    s.push_back ({ "filter_on", 1.0f });
    s.push_back ({ "filter_cutoff", cutoff });
    s.push_back ({ "filter_reso", 0.3f });
}

// The patch that makes `id` audible.
inline Context contextFor (const juce::String& id)
{
    Context c;
    auto& s = c.settings;
    auto has = [&id] (const char* t) { return id.contains (t); };

    if (id.startsWith ("oscA_") || id.startsWith ("oscB_"))
    {
        const auto p = id.substring (0, 5);
        if (p == "oscB_") s.push_back ({ "oscB_on", 1.0f });
        if (has ("detune") || has ("blend") || has ("width")) s.push_back ({ p + "unison", 5.0f });
        if (has ("_phase"))   s.push_back ({ p + "rand", 0.0f });
        if (has ("warpAmt"))  s.push_back ({ p + "warp", (float) (int) Params::Warp::bendPlus });
        if (has ("_warp") && ! has ("warpAmt")) { s.push_back ({ p + "warpAmt", 0.6f }); s.push_back ({ "oscB_on", 1.0f }); }
    }
    else if (id.startsWith ("sub_"))   s.push_back ({ "sub_on", 1.0f });
    else if (id.startsWith ("noise_")) s.push_back ({ "noise_on", 1.0f });
    else if (id.startsWith ("filter_"))
    {
        filterOn (s, 800.0f);
        if (has ("routeB"))     s.push_back ({ "oscB_on", 1.0f });
        if (has ("routeSub"))   s.push_back ({ "sub_on", 1.0f });
        if (has ("routeNoise")) s.push_back ({ "noise_on", 1.0f });
    }
    else if (id.startsWith ("env1_"))
    {
        s.push_back ({ "env1_decay", 0.3f });
        s.push_back ({ "env1_sustain", 0.4f });
    }
    else if (id.startsWith ("env"))
    {
        const int n = id.substring (3, 4).getIntValue();   // 2..4
        filterOn (s, 300.0f);
        modRoute (s, 0, (Params::ModSource) ((int) Params::ModSource::env2 + n - 2), Params::ModDest::filterCutoff, 0.6f);
        s.push_back ({ Params::env (n - 1, "decay"), 0.3f });
        s.push_back ({ Params::env (n - 1, "sustain"), 0.3f });
    }
    else if (id.startsWith ("lfo"))
    {
        const int n = id.substring (3, 4).getIntValue() - 1;
        filterOn (s, 500.0f);
        modRoute (s, 0, (Params::ModSource) ((int) Params::ModSource::lfo1 + n), Params::ModDest::filterCutoff, 0.6f);
        if (has ("_div"))    s.push_back ({ Params::lfo (n, "sync"), 1.0f });
        if (has ("_sync"))   s.push_back ({ Params::lfo (n, "rate"), 5.0f });   // differs from the synced 1/4 = 2 Hz
        if (has ("_smooth")) s.push_back ({ Params::lfo (n, "shape"), (float) (int) Params::LfoShape::square });
    }
    else if (id.startsWith ("macro"))
    {
        const int n = id.substring (5).getIntValue() - 1;
        filterOn (s, 300.0f);
        modRoute (s, 0, (Params::ModSource) ((int) Params::ModSource::macro1 + n), Params::ModDest::filterCutoff, 0.6f);
    }
    else if (id.startsWith ("mod"))
    {
        const int slot = id.fromFirstOccurrenceOf ("mod", false, false).getIntValue() - 1;
        filterOn (s, 500.0f);
        if (! has ("_src")) s.push_back ({ Params::mod (slot, "src"), (float) (int) Params::ModSource::lfo1 });
        if (! has ("_dst")) s.push_back ({ Params::mod (slot, "dst"), (float) (int) Params::ModDest::filterCutoff });
        if (! has ("_amt")) s.push_back ({ Params::mod (slot, "amt"), 0.6f });
    }
    else if (id == "poly")       c.notes = { 60, 64, 67, 71 };
    else if (id == "legato" || id == "glide")
    {
        s.push_back ({ "poly", 1.0f });
        s.push_back ({ "env1_attack", 0.15f });
        c.overlapPattern = true;
    }
    else if (id == "bend_range") c.pitchBend = true;
    else if (id == "vel_sens")   c.velocity = 40;
    else
    {
        // Effects: turn the module on and make its controls matter.
        const auto module = id.upToFirstOccurrenceOf ("_", false, false);
        s.push_back ({ module + "_on", 1.0f });
        if (module == "dist")   s.push_back ({ "dist_drive", 0.6f });
        if (module == "delay")  { s.push_back ({ "delay_mix", 0.5f }); s.push_back ({ "delay_sync", has ("_div") ? 1.0f : 0.0f });
                                  s.push_back ({ "delay_time", 200.0f }); }   // differs from the synced 1/8D = 375 ms
        if (module == "comp")   s.push_back ({ "comp_threshold", -30.0f });
        if (module == "eq")     for (auto g : { "eq_lowGain", "eq_midGain", "eq_highGain" }) s.push_back ({ g, 9.0f });
    }
    return c;
}

inline void render (ImPoorProcessor& proc, const Context& c, juce::AudioBuffer<float>& out)
{
    constexpr double sr = 48000.0;
    constexpr int block = 256;
    proc.prepareToPlay (sr, block);

    const int total = (int) (sr * 1.6);
    out.setSize (2, total);
    juce::AudioBuffer<float> buf (2, block);

    struct Event { int at; juce::MidiMessage msg; };
    std::vector<Event> events;
    if (c.pitchBend)
        events.push_back ({ 0, juce::MidiMessage::pitchWheel (1, 16383) });
    if (c.overlapPattern)
    {
        events.push_back ({ 0, juce::MidiMessage::noteOn (1, 60, (juce::uint8) c.velocity) });
        events.push_back ({ (int) (sr * 0.3), juce::MidiMessage::noteOn (1, 67, (juce::uint8) c.velocity) });
        events.push_back ({ (int) (sr * 0.5), juce::MidiMessage::noteOff (1, 60) });
        events.push_back ({ (int) (sr * 0.8), juce::MidiMessage::noteOff (1, 67) });
    }
    else
    {
        for (int n : c.notes) events.push_back ({ 0, juce::MidiMessage::noteOn (1, n, (juce::uint8) c.velocity) });
        for (int n : c.notes) events.push_back ({ (int) (sr * 0.8), juce::MidiMessage::noteOff (1, n) });
    }

    for (int pos = 0; pos < total; pos += block)
    {
        const int n = juce::jmin (block, total - pos);
        buf.setSize (2, n, false, false, true);
        juce::MidiBuffer midi;
        for (const auto& e : events)
            if (e.at >= pos && e.at < pos + n)
                midi.addEvent (e.msg, e.at - pos);
        proc.processBlock (buf, midi);
        for (int ch = 0; ch < 2; ++ch)
            out.copyFrom (ch, pos, buf, ch, 0, n);
    }
}

inline double rms (const juce::AudioBuffer<float>& b)
{
    double sum = 0.0;
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < b.getNumSamples(); ++i)
            sum += (double) b.getSample (ch, i) * b.getSample (ch, i);
    return std::sqrt (sum / (2.0 * b.getNumSamples()));
}

inline double diffRms (const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b)
{
    double sum = 0.0;
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < a.getNumSamples(); ++i)
        {
            const double d = (double) a.getSample (ch, i) - b.getSample (ch, i);
            sum += d * d;
        }
    return std::sqrt (sum / (2.0 * a.getNumSamples()));
}

inline void collectControls (juce::Component& c, juce::StringArray& ids, juce::StringArray& focusable)
{
    if (c.getComponentID().isNotEmpty())
        ids.addIfNotAlreadyThere (c.getComponentID());

    if (c.getWantsKeyboardFocus() || c.getMouseClickGrabsKeyboardFocus())
        if (dynamic_cast<juce::MidiKeyboardComponent*> (&c) == nullptr || c.getWantsKeyboardFocus())
            focusable.add (juce::String (typeid (c).name()) + " '" + c.getComponentID() + c.getName() + "'");

    for (auto* child : c.getChildren())
        collectControls (*child, ids, focusable);
}

inline juce::String paramForDest (Params::ModDest d)
{
    if (d == Params::ModDest::oscAPitch) return Params::osc (0, "semi");
    if (d == Params::ModDest::oscBPitch) return Params::osc (1, "semi");
    return Params::modDestParamID (d);
}

inline void applySettings (ImPoorProcessor& proc, const Settings& settings)
{
    for (const auto& [sid, value] : settings)
        if (auto* sp = proc.apvts.getParameter (sid))
            sp->setValueNotifyingHost (sp->convertTo0to1 (value));
}

// Every modulation destination: routing Macro 1 to it must change the sound.
inline std::vector<juce::String> testDestinations (ImPoorProcessor& proc)
{
    std::vector<juce::String> dead;
    for (int d = 1; d < (int) Params::ModDest::count; ++d)
    {
        const auto dest = (Params::ModDest) d;
        const auto id = paramForDest (dest);
        const auto ctx = contextFor (id);
        juce::AudioBuffer<float> plain, modulated;

        proc.presets.loadFactoryPreset (0);
        applySettings (proc, ctx.settings);
        render (proc, ctx, plain);

        proc.presets.loadFactoryPreset (0);
        applySettings (proc, ctx.settings);
        const float base = proc.apvts.getParameter (id)->getValue();
        Settings route;
        modRoute (route, Params::numModSlots - 1, Params::ModSource::macro1, dest, base > 0.5f ? -0.5f : 0.5f);
        route.push_back ({ Params::macro (0), 1.0f });
        applySettings (proc, route);
        render (proc, ctx, modulated);

        const double level = juce::jmax (rms (plain), rms (modulated));
        const double changeDb = juce::Decibels::gainToDecibels (diffRms (plain, modulated) / juce::jmax (level, 1.0e-12), -200.0);
        if (changeDb < -60.0)
            dead.push_back (Params::modDestNames()[d] + " (" + juce::String (changeDb, 1) + " dB)");
    }
    return dead;
}

template <typename T>
void findAll (juce::Component& c, std::vector<T*>& out)
{
    if (auto* t = dynamic_cast<T*> (&c))
        out.push_back (t);
    for (auto* child : c.getChildren())
        findAll (*child, out);
}

// Drag and drop: dropping a source on every modulatable knob fills in a matrix slot.
inline std::vector<juce::String> testDragAndDrop (ImPoorProcessor& proc)
{
    std::vector<juce::String> problems;
    std::unique_ptr<juce::AudioProcessorEditor> editor (proc.createEditor());

    std::vector<Knob*> knobs;
    std::vector<ModSourceTab*> tabs;
    std::vector<ModHandle*> handles;
    findAll (*editor, knobs);
    findAll (*editor, tabs);
    findAll (*editor, handles);

    if (tabs.size() != 20)   problems.push_back ("expected 20 draggable sources (8 tabs, 12 FX-page chips), found " + juce::String ((int) tabs.size()));
    if (handles.size() != 4) problems.push_back ("expected 4 macro drag handles, found " + juce::String ((int) handles.size()));
    if (juce::DragAndDropContainer::findParentDragContainerFor (tabs.empty() ? (juce::Component*) editor.get() : tabs.front()) == nullptr)
        problems.push_back ("editor is not a drag-and-drop container");

    std::vector<juce::ComboBox*> boxes;
    findAll (*editor, boxes);
    for (auto* b : boxes)
        if (b->getComponentID() == Params::mod (0, "dst") && b->getNumItems() != (int) Params::ModDest::count)
            problems.push_back ("matrix destination menu has " + juce::String (b->getNumItems()) + " items");

    std::set<int> covered;
    auto* src0 = proc.apvts.getParameter (Params::mod (0, "src"));
    auto* dst0 = proc.apvts.getParameter (Params::mod (0, "dst"));
    auto* amt0 = proc.apvts.getParameter (Params::mod (0, "amt"));
    auto value = [] (juce::RangedAudioParameter* p) { return p->convertFrom0to1 (p->getValue()); };

    for (auto* knob : knobs)
    {
        if (knob->getModDest() == Params::ModDest::none)
            continue;

        proc.presets.loadFactoryPreset (0);
        const int source = (int) Params::ModSource::lfo2;
        const juce::DragAndDropTarget::SourceDetails details (juce::var ("impoor-mod-source:" + juce::String (source)), nullptr, {});
        if (! knob->isInterestedInDragSource (details))
        {
            problems.push_back (knob->getComponentID() + ": refuses the drop");
            continue;
        }
        knob->itemDropped (details);

        if (juce::roundToInt (value (src0)) != source || juce::roundToInt (value (dst0)) != (int) knob->getModDest()
            || std::abs (value (amt0) - 0.35f) > 0.01f)
            problems.push_back (knob->getComponentID() + ": drop did not fill in slot 1 correctly");
        else
            covered.insert ((int) knob->getModDest());

        // Dropping the same source again must not use a second slot.
        knob->itemDropped (details);
        if (juce::roundToInt (value (proc.apvts.getParameter (Params::mod (1, "src")))) != 0)
            problems.push_back (knob->getComponentID() + ": a second drop of the same source used another slot");
    }

    for (int d = 1; d < (int) Params::ModDest::count; ++d)
        if (covered.count (d) == 0)
            problems.push_back ("no knob to drop on for destination " + Params::modDestNames()[d]);

    // A non-modulation drag must be ignored.
    if (! knobs.empty() && knobs.front()->isInterestedInDragSource ({ juce::var ("something else"), nullptr, {} }))
        problems.push_back ("knobs accept unrelated drags");

    proc.presets.loadFactoryPreset (0);
    return problems;
}

inline int run (ImPoorProcessor& proc)
{
    int failures = 0;
    std::vector<juce::String> noEffect, silent, noControl;

    // ---- Every parameter changes the sound --------------------------------------
    for (auto* p : proc.getParameters())
    {
        auto* param = dynamic_cast<juce::RangedAudioParameter*> (p);
        if (param == nullptr)
            continue;

        const auto id = param->getParameterID();
        const auto ctx = contextFor (id);

        std::vector<float> positions { 0.0f, 0.5f, 1.0f };
        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (param))
        {
            positions.clear();
            for (int k = 0; k < choice->choices.size(); ++k)
                positions.push_back (choice->convertTo0to1 ((float) k));
        }

        std::vector<juce::AudioBuffer<float>> results (positions.size());
        for (size_t k = 0; k < positions.size(); ++k)
        {
            proc.presets.loadFactoryPreset (0);
            for (const auto& [sid, value] : ctx.settings)
                if (auto* sp = proc.apvts.getParameter (sid))
                    sp->setValueNotifyingHost (sp->convertTo0to1 (value));
            param->setValueNotifyingHost (positions[k]);
            render (proc, ctx, results[k]);
        }

        double level = 0.0, change = 0.0;
        for (size_t a = 0; a < results.size(); ++a)
        {
            level = juce::jmax (level, rms (results[a]));
            if (a > 0)
                change = juce::jmax (change, diffRms (results[0], results[a]));
        }

        // Menus: list individual options that sound identical to the first option.
        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (param))
            for (size_t a = 1; a < results.size(); ++a)
                if (juce::Decibels::gainToDecibels (diffRms (results[0], results[a]) / juce::jmax (level, 1.0e-12), -200.0) < -60.0)
                    std::printf ("  info: %s option '%s' sounds the same as '%s'\n", id.toRawUTF8(),
                                 choice->choices[(int) a].toRawUTF8(), choice->choices[0].toRawUTF8());

        const double changeDb = juce::Decibels::gainToDecibels (change / juce::jmax (level, 1.0e-12), -200.0);
        if (level < 1.0e-5)        silent.push_back (id);
        else if (changeDb < -60.0) noEffect.push_back (id + " (" + juce::String (changeDb, 1) + " dB)");
    }

    // ---- Every parameter has a control; no control takes keyboard focus -----------
    juce::StringArray ids, focusable;
    {
        std::unique_ptr<juce::AudioProcessorEditor> editor (proc.createEditor());
        collectControls (*editor, ids, focusable);
    }
    for (auto* p : proc.getParameters())
        if (auto* param = dynamic_cast<juce::RangedAudioParameter*> (p))
            if (! ids.contains (param->getParameterID()))
                noControl.push_back (param->getParameterID());

    std::printf ("Parameters tested: %d\n", proc.getParameters().size());
    auto report = [&failures] (const char* title, const auto& list)
    {
        std::printf ("%s: %d\n", title, (int) list.size());
        for (const auto& s : list)
            std::printf ("    %s\n", juce::String (s).toRawUTF8());
        failures += (int) list.size();
    };
    report ("No audible effect", noEffect);
    report ("Silent test patch", silent);
    report ("No control in the editor", noControl);
    report ("Controls that take keyboard focus", focusable);
    report ("Modulation destinations with no audible effect", testDestinations (proc));
    report ("Drag-and-drop problems", testDragAndDrop (proc));
    return failures;
}
}
