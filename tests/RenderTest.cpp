// Offline check of every factory preset: plays a few notes, then reports level,
// broken samples (NaN/inf) and CPU load. Optionally writes a WAV per preset.
//
//   ImPoorRenderTest [output-folder]

#include <juce_audio_formats/juce_audio_formats.h>
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "KnobTest.h"

namespace
{
constexpr double testSampleRate = 48000.0;
constexpr int testBlockSize = 512;

struct Result
{
    float peak = 0.0f, rms = 0.0f;
    bool broken = false;
    double cpuPercent = 0.0;
};

Result renderPreset (ImPoorProcessor& proc, int index, juce::AudioBuffer<float>& out, bool calibrate)
{
    proc.presets.loadFactoryPreset (index);
    if (calibrate)
        if (auto* m = proc.apvts.getParameter ("master"))
            m->setValueNotifyingHost (m->convertTo0to1 (0.1f));
    proc.prepareToPlay (testSampleRate, testBlockSize);   // also clears voices and effect tails

    const auto& preset = getFactoryPresets()[(size_t) index];
    const bool isMono = std::any_of (preset.values.begin(), preset.values.end(),
                                     [] (const auto& v) { return v.first == "poly" && v.second <= 1.0f; });
    const bool isSlow = preset.category == "Pad" || preset.category == "FX";

    const int totalSamples = (int) (testSampleRate * (isSlow ? 5.0 : 3.0));
    const int noteOffAt = (int) (testSampleRate * (isSlow ? 3.0 : 1.5));
    const std::vector<int> notes = isMono ? std::vector<int> { 48 }
                                          : (preset.category == "Bass" ? std::vector<int> { 36 } : std::vector<int> { 60, 64, 67, 71 });

    out.setSize (2, totalSamples);
    out.clear();

    juce::AudioBuffer<float> block (2, testBlockSize);
    double busySeconds = 0.0;
    Result r;

    for (int pos = 0; pos < totalSamples; pos += testBlockSize)
    {
        const int n = juce::jmin (testBlockSize, totalSamples - pos);
        block.setSize (2, n, false, false, true);

        juce::MidiBuffer midi;
        if (pos == 0)
            for (int note : notes)
                midi.addEvent (juce::MidiMessage::noteOn (1, note, (juce::uint8) 100), 0);
        if (pos <= noteOffAt && noteOffAt < pos + n)
            for (int note : notes)
                midi.addEvent (juce::MidiMessage::noteOff (1, note), noteOffAt - pos);

        const auto start = juce::Time::getHighResolutionTicks();
        proc.processBlock (block, midi);
        busySeconds += juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - start);

        for (int ch = 0; ch < 2; ++ch)
            out.copyFrom (ch, pos, block, ch, 0, n);
    }

    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < totalSamples; ++i)
            if (! std::isfinite (out.getSample (ch, i)))
                r.broken = true;

    r.peak = out.getMagnitude (0, totalSamples);
    r.rms = 0.5f * (out.getRMSLevel (0, 0, totalSamples) + out.getRMSLevel (1, 0, totalSamples));
    r.cpuPercent = 100.0 * busySeconds / (totalSamples / testSampleRate);
    return r;
}
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI juce;

    juce::File outFolder;
    bool calibrate = false, knobs = false;
    for (int a = 1; a < argc; ++a)
    {
        const juce::String arg (argv[a]);
        if (arg == "--calibrate")
            calibrate = true;
        else if (arg == "--knobs")
            knobs = true;
        else
        {
            outFolder = juce::File::getCurrentWorkingDirectory().getChildFile (arg);
            outFolder.createDirectory();
        }
    }

    // The processor is large (voice buffers), so keep it on the heap like a host would.
    auto procPtr = std::make_unique<ImPoorProcessor>();
    auto& proc = *procPtr;
    proc.setPlayConfigDetails (0, 2, testSampleRate, testBlockSize);

    if (knobs)
    {
        const int knobFailures = KnobTest::run (proc);
        std::printf ("%d failure(s)\n", knobFailures);
        return knobFailures == 0 ? 0 : 1;
    }

    juce::WavAudioFormat wav;
    int failures = 0;
    const auto& presets = getFactoryPresets();

    std::printf ("%-24s %-9s %8s %8s %7s  %s\n", "Preset", "Category", "Peak dB", "RMS dB", "CPU %", "Status");

    for (int i = 0; i < (int) presets.size(); ++i)
    {
        juce::AudioBuffer<float> audio;
        const auto r = renderPreset (proc, i, audio, calibrate);

        const float peakDb = juce::Decibels::gainToDecibels (r.peak, -120.0f);
        const float rmsDb = juce::Decibels::gainToDecibels (r.rms, -120.0f);

        juce::String status = "ok";
        if (r.broken)            status = "FAIL: NaN/inf";
        else if (peakDb < -50.0f) status = "FAIL: silent";
        else if (r.peak >= 1.99f) status = "FAIL: hitting safety clip";
        else if (peakDb > 0.0f)   status = "warn: over 0 dBFS";
        else if (rmsDb < -40.0f)  status = "warn: very quiet";

        if (status.startsWith ("FAIL"))
            ++failures;

        if (calibrate)
        {
            // Master value that would put this test pattern's peak at -4 dBFS.
            const float suggested = juce::jlimit (0.15f, 1.25f, 0.1f * juce::Decibels::decibelsToGain (-4.0f - peakDb));
            std::printf ("CAL|%s|%.2f\n", presets[(size_t) i].name.toRawUTF8(), suggested);
            continue;
        }

        std::printf ("%-24s %-9s %8.1f %8.1f %7.1f  %s\n", presets[(size_t) i].name.toRawUTF8(), presets[(size_t) i].category.toRawUTF8(),
                     peakDb, rmsDb, r.cpuPercent, status.toRawUTF8());

        if (outFolder != juce::File())
        {
            std::unique_ptr<juce::OutputStream> stream = std::make_unique<juce::FileOutputStream> (
                outFolder.getChildFile (juce::String (i).paddedLeft ('0', 2) + " " + juce::File::createLegalFileName (presets[(size_t) i].name) + ".wav"));
            if (auto* fos = dynamic_cast<juce::FileOutputStream*> (stream.get()))
                fos->setPosition (0), fos->truncate();

            if (auto writer = wav.createWriterFor (stream, juce::AudioFormatWriterOptions().withSampleRate (testSampleRate)
                                                                                         .withNumChannels (2)
                                                                                         .withBitsPerSample (24)))
                writer->writeFromAudioSampleBuffer (audio, 0, audio.getNumSamples());
        }
    }

    // State round trip: save, change, restore, compare.
    {
        proc.presets.loadFactoryPreset (5);
        juce::MemoryBlock state;
        proc.getStateInformation (state);
        auto snapshot = [&proc]
        {
            juce::Array<float> values;
            for (auto* p : proc.getParameters())
                values.add (p->getValue());
            return values;
        };
        const auto before = snapshot();
        proc.presets.loadFactoryPreset (0);
        proc.setStateInformation (state.getData(), (int) state.getSize());
        const bool same = snapshot() == before && proc.presets.getCurrentPresetName() == getFactoryPresets()[5].name;
        std::printf ("\nState save/restore: %s\n", same ? "ok" : "FAIL");
        failures += same ? 0 : 1;
    }

    // Screenshots of each editor page (for checking the layout without a DAW).
    if (outFolder != juce::File())
    {
        proc.presets.loadFactoryPreset (2);
        std::unique_ptr<juce::AudioProcessorEditor> editor (proc.createEditor());
        if (auto* ed = dynamic_cast<ImPoorEditor*> (editor.get()))
        {
            const char* names[] { "osc", "matrix", "fx" };
            for (int page = 0; page < 3; ++page)
            {
                ed->showPage (page);
                const auto image = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
                juce::FileOutputStream png (outFolder.getChildFile (juce::String ("screenshot-") + names[page] + ".png"));
                png.setPosition (0);
                png.truncate();
                juce::PNGImageFormat().writeImageToStream (image, png);
            }
        }
        editor.reset();

        // A screenshot with some drag-and-drop modulation on the knobs.
        proc.presets.loadFactoryPreset (0);
        editor.reset (proc.createEditor());
        if (auto* ed = dynamic_cast<ImPoorEditor*> (editor.get()))
        {
            std::vector<Knob*> editorKnobs;
            KnobTest::findAll (*ed, editorKnobs);
            auto drop = [&editorKnobs] (const char* id, Params::ModSource source)
            {
                for (auto* k : editorKnobs)
                    if (k->getComponentID() == id)
                        k->itemDropped ({ juce::var ("impoor-mod-source:" + juce::String ((int) source)), nullptr, {} });
            };
            proc.apvts.getParameter ("filter_on")->setValueNotifyingHost (1.0f);
            proc.apvts.getParameter ("filter_cutoff")->setValueNotifyingHost (0.45f);
            drop ("filter_cutoff", Params::ModSource::env2);
            drop ("filter_cutoff", Params::ModSource::lfo1);
            drop ("oscA_pos", Params::ModSource::lfo1);
            drop ("oscA_semi", Params::ModSource::env2);
            drop ("sub_level", Params::ModSource::macro1);
            drop ("filter_reso", Params::ModSource::macro2);
            ed->showPage (0);
            const auto image = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
            juce::FileOutputStream png (outFolder.getChildFile ("screenshot-modulation.png"));
            png.setPosition (0);
            png.truncate();
            juce::PNGImageFormat().writeImageToStream (image, png);
        }
        editor.reset();
        proc.presets.loadFactoryPreset (0);
    }

    std::printf ("%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
