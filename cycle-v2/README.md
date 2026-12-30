# Cycle 2.0

Cycle 2.0 is a sister project to Cycle, built around a node-based workflow for explicit audio, spectral, mesh, envelope, pitch, voice, and scratch-attachment routing.

The global signal chain has a separate Gain node for level control and stereo
metering, followed by wet effects and a neutral Global Out endpoint. Global In
and Global Out are required and cannot be deleted. Existing presets migrate on
load, retaining their gain setting and wet-effect order; saving writes format 10.

## Build and Run

From the repository root:

```bash
cmake --preset standalone-debug
cmake --build build/standalone-debug --target CycleV2 --parallel 10
open build/standalone-debug/cycle-v2/CycleV2.app
```

## Cycle 2 VST3

Build with `cmake --preset plugin-debug` and
`cmake --build --preset plugin-debug --target CycleV2 --parallel 10`.
Open the native editor to edit the session graph or play the on-screen
keyboard through the host. The plugin opens with the left sidebar collapsed.
Select a panel icon to expand it and use the left chevron to collapse it.
Scroll the Nodes panel to reach additional effects in smaller windows.
The Presets icon or **P** on the canvas opens the preset browser directly.
Use **Open file...** to load a graph. The **Actions** menu lets you save
the current patch as a preset, rename a selection or move it to the Trash.
Double-click a card or press Return to load it. Click a tag to filter, or use
its plus or minus control to change the highlighted preset. Use the card's
folder button or drag the card to a pack to change its membership.

Use the DAW's automation lanes for playback.
Unison, Delay and Reverb bind automatically to one node of each type.
Modulation Sources in Constant mode take the first free Utility slots
from 01 through 20. Existing session assignments take precedence.

The DAW session stores the graph, assignments and control values. A saved
`.cyclegraph` contains the authored patch. Automation overrides and slot
assignments stay in the DAW session.

### State comparison for hosts

Cycle 2 supports [Amaranth State Provider 1.0](../sdk/state-provider/v1/README.md)
over VST3. The provider ID is `com.amaranth.cycle2` and the schema is `1`.
Use `describeState` with `current` to inspect the live patch or `lastCapture`
immediately after a normal state save. Both work with the editor closed.
The provider retains one capture per instance and no edit log.

A snapshot contains the title, graph, assignments and normalized host values.
The graph is expanded into a JSON object using the same migrations as session
recall. The ordinary session format still stores the graph as a string.
Use the provider to interpret its snapshot and keep the original host bytes
for recall. The snapshot does not include the host's automation timeline.

`compareStates` and `composeState` use the following selection units.

| Change | Scope |
| --- | --- |
| Host parameter | One normalized control value, independent of the authored graph |
| Assignment | One Unison, Delay, Reverb or Utility target |
| Node | Add, remove or replace a node by ID |
| Parameter | One persisted value on a matching node |
| Model | One complete mesh, envelope or other node model |
| Connection | One pair of source and destination ports |
| Guide or probe | One identified object |
| Presentation | One layout or editor property on a node |
| Order | Relative order of shared nodes, connections, guides or probes |
| Other patch data | Title, groups, resources, bindings, heatmaps, guide assignments and preset metadata each form a unit |

Choosing an assignment without its target, or removing a node and leaving a
dangling connection, fails validation. Choose the related changes together.
Composition returns a candidate and leaves the instance playing its original
patch. Use `validateState` to check a snapshot independently.

To test the ABI from a separate JUCE host, first build the plug-in as above.
From the repository root run

```bash
cmake --preset tests -DBUILD_DAW=ON
cmake --build --preset tests --target CycleAutomation_tests CycleV2_tests --parallel 10
DAW_PLUGIN="$PWD/build/plugin-debug/cycle-v2/CycleV2.vst3" build/tests/daw/tests/CycleAutomation_tests '[plugin-host]'
build/tests/cycle-v2/CycleV2_tests '[.state-library]'
```

## UI Smoke Checks

Use the Cycle 2 wrapper so the capture cannot silently fall back to the Cycle
1 app:

```bash
scripts/capture_cycle_v2_ui.sh /tmp/cycle-v2-ui.png /tmp/cycle-v2-logs.txt
```

Cycle 2.0 also has an in-app agent automation runner for deterministic smoke
checks:

```bash
cmake --build build/standalone-debug --target CycleV2 --parallel 10
scripts/run_cycle_v2_agent.sh \
    scripts/fixtures/cycle-v2-agent-readonly.json \
    /tmp/cycle-v2-agent-readonly-report.json \
    /tmp/cycle-v2-agent-readonly-log.txt
```

