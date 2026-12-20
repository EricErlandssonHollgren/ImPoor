# ImPoor

A free wavetable synthesizer for Windows, as a VST3 plugin and a standalone app, built with
[JUCE](https://juce.com). Lots of knobs, lots of sounds, and drag-and-drop modulation.

For all people who are like me and dont want to spend 1000000$ on VSTs

![ImPoor oscillator page](docs/screenshot-osc.png)

## Download

Get the latest zip from the [Releases](../../releases) page. It contains:

- `ImPoor.vst3`: the plugin, for FL Studio and other VST3 hosts
- `ImPoor.exe`: the standalone app, which you can play without a DAW

Check the download against the SHA-256 checksum listed on the release (see [SECURITY.md](SECURITY.md)).

### Installing in FL Studio

1. Close FL Studio.
2. Copy the whole `ImPoor.vst3` folder into `C:\Program Files\Common Files\VST3`
   (needs administrator rights). Copy the folder itself, not what's inside it.
3. Start FL Studio, open **Options > Manage plugins**, click **Find plugins**, then tick ImPoor.
4. Add it to a channel from the plugin database (Generators).

When you update, close FL Studio and replace the `ImPoor.vst3` folder. No rescan is needed.

## Features

- **2 wavetable oscillators** with 32 built-in wavetables (basic shapes, PWM, additive, FM, formant/vowel,
  resonant sweeps, digital, chiptune, spectral and more), each morphable across 32 frames
- **Unison** up to 16 voices per oscillator with detune, blend, stereo width, phase and random phase
- **Warp modes**: sync, bend +/-, PWM, mirror, asym, quantize, FM / AM / RM from the other oscillator
- **Sub oscillator** (sine, triangle, saw, square) and **noise** (white, pink, brown, digital, crackle)
- **Filter** with 12 types: LP/HP/BP 12 & 24 dB, notch, peak, dirty LP, comb +/- and a vowel formant filter;
  drive, mix, keytracking and per-source routing
- **4 envelopes** (AHDSR, env 1 drives the amp) and **4 LFOs** (7 shapes, tempo sync, free/retrig/one-shot)
- **16-slot modulation matrix**: envelopes, LFOs, velocity, note, mod wheel, aftertouch, random and
  4 macros to 85 destinations (oscillators, filter, envelope times, LFO rates, every effect knob
  and master volume)
- **Drag-and-drop modulation**: drag an LFO or ENV tab, a macro's handle, or a source chip on the
  FX page onto a knob (see below)
- **Effects**: distortion (6 types), flanger, phaser, chorus, delay (synced, ping-pong), compressor,
  3-band EQ and reverb
- Polyphony up to 32 voices, mono/legato with glide, pitch bend range, velocity sensitivity
- **56 factory presets** (bass, lead, pad, pluck, keys, FX, sequence) and user preset saving
- Works fully offline: no web access, no analytics, no copy protection

## Modulating a knob

Example: a wobble bass from LFO 1 on the filter cutoff.

1. Turn the **FILTER** on (the small square next to its name) and set **CUTOFF** to about the middle.
2. Press and hold on the **LFO 1** tab, drag it onto the **CUTOFF** knob (it glows white) and let go.
3. A violet ring appears around the knob: that's how far LFO 1 moves it. Play a note and the white
   dot shows where the cutoff is right now.
4. Drag the **ring** (the outer edge of the knob) up or down to change the depth. Hold **Shift** for
   fine steps. Dragging the middle of the knob still sets the knob itself.
5. Turn the LFO's **RATE**, or tick **SYNC** and pick 1/8 to follow the song tempo.
6. To remove it, double-click the ring or right-click the knob and pick **Remove**.

The same works with the **ENV** tabs, the pink **+** above each macro, and the source chips along the
top of the FX page. Every link also shows up on the **MATRIX** page, where you can edit it by hand.

![Modulation rings on the oscillator and filter knobs](docs/screenshot-modulation.png)

![FX page with the modulation source chips](docs/screenshot-fx.png)

## Building from source (Windows)

Requirements: Visual Studio 2022 or 2026 with **Desktop development with C++** (includes CMake) and Git.

```powershell
git clone --recurse-submodules https://github.com/EricErlandssonHollgren/ImPoor.git
cd ImPoor
cmake -S . -B build -G "Visual Studio 18 2026" -A x64
cmake --build build --config Release
```

If you cloned without `--recurse-submodules`, run `git submodule update --init` first.
Use `-G "Visual Studio 17 2022"` for Visual Studio 2022. Run the commands from a
"Developer PowerShell for VS" so `cmake` is on your PATH.

Build output:

- Plugin: `build/ImPoor_artefacts/Release/VST3/ImPoor.vst3`
- Standalone app: `build/ImPoor_artefacts/Release/Standalone/ImPoor.exe`

## Testing

`ImPoorRenderTest` plays every factory preset offline and checks for silence, invalid samples,
over-loud output and CPU load, and checks that the plugin state saves and restores:

```powershell
.\build\ImPoorRenderTest_artefacts\Release\ImPoorRenderTest.exe build\renders
```

With a folder argument it also writes a WAV file per preset and screenshots of the interface.

`--knobs` runs the knob test instead: for every parameter it sets up a patch where that knob
should be audible, renders it at several positions and checks the sound changes. It also checks
that every parameter has a control on screen, that no control can take keyboard focus
(so the computer keyboard keeps playing notes after you touch a knob), that every modulation
destination changes the sound, and that dropping a source on each knob fills in the matrix:

```powershell
.\build\ImPoorRenderTest_artefacts\Release\ImPoorRenderTest.exe --knobs
```

## Project layout

```
Source/
  Parameters.*        all parameters and choice lists
  Presets.*           factory presets and user preset manager
  PluginProcessor.*   audio processor
  PluginEditor.*      main window
  dsp/                wavetables, voices, filter, synth engine, effects
  gui/                look and feel, knobs, panels, displays and drag-and-drop modulation
tests/                offline preset, knob and modulation tests
external/JUCE         JUCE framework (git submodule, pinned to 9.0.7)
docs/                 screenshots
```

## License

ImPoor's own source code is released under the [MIT License](LICENSE).

ImPoor is built on the [JUCE framework](https://github.com/juce-framework/JUCE), which is
dual-licensed under the [AGPLv3](https://www.gnu.org/licenses/agpl-3.0.en.html) and the commercial
JUCE licence. JUCE is not covered by the MIT License. The prebuilt binaries on the Releases page
include JUCE and are distributed under the AGPLv3, with the complete source in this repository.
The bundled VST3 SDK is MIT-licensed by Steinberg Media Technologies GmbH.

VST is a registered trademark of Steinberg Media Technologies GmbH. ImPoor is not affiliated with
Steinberg, Image-Line or any other synthesizer maker.
