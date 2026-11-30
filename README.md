# WVNDER

**ACNA Audio · simulation poly synth · two systems · motion worlds · five sources**

WVNDER is a native **ACNA Audio** instrument (VST3 + Standalone) refactored to
Dillon Bastan's **Immanence** specification: a simulation-driven polysynth in
which particle systems, cellular grids, networks and growing forms shape every
voice. Sound sources, tuning, modulation and motion are set independently for
**System A** and **System B**, then mixed through global reverb, delay and
macros.

The current product is the native JUCE build in [`plugin/`](plugin/).

---

## Screens

![WVNDER main interface](docs/images/wvnder-main.png)

*Immanent Bloom — two independent systems, motion visuals, drag-and-drop modulation and the ACNA AUTO gate.*

| SHAPE | SOURCE |
| --- | --- |
| ![WVNDER visual synth tools](docs/images/wvnder-shape.png) | ![WVNDER source page](docs/images/wvnder-source.png) |

![WVNDER modulation page](docs/images/wvnder-mod.png)

*MOD page: LFO and envelope editors, step sequencer, spray and the 12-slot matrix.*

The screenshots are captured at 1440 × 842 from factory preset **Immanent Bloom**
with AUTO off, so nothing is auto-playing.

---

## Native VST3 + Standalone

- **VST3 installer:** `plugin/dist/WVNDER-Setup-1.0.0.exe`
- **Portable zip:** `plugin/dist/WVNDER-1.0.0-portable.zip`
- **VST3 bundle:** `plugin/build/WVNDER_artefacts/Release/VST3/WVNDER.vst3`
- **Standalone:** `plugin/build/WVNDER_artefacts/Release/Standalone/WVNDER.exe`

The plugin is a real JUCE 8 / C++20 instrument. It accepts MIDI and MPE input,
renders a stereo output, and stores its full patch in the host state or a
`.wvnder` file. The VST3 reports **ACNA Audio** as its vendor.

---

## What is inside

### Two independent systems

Each system has its own motion mode, audio source, filter, amplitude envelope,
gain, pan, tuning and modulation matrix. Systems can run together, be copied
with **A>B / B>A**, or switched on and off independently.

### 22 motion modes in four categories

| Category | Modes |
| --- | --- |
| **Vector** | Gravity, Chaos, Flock, Swarm, Janus, Field |
| **Cell** | Rules, Fractals, Fluid, Ripple, Texture, Video |
| **Network** | Neural, Circuit, Pulse, Tension, Markov |
| **Nature** | Branch, Forest, Crystal, Mycelium, Erosion |

Every mode runs a real simulation on the audio thread and publishes a
thread-safe snapshot to the **motion view**. Modes expose their own parameters
(speed, cohesion, viscosity, rain, symmetry and so on), plus body/listener
counts and auto-emit controls.

### Five audio sources per system

- **Tone** — morphing oscillators with FM, symmetry, ensemble, wavefold and
  feedback.
- **Model** — modal **Ring** or plucked **String** physical models.
- **Recoil** — twin feedback oscillators with crossfeedback, saturation and
  wavefolding.
- **Mouth** — glottal source through a movable vocal-tract formant filter.
- **Sample** — a built-in four-slot sample bank with **Classic**, **Granular**
  and **Scrub** playback.

Each source has its own algorithm selector and ten parameters.

### Voices, tuning and expression

- MIDI note input with **portamento** and polyphonic voice allocation.
- **Auto-emit**: motion mode values trigger notes at a synced or free rate with
  probability, velocity, length and octave controls.
- **20 scales**, root, octave, pitch range and quantise on/off. Quantise can be
  disabled for continuous motion pitch.
- Per-note **MPE** pitch bend, pressure and timbre/CC74, with an editable bend
  range; all MPE values are modulation sources.
- Sustain pedal, mod wheel, channel pressure and MIDI CC74 are handled.

### Modulation

Per system:

- 2 LFOs with sine, triangle, saw, square, random and Perlin shapes.
- 2 ADSR modulation envelopes with repeat mode.
- An 8-step sequencer with an editable bar editor.
- Random spray values, velocity, pressure, timbre, bend, mod wheel, key track,
  and both global macros.
- A 12-slot modulation matrix with 14 destinations including pitch, cutoff,
  resonance, pan, gain, FM, symmetry, wavefold, formant, drive, decay, sample
  position and ensemble.

### Global controls and effects

- Two macros, master, voice limit, stereo spread, overdrive and mono switch.
- Stereo reverb (mix, size, damping, width).
- Stereo delay (time, feedback, mix).
- Preset mixer with amount and random-mix.
- 16 factory presets plus full patch randomisation.

---

## UI guide

The editor is resizable from 1080 × 760 up to 2200 × 1500.

- **Header** — preset browser, previous/next, randomise, save/import, preset
  menu, colour palette, **A/B**, **COPY**, **A>B / B>A**, macros, **AUTO**,
  **PANIC**.