Run the current Cycle 2.0 smoke set with:

```bash
scripts/run_cycle_v2_agent_smokes.sh
```

For long-running exploratory sessions, launch Cycle 2.0 with a Unix-domain
automation socket and send individual commands through the shared session
client:

```bash
scripts/run_cycle_v2_agent_session.sh /tmp/cycle-v2-agent.sock /tmp/cycle-v2-agent-session.log
scripts/cycle_agent_session.py /tmp/cycle-v2-agent.sock -c '{"command":"snapshotState"}'
scripts/cycle_agent_session.py /tmp/cycle-v2-agent.sock -c '{"command":"quit"}'
```

OpenGL-backed Trimesh panels need runner-side OS capture rather than app-side
component snapshots. Enable that visual artifact with:

```bash
CYCLE_V2_AGENT_SMOKE_OS_SCREENSHOT=1 scripts/run_cycle_v2_agent_smokes.sh
```

This writes `mesh-controls-os.png` under the smoke artifact directory after
preflighting Screen Recording permission. The smoke then runs
`scripts/assert_png_stats.py` against the 3D and 2D panel regions so black GL
captures fail automatically.

The first command surface supports `snapshotState`, `inspectTargets`,
`inspectPointerTargets`, `inspectOpenGLDiagnostics`, `listAssertionPaths`,
`assertState`, `exportGraph`, `openGraph`, `saveGraph`, `listMenuItems`,
`invokeMenuItem`, `listPaletteItems`, `invokePaletteItem`, `captureAudio`,
`openNodeEditor`, `openMeshPopup`, `addNode`, `moveNode`, `connectPorts`,
`deleteNode`, `deleteEdge`, `setNodeParameter`, `inspectNodeControls`, `importImpulseResponse`,
`setMorphSlider`, `setPrimaryAxis`, `toggleLink`, `selectVertex`,
`setVertexParameter`, `pointer`, `assertNodeParameter`, `screenshot`,
`waitForIdle`, and `quit`. Reports are JSON files with per-command results plus
a final snapshot. Mesh controls currently cover opening a Trimesh expanded
editor, setting yellow/red/blue morph sliders, primary-axis selection, link
toggles, vertex selection, and vertex parameter sliders by node id. Pointer
replay currently targets registered top-level areas such as `canvas`;
`inspectPointerTargets` returns canvas-local node, port, edge, and expanded
Trimesh control bounds for discovered pointer work, and `pointer` can use a
returned `targetId` directly. `inspectOpenGLDiagnostics` reports the canvas GL
underlay plus expanded Trimesh 3D/2D panel host creation, visibility, and
bounds; with OS screenshots enabled, the smoke runner asserts luma stats for
the diagnostics-discovered GL panel regions.

`importImpulseResponse` requires `nodeId`, `path`, and explicit `mode` (`direct`
or `modelled`). It reuses the editor's normalized, trimmed, embedded IR import;
modelled mode uses the existing editable-curve fitter. One undo restores the
previous resource, size and model. The response includes source rate, retained
sample count, IR length, actual processing parameters and committed revisions.
Source samples retain their original rate without output-rate resampling.

## Export movies from the app

Choose **File > Export Movie...** to render the current preset and its linked
phrase as a Cyclogram movie. Select the gradient (or inherit the preset style),
resolution, frame rate, video bitrate, release tail and a new output folder.
The default is 1080p, 30 fps, 8 Mbps with a one-second tail. ffmpeg is discovered
from PATH/common install locations or can be selected explicitly.

Export snapshots the current unsaved preset and resolved phrase when Export is
pressed, then launches the installed executable as an isolated render worker.
You can continue editing. No Python, source checkout, automation server or second
audio device is required. The output includes PNG frames, stereo 24-bit/48 kHz
`audio.wav`, `sequence.mp4`, source snapshots and a completion manifest. Cancel
retains completed frames; cancelling during audio preparation waits for that
synchronous phase to finish. Existing destination folders are rejected.

The worker entry point is `CycleV2 --export-movie-job /absolute/path/job.json`.
Portable acceptance checks can be run with:

```sh
python3 scripts/test_cycle_v2_movie_export.py \
  --executable /path/to/CycleV2 \
  --output-dir /new/path/to/verification
```

## Export Spy PNG sequences

Export a Cyclogram plot while a preview pattern's controller automation advances:

