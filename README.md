# ACNA WVNDER — ACNA Audio

WVNDER is a native **ACNA Audio** instrument (VST3 + Standalone) built with
**JUCE 8.0.6**, **C++20** and **CMake**. It is a real native plugin, not a
WebView wrapper.

The instrument follows the Immanence specification: two independent systems,
22 motion modes across Vector, Cell, Network and Nature categories, six audio
source engines, per-system tuning and modulation, a per-voice Field node swarm,
a ring-based trigger sequencer, a dual fractal oscillator, Space and Hive
feedback/diffusion networks, Instinct transient drive, a DRONE internal
sequencer bed, two global macros and global reverb/delay.

The interface uses Brand System V1: obsidian and carbon industrial panels,
restrained copper as the parent accent, deep teal as the product secondary, red
destructive states, mono readouts and colour-coded lanes. Ctrl+Shift+T cycles
Light, Dark and Technical environments. One large field view replaces the previous
two-column panel layout; the A/B switch in the header selects which system the
view and pages are editing.

## Screens

![WVNDER field page](../docs/images/wvnder-field.png)

*Captured with AUTO off; FIELD and FRACTAL use Recursive Bloom, the rest use Immanent Bloom.*

| VOICE | SHAPE |
| --- | --- |
| ![WVNDER voice page](../docs/images/wvnder-source.png) | ![WVNDER visual synth tools](../docs/images/wvnder-shape.png) |

| MOTION | MOD |
| --- | --- |
| ![WVNDER motion page](../docs/images/wvnder-motion.png) | ![WVNDER modulation page](../docs/images/wvnder-mod.png) |

| FRACTAL | FX |
| --- | --- |
| ![WVNDER fractal oscillator page](../docs/images/wvnder-fractal.png) | ![WVNDER Hive and Instinct page](../docs/images/wvnder-fx.png) |

![WVNDER space page](../docs/images/wvnder-space.png)

---

## Artifacts

Built Release outputs for Windows x64:

| Artifact | Path |
| --- | --- |
| VST3 installer | `dist/ACNA-WVNDER-Setup-1.0.0.exe` |
| Portable zip | `dist/WVNDER-1.0.0-portable.zip` |
| VST3 bundle | `build/WVNDER_artefacts/Release/VST3/ACNA WVNDER.vst3` |
| Standalone | `build/WVNDER_artefacts/Release/Standalone/ACNA WVNDER.exe` |
| Installer source | `installer/WVNDER.iss` |
| Offline diagnostics | `%TEMP%\wvnder-selftest\report.txt` |

The VST3 bundle is a folder named `ACNA WVNDER.vst3` containing
`Contents\x86_64-win\ACNA WVNDER.vst3`. Copy the whole folder, not just the inner
binary.

---

## Install

### Installer (recommended)

Run:

```text
dist\ACNA-WVNDER-Setup-1.0.0.exe
```

The ACNA installer requires administrator rights and installs:

- the VST3 bundle to `C:\Program Files\Common Files\VST3\ACNA WVNDER.vst3`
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

Run `build\WVNDER_artefacts\Release\Standalone\ACNA WVNDER.exe` directly. The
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

The output is `dist\ACNA-WVNDER-Setup-1.0.0.exe` plus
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
- one of six audio sources and its algorithm/parameters,
- scale, root, octave, pitch range, quantise, glide and bend range,
- filter type/cutoff/resonance/drive/envelope/key track,
- amplitude ADSR,
- two modulation ADSRs, two LFOs, an 8-step sequencer and spray,
- a 12-slot modulation matrix,
- a Field with node count, spread, network, observer, reach, boundary and six
  destination links,
- a ring trigger with direction, division, probability, velocity, gate and octave,
- gain, pan and stereo spread.

Only enabled systems produce voices. MIDI notes start a voice on every enabled
system, using a motion body to set pan/timbre and as the root of its node swarm.
Auto-emit starts voices directly from motion values. Ring triggers start voices
when a body crosses the ring.

### Field node swarm

Every voice renders 1–6 independent signal paths. Each node has its own source
phase, detune, pan, filter state and Field value. The Field value comes from the
node's motion body: its own value is weighted by distance from the observer,
observer reach, and whether it sits inside the morphable boundary. Field links
add per-node modulation to cutoff, resonance, pan, gain, pitch, FM, wavefold,
formant, drive, decay, sample position or ensemble. Network adds cross-feedback
from each node's neighbour before filtering.

### Ring trigger

The trigger watches bodies crossing a ring around the observer. Outward, inward
or both directions can fire. In sync mode the crossings are scheduled to 1/4,
1/8, 1/8T, 1/16, 1/16T or 1/32 divisions from the host tempo; free mode uses a
rate in Hz. The triggered note comes from the body's motion value and the
system scale, then velocity, gate, octave and probability are applied.

### DRONE internal sequencer

