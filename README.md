# ImPoor

A free wavetable synthesizer plugin (VST3 + standalone) built with [JUCE](https://juce.com).

![ImPoor oscillator page](docs/screenshot-osc.png)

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
  FX page onto a knob. A coloured ring shows the depth (drag the ring to change it, Shift for fine,
  double-click it to remove, right-click for more) and a white dot shows the modulation live
- **Effects**: distortion (6 types), flanger, phaser, chorus, delay (synced, ping-pong), compressor,
  3-band EQ and reverb
- Polyphony up to 32 voices, mono/legato with glide, pitch bend range, velocity sensitivity
- **56 factory presets** (bass, lead, pad, pluck, keys, FX, sequence) and user preset saving
- Works fully offline: no web access, no analytics

## Building (Windows)

Requirements: Visual Studio 2022 or 2026 with **Desktop development with C++** (includes CMake).

```powershell
git clone --recurse-submodules https://github.com/<you>/ImPoor.git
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

## Installing in FL Studio

1. Copy `ImPoor.vst3` into `C:\Program Files\Common Files\VST3` (needs administrator rights),
   or into any folder you have added under FL Studio's plugin search paths.
2. In FL Studio open **Options > Manage plugins**, click **Find installed plugins**, then tick ImPoor.
3. Add it to a channel from the plugin database (Generators).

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
```

## License

JUCE is dual-licensed under the AGPLv3 and the JUCE commercial licence. If you distribute
builds of ImPoor, your use has to comply with one of them (for an open-source project, that
usually means releasing ImPoor under the AGPLv3).