```bash
python3 scripts/export_cycle_v2_spy_sequence.py \
    --preset cycle-v2/content/presets/honerism-3.cyclegraph \
    --pattern cycle-v2/content/patterns/factory-basic-keys.cyclepattern \
    --gradient bullion --fps 30 --width 1280 --height 720 --mp4 \
    --output-dir .context/spy-sequence

python3 scripts/export_cycle_v2_spy_sequence.py --list-gradients
```

The script builds and launches an isolated app instance, then closes it. Pass
`--no-build` after building the exact CycleV2 target. Choose an authored Spy with
`--spy <id>`; the default is `default-output`. `--note <0..127>` fixes the
key-scale morph and preview reference note. Otherwise, the first pattern note
sets that reference; controller-only patterns use the preset preview note.
Melody pitches remain as authored. Gradient IDs and display names are case-insensitive;
omitting `--gradient` uses the preset's saved time-surface style. All catalog
entries, including experimental and legacy materials, retain their existing
filtering and shading. No saved preset or gradient setting changes.

Frames show the full expanded preview at each controller state, using the
player's existing 5 ms controller schedule. Pattern notes play through the
production offline synth, with one local saturation ripple per active
voice over the shared plot. Ripples follow held and release time on the saved
preview axis; legato reuses its voice marker and stealing replaces the oldest
voice. Each marker peaks at the exact playback position with a symmetric
`exp(-abs(distance) / width)` falloff. It enriches the existing colours while
preserving their HSL hue and lightness. Desaturated shoulders frame the rich
centre so it also reads on already saturated palettes. Neutral pixels stay neutral. Coincident ripples share their saturation change rather than
accumulating. `--cursor ripple` is the default; use `--cursor none` to export the
plot without ripples while retaining audio.

There are `ceil((durationSeconds + tailSeconds) * fps)` opaque PNGs at `index / fps`,
starting at zero and excluding the duration endpoint. `--tail-seconds 1` adds a
second for release tails, holding the final controller values (default: zero).
Rendering may take longer than playback without dropping frames. Patterns must
contain notes or controller automation and fit the existing schedule capacity.
Patterns containing notes also export `audio.wav`: deterministic 48 kHz stereo,
24-bit synth output, aligned to the video's full frame duration. Audio exports
are limited to 120 seconds including the tail.

Add `--mp4` to encode the completed frames into `sequence.mp4` with ffmpeg
(assumed installed). It uses H.264 at a target 8 Mb/s, the slow encoding preset,
yuv420p, and the export frame rate and resolution. When `audio.wav` is present,
ffmpeg includes it as AAC at 320 kb/s; the original WAV and PNGs remain available.
Use `--mp4-bitrate 12` to choose another target in megabits per second. Odd dimensions get one black padding pixel on the
right/bottom as needed for H.264. Video publication is atomic; encoding failures
or interruptions preserve the PNG sequence and are recorded in the manifest.

The exporter checks the loaded document revision before each frame and aborts
if that document changes, preserving finished frames instead of mixing presets.

The output directory must be new. It contains `frame-000000.png` onward,
source snapshots and hashes, a `manifest.json` with resolved settings and frame
records (including actual voice identities, pitches, ages and ripple positions),
and a flushed `frames.jsonl` journal. Failures and interruptions retain
finished PNGs and identify the failed frame in the manifest. The journal also
preserves completed records if the process is forcibly terminated.

## Synthesis Capability Discovery

`inspectSynthesisCapabilities` returns the registered node types, declared ports,
parameter defaults/constraints/impacts, processing scopes, and model codec
identities with valid default examples. It requires no open editor. Add `path`
to write the discovery JSON to a file. Model examples are not a full JSON Schema
or an available bulk model-replacement API.

```json
{"command":"inspectSynthesisCapabilities","sampleRate":48000,"beatsPerMeasure":4}
{"command":"convertSynthesisParameter","typeId":"equalizer","parameterId":"band3Frequency","direction":"toStored","value":2500}
{"command":"convertSynthesisParameter","typeId":"delay","parameterId":"time","value":0.5,"beatsPerMeasure":7}
```

Conversions call the same physical mappings used by DSP/editors. `value` is
numeric; `toPhysical` (the default direction) reads a stored value, while
`toStored` reads a physical value. Results include the normalized stored string
and its achieved physical value, so quantization and non-unique inverses remain
visible. Out-of-range requests and unavailable mappings/inverses fail explicitly.
Reverb kernel seconds and IR prefilter frequency depend on `sampleRate`; delay
beats depend on `beatsPerMeasure`. These explicit context defaults are 44100 Hz
and four beats per measure; they do not inspect the open document or audio device.
Mapping examples illustrate the range; use conversion queries for exact values.