- **System A / B panels** — enable, category and mode, gain/pan, motion view,
  and four pages:
  - **MOTION** — mode parameters, body/listener counts and auto-emit.
  - **SOURCE** — source mode, algorithm and parameters, filter, amplitude
    envelope, tuning.
  - **SHAPE** — draggable ADSR envelope, live filter response, LFO waveform and
    source-shape editor. Drag a handle to reshape the sound; double-click the
    filter or LFO graph to cycle type/shape.
  - **MOD** — LFOs, modulation envelopes, step sequencer, spray and the matrix.
- **Drag modulation** — the colour-coded **DRAG MOD** strip sits above every
  page. Drag `L1/L2`, `E1/E2`, `SEQ`, `SPRAY`, `VEL`, `PRES`, `TIMB`, `BEND`,
  `MOD`, `KEY`, `M1` or `M2` onto any knob with a modulation destination.
  A dot appears above the knob; drop the same source again to remove it.
- **Motion view** — click a body to audition its pitch.
- **AUTO** — motion auto-emit is off by default. Turn **AUTO** on (or start the
  host transport) to let the motion engines trigger notes.
- **Right rail** — master, voices, spread, overdrive, reverb, delay, preset mix
  and output meter.
- **Keyboard** — click or play to audition the current patch.

Keyboard shortcuts: **R** randomise the patch; **Esc** panic.

---

### Presets and A/B

- 16 factory presets, plus user presets stored as `.wvnder` files in
  `Documents\ACNA Audio\WVNDER\Presets`.
- Header preset browser with factory/user sections, previous/next, save, import
  and a preset menu (folder, refresh, delete, reset).
- **A/B** stores two full patch states for fast comparison; **COPY** duplicates
  the current state into the other slot.
- **A>B** and **B>A** copy an entire System between the two engines.

### ACNA interface

WVNDER uses the ACNA Audio design language: near-black industrial panels, lime
primary accent, teal secondary, red for destructive states, mono readouts and
colour-coded lanes. The header shows the WVNDER wordmark with the **ACNA AUDIO**
marker; the footer carries the ACNA/VST3 version and live transport status.
The palette selector defaults to **ACNA** and keeps the other experimental
palettes as options.

---

## Build

From the repository root:

```powershell
.\scripts\build.ps1            # Release VST3 + Standalone
.\scripts\build.ps1 -Clean     # wipe plugin\build first
.\scripts\package.ps1          # build + installer + portable zip
```

Manual CMake:

```powershell
cmake -S plugin -B plugin\build -G "Visual Studio 17 2022" -A x64
cmake --build plugin\build --config Release --target WVNDER_VST3 WVNDER_Standalone --parallel
```

The installer is built with Inno Setup 6 and installs the VST3 to
`C:\Program Files\Common Files\VST3\WVNDER.vst3` plus the standalone under
`C:\Program Files\ACNA Audio\WVNDER`:

```powershell
.\scripts\package.ps1
```

Full requirements and verification details are in [`plugin/README.md`](plugin/README.md).

---

## Architecture

```text
plugin/Source/Engine/Model.*     patch model, modes, source definitions,
                                 scales, presets, mixing, JSON
plugin/Source/Engine/Motion.*    22 simulations and thread-safe snapshots
plugin/Source/Dsp/Synth.*        polyphonic voice engine, five sources,
                                 envelopes, LFOs, matrix, reverb/delay
plugin/Source/PluginProcessor.*  MIDI/MPE input, motion clock, auto-emit,
                                 voice allocation and state
plugin/Source/UI/                look-and-feel, knobs, motion view, editor
```

Patch edits and UI work happen on the message thread. Patch changes are
published through a `SpinLock`; the audio thread only copies the pending patch
and never takes the UI lock for the duration of a block. Motion snapshots are
likewise copied under a short lock for drawing.

---

## Verification

The offline self-test (`WVNDER_SELFTEST=1`) renders:

- the factory patch,
- all five audio sources,
- all 22 motion modes,
- JSON round-trip,

and writes `report.txt` plus `selftest.wav` to `%TEMP%\wvnder-selftest`.
Every source and motion mode is checked for finite, non-silent output.

UI snapshots can be captured with `WVNDER_SHOTS=<folder>`; the standalone
writes the MOTION, SOURCE, SHAPE and MOD pages for both systems before exiting.
Set `WVNDER_START_PRESET=0` to capture a factory preset instead of the Init
patch.

```powershell
$env:WVNDER_SELFTEST = "1"
& ".\plugin\build\WVNDER_artefacts\Release\Standalone\WVNDER.exe"
Get-Content "$env:TEMP\wvnder-selftest\report.txt"
```

---

## Project layout

```text
plugin/Source/Engine/Model.*     patch model, modes, sources, scales, presets
plugin/Source/Engine/Motion.*    22 simulations and thread-safe snapshots
plugin/Source/Dsp/Synth.*        polyphonic voice engine and effects
plugin/Source/PluginProcessor.*  MIDI/MPE, motion clock, auto-emit, state
plugin/Source/UI/                ACNA look-and-feel, motion view, visual tools,
                                 drag-and-drop modulation, editor
scripts/                         build, package and install helpers
docs/images/                     README screenshots
plugin/installer/                ACNA Inno Setup installer
```

The repository ships native source only; the browser prototype and the previous
piano-roll implementation have been removed.