The header DRONE switch starts one sustained voice per enabled system while
normal MIDI notes keep playing over it. Four modes:

- HOLD: one sustained root.
- STEP: a 16-step pattern generated from the system scale.
- DRIFT: a slow random walk around the root.
- ORBIT: the motion field bodies choose the note.

Mode, sync, level, rate, division, drift and root live in the right rail. The motion view
shows a 16-dot playhead while DRONE is active. DRONE is stored in the patch,
off by default, and PANIC switches it off. It is independent of AUTO, which
sequences transient notes.

### Space network

A four-line feedback delay network runs before the stereo delay and reverb.
Four characters (Room, Plate, Resonator, Drift) change the delay lengths,
damping and modulation. Mix, size, feedback, tone, drift and width are stored in
the patch. The network is soft-clipped after the master stage.

### Fractal source

The Fractal source runs two independent orbit oscillators per voice. Each plane
uses one of fourteen maps (Mandelbrot, Burning Ship, Ship Sine, Tricorn, Celtic,
Phoenix, Ikeda, Henon, Tinkerbell, Standard, Gingerbreadman, Duffing, Clifford,
Lozi). Six algorithm faders read the orbit as body, derivative, phase/angle,
radius, phase-scanned position and radius-sync energy. Trajectory modes cover
free, loop, fold, bounce, burst, freeze, grain, sync, reverse and feedback;
escape handling can silence, reset, fold or wrap unstable orbits. Cross-FM,
cross-PM, A/B mix, width, orbit speed, feedback and orbit-to-filter complete the
engine. The FRACTAL page draws the selected plane and both orbit traces.

### Hive and Instinct

Hive is a diffusion delay and reverb built from feedback delay lines and four
allpass diffusers, with low/high cut, diffusion, size, width and time
modulation. Instinct is a transient shaper feeding a pre-drive filter, a
saturating drive stage and a post filter, with bias, feedback, mix and output
trim. Both are global engines on the FX page and are saved in the patch.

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
| Fractal | Dual | Two orbit oscillators with fourteen maps and six algorithm views |

### Modulation

Sources: LFO 1/2 (including Perlin), Env 1/2, step sequencer, spray, velocity,
pressure, timbre, bend, mod wheel, key track, Macro 1/2.

Destinations: pitch, cutoff, resonance, pan, gain, FM, symmetry, wavefold,
formant, drive, decay, sample position, ensemble.

The Field is a parallel, node-local layer. Its six links reuse the same
destination names but apply a different value to every node in a voice. Matrix
routes are voice-wide, so a destination can be driven by both at once.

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
1080 × 760 to 2200 × 1500. It uses a single field view with a row of pages
beneath it and a compact global rail on the right.

### Header

WVNDER wordmark with the **ACNA AUDIO** marker. **A / B** system switch,
preset browser with factory and user sections, previous/next, **SAVE**,
**LOAD** (import), **...** preset menu, **RANDOM**, colour palette, **A/B**
compare, **COPY**, **A>B / B>A** system copy, **DRONE**, **AUTO** and
**PANIC**.

**AUTO** starts motion auto-emit and the ring trigger. It is off by default, so a
freshly loaded instance is silent until you play MIDI. In a host, starting the
transport also allows auto-emit and ring triggers when their switches are on.
**DRONE** is independent: it holds a sequencer bed and still lets MIDI play over
it.

User presets live in `Documents\ACNA Audio\WVNDER\Presets` as `.wvnder` files.
The preset menu opens the folder, refreshes the list, deletes the current user
preset and resets to Init.

### System strip

Enable switch, category and mode selectors, gain and pan. These apply to the
system currently selected by the header A/B switch.

### Field view

The large canvas always shows the active system's simulation. The amber dot is
the Observer; drag it to move the field centre. Its faint ellipse is Reach, and
the ring appears when Trigger is armed. Bodies flash when they fire a ring
trigger. Click a body to audition its pitch. The active field links are listed
at the bottom left.

### Pages

- **FIELD** — amount, reach, nodes, spread, network, boundary morph/scale/spin/
  warp, observer X/Y, the FIELD ON switch and six destination/depth link slots.
- **VOICE** — source mode and algorithm, ten source parameters, filter
  controls, amplitude envelope and tuning.
- **SHAPE** — draggable ADSR graph (AMP/ENV 1/ENV 2), live filter response
  (drag cutoff/resonance, double-click to cycle type), LFO waveform (drag
  rate/amount, double-click to cycle shape) and a source-shape editor for the
  current source engine.
- **FRACTAL** — map A/B, trajectory, escape, plane/orbit view, six orbit
  algorithm faders, points, mix, width, orbit speed, cross FM/PM, feedback and
  orbit-to-filter. **USE FRACTAL** switches the current system to this source.
- **MOTION** — mode parameters, bodies/listeners, auto-emit, and the RING
  trigger with division, direction, ring radius, chance, velocity, gate and
  octave.