Known morph-input timing distinguishes continuous Trimesh control from Envelope
morph sampled at note-on. Continuous updates still follow the control interval.
`staticAuthoring` means stored configuration rather than a continuous modulation
input; it does not promise click-free realtime reconfiguration. Undeclared timing,
physical mappings and perceptual effects remain unspecified.

## Current Editor Controls

- drag empty canvas: pan
- trackpad scroll / mouse wheel: pan
- trackpad pinch: zoom around cursor
- drag a node: move it
- drag from one port to another: connect compatible ports
- click palette item: add a node at the viewport center
- click cable: select edge
- double-click node: open or close the expanded node panel
- click empty canvas or press `Esc`: dismiss expanded panel and selection
- `Delete` / `Backspace`: delete selected node or edge
- `Cmd/Ctrl+Z`: undo
- `Cmd/Ctrl+Shift+Z` or `Cmd/Ctrl+Y`: redo
- `Cmd/Ctrl+S`: save graph snapshot
- `Cmd/Ctrl+O`: load graph snapshot

## Tests

```bash
cmake --preset tests
cmake --build build/tests --target CycleV2_tests --parallel 10
ctest --test-dir build/tests -R "Demo graph|Runtime|Audio signal|Channel layouts|Compiler" -V
```

## Design Direction

The editor should feel like a studio canvas rather than a legacy panel UI:

- large dark grid canvas with minimap navigation
- soft, routed cables that avoid node bodies where possible
- domain-colored ports and cables for time, spectral magnitude, spectral phase, envelope/control, mesh, pitch, and voice routing
- explicit stereo split/join nodes for visible left/right channel routing
- explicit scratch attachment ports so hidden Cycle 1.x scratch assignments become visible and traceable
- rich per-node previews: trilinear mesh surfaces, 2D mesh slices, waveform/cyclogram views, spectrograms, spectral magnitude/phase graphs, envelopes, and meters
- double-click expansion into a larger editor for the selected node

## Wave References

Expand **Wave References** below the canvas at any time. **Assets** in the
sidebar provides search, audition and import for the shared audio library.
Files up to four seconds show waveforms. Double-click an asset, choose
**Add to Tray**, or drag it onto the open tray or its collapsed bar. Use the
play control on an asset or reference card to audition it. Opening a node
editor does not change the tray's visibility.

## Reference Studies

Reference studies can collect labelled recordings and numerical pitch/cyclogram
analysis without file choosers:

```sh
python3 scripts/cycle_reference_study.py \
    --study scripts/fixtures/cycle-v2-reference-study.json \
    --output .context/reference-study --include-grid
```

Use `--validate-only` to inspect a study before launching Cycle. Study entries
accept a library `referenceId` or a source path relative to the manifest. Labels
declare `observed` or `inferred` origin and optional confidence; unspecified
controls remain unknown. Rerun using the generated `report.json` as `--study`
to reuse resolved library IDs instead of importing again. Source-only entries
also reuse byte-identical library recordings. Choose a fresh output directory
for each run so a failed collection cannot invalidate earlier artifacts.
Crops select intervals
within the existing decoded analysis; they do not retrack or create audio copies.
The decoded analysis may cover only the initial portion of a long source,
according to the existing `PitchedSample` loading limit.

The automation commands `listReferences`, `importReference` (`path`) and
`exportReferenceAnalysis` (optional `path`, `includeGrid`) expose the same
reference library. Select a reference explicitly before exporting; export does
not change selection. Original tracking confidence remains separate from the
effective, possibly edited pitch path. Grid amplitudes preserve existing
peak normalization and half-gain folding, rather than absolute recording level.

Saved performance and reference artifacts can be compared with
[audition reports](../docs/cycle-audition-reports.md), including phase traces,
raw/RMS A/B audio and withheld cases.

Four [explained factory exemplars](../docs/cycle-explained-exemplars.md) connect
node/preset notes to isolated edits and reproducible before/after audition reports.

## Visual References

These generated UI mockups are visual references, not implementation snapshots. They capture the intended density, routing clarity, node-preview richness, and studio-canvas atmosphere.

![Spectral morph node editor mockup](../docs/cycle-v2/mockups/spectral-morph-node-editor.png)

![Voice waveform node editor mockup](../docs/cycle-v2/mockups/voice-waveform-node-editor.png)
