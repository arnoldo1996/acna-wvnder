# WVNDER — ACNA Audio

WVNDER is a native **ACNA Audio** instrument (VST3 + Standalone) built with
**JUCE 8.0.6**, **C++20** and **CMake**. It is a real native plugin, not a
WebView wrapper.

The instrument follows the Immanence specification: two independent systems,
22 motion modes across Vector, Cell, Network and Nature categories, five audio
source engines, per-system tuning and modulation, two global macros and global
reverb/delay.

The interface uses the shared ACNA Audio design language: near-black industrial
panels, lime primary accent, teal secondary, red destructive states, mono
readouts and colour-coded lanes.

## Screens

![WVNDER main interface](../docs/images/wvnder-main.png)

*Immanent Bloom, captured with AUTO off.*

| SHAPE | SOURCE |
| --- | --- |
| ![WVNDER visual synth tools](../docs/images/wvnder-shape.png) | ![WVNDER source page](../docs/images/wvnder-source.png) |

![WVNDER modulation page](../docs/images/wvnder-mod.png)

---

## Artifacts

Built Release outputs for Windows x64:

| Artifact | Path |
| --- | --- |
| VST3 installer | `dist/WVNDER-Setup-1.0.0.exe` |
| Portable zip | `dist/WVNDER-1.0.0-portable.zip` |
| VST3 bundle | `build/WVNDER_artefacts/Release/VST3/WVNDER.vst3` |
| Standalone | `build/WVNDER_artefacts/Release/Standalone/WVNDER.exe` |
| Installer source | `installer/WVNDER.iss` |
| Offline diagnostics | `%TEMP%\wvnder-selftest\report.txt` |

The VST3 bundle is a folder named `WVNDER.vst3` containing
`Contents\x86_64-win\WVNDER.vst3`. Copy the whole folder, not just the inner
binary.

---

## Install

### Installer (recommended)

Run:

```text
dist\WVNDER-Setup-1.0.0.exe
```

The ACNA installer requires administrator rights and installs:

- the VST3 bundle to `C:\Program Files\Common Files\VST3\WVNDER.vst3`
- the standalone, README and uninstaller under
  `C:\Program Files\ACNA Audio\WVNDER`
- an ACNA Audio Start Menu group and an optional desktop shortcut

It also registers a standard Windows uninstaller under **Apps & features**.

### Scripted install

From the repository root:

```powershell
.\scripts\install-vst3.ps1
```

This copies the Release VST3 bundle into the shared VST3 folder. Run it from an
elevated PowerShell prompt.

### Portable

`dist\WVNDER-1.0.0-portable.zip` contains the VST3 bundle, standalone and
`INSTALL.txt` for machines that cannot run installers.

Restart or rescan plugins in your DAW after installation.

### Standalone

Run `build\WVNDER_artefacts\Release\Standalone\WVNDER.exe` directly. The
standalone uses the same editor and engine, with a QWERTY/click keyboard.

---

## Build

### Requirements

- Windows 10/11 x64
- Visual Studio 2022 Build Tools with the **Desktop development with C++**
  workload and a Windows 10/11 SDK
- CMake 3.22 or newer
- JUCE 8 source at `plugin/JUCE` (vendored in this repository)

### Configure and build

From the repository root:

```powershell
.\scripts\build.ps1            # Release VST3 + Standalone
.\scripts\build.ps1 -Clean     # wipe plugin\build first
```

Manual CMake:

```powershell
cmake -S plugin -B plugin\build -G "Visual Studio 17 2022" -A x64
cmake --build plugin\build --config Release --target WVNDER_VST3 WVNDER_Standalone --parallel
```

`COPY_PLUGIN_AFTER_BUILD` is deliberately off so builds never write into a
system plugin directory. Use the installer, `scripts\install-vst3.ps1`, or copy
the bundle manually.

### Build the installer and portable zip

The installer is built with **Inno Setup 6**:

```powershell
.\scripts\package.ps1
```