- **MOD** — LFO shapes/rates/amounts, modulation envelopes with repeat, step
  sequencer with editable bars, spray, and 12 modulation routes.
- **SPACE** — Space network mode and controls, reverb and delay.
- **FX** — Hive diffusion delay/reverb and Instinct transient drive.

### Drag-and-drop modulation

The drag strip above the pages is always visible. Drag a source chip (`L1`,
`L2`, `E1`, `E2`, `SEQ`, `SPRAY`, `VEL`, `PRESS`, `TIMB`, `BEND`, `MOD`, `KEY`,
`M1`, `M2`) onto a knob. The route is added to the matrix with a default depth
and a coloured dot appears above the knob. Drop the same source on the same knob
again to remove it. Available destinations include cutoff, resonance, drive,
gain, pan, FM, symmetry, wavefold, formant, decay, sample position and ensemble.

Drag the amber **FIELD** chip onto a knob to add a Field link. A small amber
diamond marks linked parameters; dropping FIELD on the same parameter again
removes the link. Field links can also be edited directly on the FIELD page.

### Right rail

Master, voice limit, stereo spread, overdrive, mono, macros, output meter,
preset mix with random mix, and the DRONE internal sequencer (mode, division,
sync, level, rate, drift and root).

### Keyboard

Click the on-screen keyboard or use the computer keyboard to audition notes.
`R` randomises the patch; `Esc` panics.

---

## Engine architecture

- `Source/Engine/Model.*` — patch data model, 22 mode definitions, six source
  definitions, fractal map/orbit helpers, scales, factory presets,
  randomisation, preset mixing, Field/trigger/fractal/Space/Hive/Instinct
  parameters and JSON serialization.
- `Source/Engine/Motion.*` — the 22 motion simulations, ring-crossing events
  and fixed-size visual snapshots.
- `Source/Dsp/Synth.*` — 16-voice engine, per-voice node swarm, six audio
  sources, dual fractal orbit state, SVF filters, ADSRs, LFOs, sequencer,
  modulation matrix, MPE expression, Space and Hive networks, Instinct drive,
  stereo delay, reverb and master stage.
- `Source/PluginProcessor.*` — MIDI/MPE input, motion clock at 120 Hz,
  auto-emit and ring-trigger scheduling, voice allocation, host BPM, state and
  offline self-test.
- `Source/UI/*` — ACNA look-and-feel, knobs with drag-and-drop modulation and
  Field targets, field view with observer/ring, fractal plane/orbit view,
  visual tools (envelope/filter/LFO/source editors), system pages and editor.

Patch edits happen on the message thread. `commitPatch()` publishes a pending
patch under a `SpinLock`; the audio thread only swaps it at block boundaries.
Motion snapshots use the same short-lock pattern.

---

## Verification

The build was checked with:

- **Release build** of `WVNDER_VST3` and `WVNDER_Standalone`.
- **Offline self-test** (`WVNDER_SELFTEST=1`):
  - factory patch render finite and non-silent,
  - all six audio sources finite and non-silent,
  - all 22 motion modes finite and non-silent,
  - a six-node Field swarm and the ring trigger,
  - the Fractal source and Hive + Instinct effects,
  - the DRONE internal sequencer without MIDI input,
  - JSON round-trip,
  - WAV render written to `%TEMP%\wvnder-selftest\selftest.wav`.
- **UI snapshots** (`WVNDER_SHOTS=<folder>`): FIELD, VOICE, SHAPE, FRACTAL,
  MOTION, MOD, SPACE and FX pages for System A plus FIELD for System B,
  written as PNGs. Set `WVNDER_START_PRESET=0` to load a factory preset before
  the capture run.

```powershell
$env:WVNDER_SELFTEST = "1"
& ".\build\WVNDER_artefacts\Release\Standalone\ACNA WVNDER.exe"
Get-Content "$env:TEMP\wvnder-selftest\report.txt"
```

```powershell
$env:WVNDER_SHOTS = "$env:TEMP\wvnder-shots"
& ".\build\WVNDER_artefacts\Release\Standalone\ACNA WVNDER.exe"
```

---

## Known limitations

- Windows x64 only in this build; no macOS/AU/AAX binaries.
- The Immanence motion modes are original simulations implementing the named
  behaviours; they do not copy the commercial plugin's internal code or exact
  parameter ranges.
- The Fractal source and Hive/Instinct effects are original ACNA implementations;
  they do not copy any third-party code, maps or exact parameter ranges.
- The sample source uses a generated internal four-slot bank; external sample
  loading is not included.
- Only motion snapshots are drawn; there is no separate per-mode video mode.
- **A/B** compare and the **AUTO** run state are session-scoped and reset on
  load; AUTO is intentionally off by default so the instrument does not start
  playing a sequence when instantiated. **DRONE** is stored in the patch and is
  off in Init; factory preset Recursive Bloom stores it on.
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