The output is `dist\WVNDER-Setup-1.0.0.exe` plus
`dist\WVNDER-1.0.0-portable.zip`. Build the `WVNDER_VST3` target before
packaging; the Inno script embeds the Release VST3 bundle from
`build\WVNDER_artefacts\Release\VST3\`.

---

## Instrument model

### Systems A and B

Each system owns:

- a motion mode and its parameters,
- body and listener counts,
- auto-emit settings,
- one of five audio sources and its algorithm/parameters,
- scale, root, octave, pitch range, quantise, glide and bend range,
- filter type/cutoff/resonance/drive/envelope/key track,
- amplitude ADSR,
- two modulation ADSRs, two LFOs, an 8-step sequencer and spray,
- a 12-slot modulation matrix,
- gain, pan and stereo spread.

Only enabled systems produce voices. MIDI notes start a voice on every enabled
system, using the motion body nearest the note to set pan/timbre. Auto-emit
starts voices directly from motion values.

### Motion modes

| Category | Modes |
| --- | --- |
| Vector | Gravity, Chaos, Flock, Swarm, Janus, Field |
| Cell | Rules, Fractals, Fluid, Ripple, Texture, Video |
| Network | Neural, Circuit, Pulse, Tension, Markov |
| Nature | Branch, Forest, Crystal, Mycelium, Erosion |

The simulations run at 120 Hz on the audio thread. Each engine publishes a
32 × 32 grid, body positions/values, node positions and links through a
`SpinLock`-protected snapshot that the editor copies at 30 Hz.

### Audio sources

| Source | Algorithms | Summary |
| --- | --- | --- |
| Tone | Morph, Stack, Sync | Morphing oscillator with FM, symmetry, ensemble, wavefold, feedback |
| Model | Ring, String | Modal bandpass bank or Karplus-Strong-style string |
| Recoil | Twin, Cascade, Screech | Twin feedback oscillators with crossfeedback and saturation |
| Mouth | Vowel, Whisper, Throat | Glottal pulse through three formant filters |
| Sample | Classic, Granular, Scrub | Built-in four-slot sample bank with per-voice filter |

### Modulation

Sources: LFO 1/2 (including Perlin), Env 1/2, step sequencer, spray, velocity,
pressure, timbre, bend, mod wheel, key track, Macro 1/2.

Destinations: pitch, cutoff, resonance, pan, gain, FM, symmetry, wavefold,
formant, drive, decay, sample position, ensemble.

### Tuning

20 scale tables, root, octave, octave range, quantise on/off, portamento and
MPE bend range. Motion values map to the selected scale; with quantise off the
motion produces continuous pitch.

### MIDI and MPE

The plugin accepts MIDI note on/off, pitch bend, channel pressure, aftertouch,
CC1 (mod wheel), CC64 (sustain) and CC74 (timbre). MPE member channels 2–16 are
supported per voice. The plugin does not produce MIDI output.

---

## UI guide

The editor is 1440 × 842 logical pixels by default and is resizable from
1080 × 760 to 2200 × 1500.

### Header

WVNDER wordmark with the **ACNA AUDIO** marker. Preset browser with factory and
user sections, previous/next, **SAVE**, **LOAD** (import), **...** preset menu,
**RANDOM**, colour palette, **A/B** compare, **COPY**, **A>B / B>A** system
copy, Macro 1, Macro 2, **AUTO** and **PANIC**.

**AUTO** starts motion auto-emit. It is off by default, so a freshly loaded
instance is silent until you play MIDI. In a host, starting the transport also
allows auto-emit when the per-system AUTO EMIT switch is on.

User presets live in `Documents\ACNA Audio\WVNDER\Presets` as `.wvnder` files.
The preset menu opens the folder, refreshes the list, deletes the current user
preset and resets to Init.

### System panel

- Enable switch, category and mode selectors, gain and pan.
- **Motion view**: category-specific grid/nodes/bodies drawing. Click a body
  to audition its pitch.
- **MOTION** page: mode parameters, bodies, listeners, auto-emit, emit rate,
  probability, velocity, length and octave.
- **SOURCE** page: source mode and algorithm, ten source parameters, filter
  controls, amplitude envelope and tuning.
- **SHAPE** page: draggable ADSR graph (AMP/ENV 1/ENV 2), live filter response
  (drag cutoff/resonance, double-click to cycle type), LFO waveform (drag
  rate/amount, double-click to cycle shape) and a source-shape editor for the
  current source engine.
- **MOD** page: LFO shapes/rates/amounts, modulation envelopes with repeat,
  step sequencer with editable bars, spray, and 12 modulation routes.

### Drag-and-drop modulation

The **DRAG MOD** strip above the pages is always visible. Drag a source chip
(`L1`, `L2`, `E1`, `E2`, `SEQ`, `SPRAY`, `VEL`, `PRESS`, `TIMB`, `BEND`, `MOD`,
`KEY`, `M1`, `M2`) onto a knob. The route is added to the matrix with a default
depth and a coloured dot appears above the knob. Drop the same source on the
same knob again to remove it. Available destinations include cutoff,
resonance, drive, gain, pan, FM, symmetry, wavefold, formant, decay, sample
position and ensemble.

### Right rail

Master, voice limit, stereo spread, overdrive, mono, reverb, delay, preset mix,
random mix and output meter.

### Keyboard

Click the on-screen keyboard or use the computer keyboard to audition notes.
`R` randomises the patch; `Esc` panics.

---

## Engine architecture

- `Source/Engine/Model.*` — patch data model, 22 mode definitions, five source
  definitions, scale tables, factory presets, randomisation, preset mixing and
  JSON serialization.
- `Source/Engine/Motion.*` — the 22 motion simulations and fixed-size visual
  snapshots.
- `Source/Dsp/Synth.*` — 16-voice engine, five audio sources, SVF filters,
  ADSRs, LFOs, sequencer, modulation matrix, MPE expression, stereo delay,
  reverb and master stage.
- `Source/PluginProcessor.*` — MIDI/MPE input, motion clock at 120 Hz,
  auto-emit scheduling, voice allocation, host BPM, state and offline self-test.
- `Source/UI/*` — ACNA look-and-feel, knobs with drag-and-drop modulation
  targets, motion view, visual tools (envelope/filter/LFO/source editors),
  system pages and editor.

Patch edits happen on the message thread. `commitPatch()` publishes a pending
patch under a `SpinLock`; the audio thread only swaps it at block boundaries.
Motion snapshots use the same short-lock pattern.

---

## Verification

The build was checked with:

- **Release build** of `WVNDER_VST3` and `WVNDER_Standalone`.
- **Offline self-test** (`WVNDER_SELFTEST=1`):
  - factory patch render finite and non-silent,
  - all five audio sources finite and non-silent,
  - all 22 motion modes finite and non-silent,
  - JSON round-trip,
  - WAV render written to `%TEMP%\wvnder-selftest\selftest.wav`.
- **UI snapshots** (`WVNDER_SHOTS=<folder>`): MOTION, SOURCE, SHAPE and MOD
  pages for both systems, written as PNGs. Set `WVNDER_START_PRESET=0` to load
  a factory preset before the capture run.

```powershell
$env:WVNDER_SELFTEST = "1"
& ".\build\WVNDER_artefacts\Release\Standalone\WVNDER.exe"
Get-Content "$env:TEMP\wvnder-selftest\report.txt"
```

```powershell
$env:WVNDER_SHOTS = "$env:TEMP\wvnder-shots"
& ".\build\WVNDER_artefacts\Release\Standalone\WVNDER.exe"
```

---

## Known limitations

- Windows x64 only in this build; no macOS/AU/AAX binaries.
- The Immanence motion modes are original simulations implementing the named
  behaviours; they do not copy the commercial plugin's internal code or exact
  parameter ranges.
- The sample source uses a generated internal four-slot bank; external sample
  loading is not included.
- Only motion snapshots are drawn; there is no separate per-mode video mode.
- **A/B** compare and the **AUTO** run state are session-scoped and reset on
  load; AUTO is intentionally off by default so the instrument does not start
  playing a sequence when instantiated.
- The plugin does not output MIDI and has no piano roll; it is a performance
  synthesizer.
- Generation and simulation state are not sample-accurately deterministic
  across different block sizes.
- The plugin is not code-signed or notarised. Windows SmartScreen may warn on
  first launch.

---

## Legacy sources

The repository ships native source only. The original browser prototype and
the previous piano-roll implementation have been removed.
