# Cycle host automation

## Implemented contract

Both instruments register the same 30 synth controls in
`lib/src/Audio/CycleHostControls.h`. A single definition owns IDs, defaults,
names, units, normalized conversions and the VST3 hierarchy. Each plug-in
has its own identity. Cycle 1 retains its programs and Cycle 2 adds an
independent Output Level (`output.level`, 100% default). The measured baseline
and original design goals are below. Remaining limitations are tracked here.

| Instrument | Synth controls | Other visible controls | MIDI mappings | Total |
| --- | ---: | --- | ---: | ---: |
| Cycle 1 | 30 | Bypass, Program | 2,080 | 2,112 |
| Cycle 2 | 31 | Bypass | 2,080 | 2,112 |

The Strata editor probe on 2026-12-28 found 32 visible cells and 2,112
unique IDs in each instrument. The sets matched by name and numeric ID for
all 30 synth controls and Bypass. The only differences were Program in Cycle
1 and Output Level in Cycle 2. A held-note test returned zero RMS at zero
Output Level and resumed at unity. The real host tests passed for both VST3s.

### Binding and persistence

- Host edits publish normalized atomic targets. Block processing consumes
  these without an editor. Message-thread timers update the displays silently.
  Native sliders report gestures, including text changes and reset. Delivery
  is block-rate. A later MIDI CC1 event overrides Blue until a new Blue write.
  CC1 supplies the value while each patch determines the destinations.
- Cycle 1 keeps its existing settings and document envelope. Its parameter
  group and Blue writers capture the targets directly. Successful document
  loads reseed them. Group phase and individual voice phase share a knob but
  recall separately. The old index-based wrapper was removed.
- Matrix edits validate and resolve destinations outside rendering, swapping
  route tables under the existing synth lock. Routing shares the MIDI path.
  Delay mix changes update prepared taps and retain pending echoes.
- The Cycle 2 VST3 opens Ooh Aah. Load a .cyclegraph in the native editor.
  The Unison, Delay and Reverb menus select a node by persistent ID. Canonical
  IDs `unison`, `delay` and `reverb` bind where present. Scroll to Utility
  01–20 to choose individual Modulation Source nodes in Constant mode.
  Unassigned controls remain stable in the host and appear dimmed in the
  native editor. A source can belong to only one utility. Detune applies
  to both group and individual unison. Group controls leave individual
  voices intact. Blue follows the graph's mod-wheel destinations.
- Version 1 of the plug-in state embeds graph JSON, selected IDs and control
  values by parameter ID. Assignments belong to the DAW session. Graph loading
  and assignment changes reprepare the graph and reset voices. Moving a
  parameter does neither. The standalone graph format is unchanged.
- The native editor opens NodeWorkspace. Automation opens the control panel.
  Closing the editor preserves graph undo history in the processor. Replacing
  the document starts a new history. The renderer retains
  its existing MIDI event set, including notes, controllers and channel
  pressure. Its queue does not currently handle pitch bend.

### Verification and scope

- Run the ordinary library, Cycle and Cycle 2 test targets. Focus on
  `[HostParameters],[CycleDelay]`, `[mod-matrix],[unison],[preset]` and
  `[host-automation]`. The latter exercises MIDI offsets, assignment
  isolation and held-note automation on Ooh Aah. The instrumented section
  covers 16 blocks of detune, pan spread and delay wet after preparation,
  including the graph renderer. It recorded zero C++ allocations, frees,
  locks or waits.
- Build both VST3s with the plugin-debug preset. Use Strata's new parameter
  editor from `1fbbda4f` for the grid. Run `AmaranthDaw_tests '[plugin-host]'`
  with DAW_HOST pointing to the Strata executable and DAW_PLUGIN pointing to
  each bundle in turn. This exercises two instances, MIDI clips, session
  reopen, native editor lifecycle and finite output at 48 kHz / 512 and
  44.1 kHz / 128. The separate `CycleAutomation_tests` target is enabled
  when configuring the tests preset with `-DBUILD_DAW=ON`. Use the same
  DAW_PLUGIN setting and the `[plugin-host]` filter for that executable.
  It loads a real VST3 through JUCE's host runtime and verifies numeric IDs,
  grouping, unit parsing and block automation with the editor closed.
- Full allocation and lock coverage of Cycle 1's existing dynamic envelope
  and scratch paths remains open. Its synth still uses its existing lock.
  Also open are exhaustive audio comparisons across patches, explicit
  per-control smoothing tests, and concurrent program-load and host-write
  ordering. The earlier delivery goals below describe that broader coverage.
- Size review found 28 existing triggers in 704 Cycle 2 source files.
  GraphAudioExecutor (1,332 to 1,334 lines) owns voice preparation capacity.
  Its only new responsibility is allowing maximum detune when sizing
  automated oscillators. Assignment lookup and UI remain outside that file.
  Changing a value visits fixed controls and prepared DSP resources.
  The new CycleV2Plugin.cpp (405 lines) pairs one instrument processor with
  its private native editor. PatchControls owns mapping, control validation
  and block dispatch. GraphSerializer, GraphCompiler and RealtimeGraphRenderer
  retain graph loading, compilation and execution.
- The broader Cycle 2 run passed 88 of 93 cases. Four known modulation bundle
  connection failures remain in TestNodeCanvasAuthoring and
  TestInteractionComplexityParity. The fifth is the known silent chained
  WaveSource fixture in TestGraphAudioExecutor. See ui-bugs.md and
  audio-bugs.md for the earlier reproductions.

## Original design and baseline

## Decision

Use a fixed JUCE parameter tree per plug-in identity. Share the descriptor format,
JUCE registration and gesture plumbing in lib. Each product owns the meaning,
persistence and realtime application of its controls. Start with a hosted Cycle 1
vertical slice. Cycle 2 needs its own plug-in target and a durable way to assign
controls in a patch with arbitrary numbers of nodes.

## Baseline measured 2026-12-28

Cycle at `05f6d52f` with JUCE 8.0.4, Strata at `1fbbda4f` from
`DavenH/shared-piano-keys`. The editor changes are absent from this checkout.
A temporary Strata build selected the Strata view for the instrument probe
and logged its actual cells after grouping. No changes to the plug-in.

| Measurement | Result |
| --- | --- |
| Host parameters / programs | 2,082 / 276 |
| Hidden complete MIDI bank | 2,080 |
| Strata grid | Bypass (1652125811), Program (1886548852) |
| Synth controls | 0 |
| State round trip and middle C | 30,024 bytes, peak 0.15758 |

The editor tests passed (3 cases). The separate `[plugin-host]` integration
test passed with two instances, native program changes, CC1 clips, session
reopen and finite audio at 48 kHz / 512 and 44.1 kHz / 128. The probe also
reproduced the existing visual NaN assertion tracked in `ui-bugs.md`.
These results cover the baseline only. No continuous synth lane exists to
exercise yet.

## Evidence and ownership

- `cycle/src/App/CyclePlugin.cpp` constructs the repository, loads the default
  document and binds programs. No caller registers a synth parameter.
  `lib/src/Audio/PluginProcessor.{h,cpp}` shadows JUCE registration with a
  private vector and overrides the legacy count, index, name, text and automation
  callbacks. Adding JUCE parameters alone leaves the count wrong. Remove these
  overrides and the vector together, then delete the unused listener wrapper
  `lib/src/Audio/Parameter.h` after checking all targets. Preserve the processor
  identity, document, program, latency and MIDI interfaces.
- `~/repos/amaranth-legacy/Vst/PluginProcessor.{h,cpp}` registers an indexed
  inventory including master, unison, effects, four layers, 20 utilities and a
  dummy parameter. Several reverb setters are commented out. The switches call UI
  objects. Use the semantics as reference only. Old index automation would need
  a separately verified migration for a matching released binary.
- `effects/Processor.cpp` demonstrates JUCE float metadata and APVTS for effects
  whose parameters own the state. Cycle already owns complete documents.
  Use processor-owned `AudioParameterFloat` objects directly. Keep a non-owning
  typed handle per control and reuse domain conversions. Avoid another serialized
  parameter tree and avoid a parallel DSP setter in each widget.
- Cycle 2 has `StandaloneAudioEngine` and `RealtimeGraphRenderer`, with no
  synth plug-in factory in this revision. Keep device management in standalone.
  A distinct processor and editor must drive the same renderer and document
  services using host transport, sample rate, block size and timestamped MIDI.
  Give it a distinct plug-in identity so it cannot replace Cycle 1 in a session.

## Host contract

Create the complete tree once during construction, before the wrapper inspects
it. Use explicit immutable group IDs and `ParameterID(id, 1)` for the first
release. Append future parameters with appropriate version hints. Freeze the
range, normalized mapping, default, unit, precision and meaning of each ID.
Derive defaults from product definitions, never the startup preset. Names must
make sense in a flat list. Use `NormalisableRange` and matching display and
parse functions so typed values, endpoints and reset agree with Cycle.

[Steinberg VST3 Units](https://steinbergmedia.github.io/vst3_dev_portal/pages/Technical%2BDocumentation/VST%2B3%2BUnits/Index.html)
provide the hierarchy. JUCE 8.0.4 maps `AudioProcessorParameterGroup` to
`IUnitInfo` and each parameter's `unitId`. The measurement label comes from
`getLabel()`. JUCE's VST3 host reconstructs the tree, which Strata traverses.
Some hosts flatten it. Keep legacy index IDs disabled and JUCE's MIDI emulation
enabled. Snapshot actual hosted numeric IDs, including Bypass, Program and the
MIDI bank. Reject collisions after JUCE hashing and masking, including reserved
IDs and group collisions. Never persist host list indices.

### Shared Cycle 1 and Cycle 2 parameters

| Group | ID and flat name | Unit and audio contract |
| --- | --- | --- |
| Morph | `morph.blue` · Morph Blue (Mod Wheel) | % of the existing CC1 source, follows patch routing |
| Modulation | `mod.utility01` … `mod.utility20` · Modulation Utility 01 … 20 | % per existing matrix input, inert when unassigned |
| Unison | `unison.detune` · Unison Detune | 0–70 cents from MaxDetune |
| Unison | `unison.spread`, `unison.phase`, `unison.jitter` · Unison Pan Spread, Unison Group Phase, Unison Jitter | % of group controls, stored while individual mode is active |
| Effects › Delay | `delay.wet`, `delay.feedback`, `delay.spin` · Delay Wet, Delay Feedback, Delay Spin | % of the corresponding controls |
| Effects › Reverb | `reverb.wet`, `reverb.width` · Reverb Wet, Reverb Width | % of knob travel, preserve wet gain scaling |

Potential additions include EQ gain and frequency (dB and Hz), waveshaper gains and
master after validating their ranges, smoothing and MIDI interaction.

`MorphPanel::updateModPosition` routes Blue to CC1. Red sets the audition key,
Time can seek the view and Pan is a view control. An automated Red or Time
needs an explicit musical destination and precedence over key tracking or
voice time. Keep those editor operations private. Do not turn selection,
order, spin iterations, mode, routing, oversampling or latency changes into
continuous controls. Never reinterpret group phase as the selected voice's
phase. Inactive effects retain their values without being enabled.

## Data flow

1. **Host to audio.** The parameter's atomic target is the live value. Read
   prebound handles at block start, compare with the last applied targets and
   apply only changes. No component, lock, string lookup, allocation, async
   message, undo, graph edit or document write in the parameter callback.
   JUCE's VST3 client uses the last ordinary point per queue per block and
   retains MIDI offsets. Promise block accuracy with domain smoothing. Do not
   claim sample-accurate host ramps. Handle zero-length blocks and offline
   rendering without a message loop. Reset smoothing on restore, ramp live edits.
2. **Audio to presentation.** Poll changed targets on the message thread.
   Update existing knob caches, sliders and affected previews silently. Keep
   effective MIDI and voice indicators separate from authored targets.
   Reopening either editor reads the current values. No timer is needed for
   sound or state recall.
3. **Native to host.** Bind the existing semantic drag start, movement and end
   to one beginChangeGesture, setValueNotifyingHost per changed value and one
   endChangeGesture. Balance cancellation and editor teardown. Bracket text,
   reset and keyboard edits once. Preserve local user undo and reflect undo
   and redo to the host. Suppress feedback during host refresh, restore and
   MIDI indication. Replace the bound slider's direct DSP dispatch, keeping
   standalone behavior through the same domain owner.
4. **Persistence.** Preserve the Cycle 1 magic, settings and document envelope,
   existing JSON fields and legacy readers. `ParameterGroup::writeKnobJSON`,
   `MorphPanel::writeJSON` and custom unison writers must read a snapshot of
   the bound targets even if the editor hasn't polled. Keep unrelated fields
   intact. Seed targets from a successful default, file, async program or host
   restore at the final load boundary. Publish routing and values together,
   invalidate old pending UI work and refresh host readback without recording
   gestures. Failed loads leave targets intact. Sequence edits across async
   loads so later host writes win. Test save immediately after a host write.

### Cycle 1 realtime work required before registration

- `ParameterGroup::setKnobValue(..., true)` still calls the worker and touches
  UI. `ModMatrixPanel::route` locks, prunes mappings and updates widgets.
  Move validation and destination resolution to matrix edits and preset load.
  Publish immutable per-source route lists to audio with off-thread reclamation.
  Share one dispatch path for MIDI, utilities and Blue. Resolve layer indices
  before rendering, retain the per-voice key and velocity paths and apply
  current sources to new notes and newly adopted routes. Audit dynamic envelope
  and global scratch rasterization through `SynthAudioSource::modulationChanged`
  and `CycleBasedVoice::updateValue`. Require bounded preallocated updates or
  prepared results with safe adoption before enabling those routes.
- A changed Blue target enters at block start. Subsequent CC1 events win at
  their MIDI offsets until the next Blue edit. Track writes as well as values
  for this shared source so a repeated explicit value can reclaim control
  where delivered. Keep the held source and `FileManager::doPostPresetLoad`
  pending route coherent. Never synthesize a second CC event or write incoming
  MIDI back into an automation lane.
- Split `Unison::doParamChange` audio and graphic updates. Reuse
  `CycleDsp::UnisonCore` with prepared voices. Apply tuning and pan to held
  notes, verify phase onset semantics and prevent voice allocation. Individual
  edits remain independent of group parameters.
- `CycDelay::audioThreadUpdate` can reach `CycleDelay::configure`, which assigns
  buffers and resets history. Use `updateTaps` within prepared capacity for
  fixed time and iteration count. Test tail continuity. Defer delay time until
  capacity, tempo and tap transitions are safe. Separate reverb mix and width
  from room preparation. Never reset an effect to apply a continuous value.

### Cycle 2 assignment design goals

Use the same stable IDs and units as Cycle 1 for the fixed bank of typed slots.
Start with one slot per listed target per family and explicit assignments in
factory graphs. Additional instances require additional stable slots. Keep generic
assignable modulation slots in percent. This trades unlimited direct lanes
for stable automation when users replace, reorder or duplicate nodes.

Store optional versioned assignments by slot, persistent node ID and semantic
parameter key in the patch. Older graphs load unchanged and unassigned.
Show unbound slots clearly. Never reassign a deleted target to the next node.
Validate types, units and one writer per target. Use `GraphCommandDispatcher`
for assignment, removal and durable native edits. Keep host playback in a
processor-owned value overlay saved with the session. Snapshot effective
assigned values into a preset export without mutating the live graph.
Native edits update the assigned value and host once, including undo.
Show the live value separately from a connected signal's effective position.

Resolve bindings while preparing the graph. Supply a fixed indexed control
view alongside existing voice controls. Each node owns interpretation and
smoothing. A connected morph signal retains precedence over its fallback.
Expose modulation source constants for driving connected paths. Respect
existing envelope adoption and note-on latching. Change neither graph
revision nor prepared resources during playback. Swap binding plans with
their graph and retire the old plan off audio. Cost per block scales with
fixed slots and affected routes and voices, independent of unrelated graph
or mesh size.

## Delivery and verification gates

1. Baseline captured above. Replace legacy registration and
   prove Blue and one routed utility end to end before expanding the bank.
2. Complete utilities, unison and safe effect controls. For each, compare
   native and hosted audio on an active fixture, an inactive fixture and a
   held note. Check no stale values or duplicated writes after preset changes.
3. Build Cycle 2's separate shell, prove old graph recall, then bind morph,
   modulation, unison and effects. Test duplicate, reorder, deletion, undo,
   save and reload, two gesture updates and commit. Count copies, preparation,
   serialization and graph publications during playback. Require zero.
4. For each built VST3, inspect raw IDs, flags, groups, units, text round trips
   and defaults. In Strata check Native ↔ Strata ↔ Generic, host edits with the
   editor closed, typed input, reset, gesture balance and two independent
   instances. At 30 added controls expect 2,112 raw and 32 visible for Cycle 1
   with the same programs and MIDI bank.
5. Extend the real host test with ID-based block automation, immediate save,
   async program recall, offline renders at two rates and several block sizes,
   and MIDI CC1, pressure, bend, note offsets and bypass regression checks.
   Compare automation against constant controls and native reference renders.
   Instrument allocations, locks and tail resets. Existing CC clips and
   one-shot setParameter commands alone cannot establish lane playback.

## Hosted workspace

Cycle 2's processor owns the committed GraphDocument and an editor-independent
audio plan. NodeCanvas borrows the document for a workspace lifetime. Retain a
shared reference across host restores so an old editor cannot publish over a
replacement. Capture session state on durable publication, never on transient
gesture refresh or the audio callback. Refresh audio on sound changes only.
Keep assignments and host values through unrelated edits, update changed bound
defaults on commit and undo, and preserve the version 1 state envelope.

Extract WorkspaceAudioEngine from StandaloneAudioEngine for MIDI, renderer,
metering, reference audition and recording. Standalone alone opens devices and
adopts canvas plans. Hosted playback uses processBlock and the DAW clock.
Remove the parameter-only editor and duplicate renderer/queue. Keep automation
as a secondary view. Verify native edits, undo, keyboard audio, editor lifetime,
host restore, and control retention with the actual processor.

### Workspace review

- StandaloneAudioEngine shrank from 407 to 186 lines. WorkspaceAudioEngine
  (244) owns renderer-facing services. Only the device subclass adopts
  pending standalone plans. The plug-in sends sample offsets and maps scheduled
  UI events to the next host block.
- CycleV2Plugin.cpp went from 405 to 420 lines. AutomationPanel (121) owns
  rows and assignment menus. PatchControls compares authored values independently
  of live targets. A committed sound change rebuilds the hosted plan and resets
  voices. Layout and presentation publications update the session snapshot
  without replacing audio. Playback and transient gesture updates never serialize.
- NodeWorkspace (955 to 972) still composes the canvas, keyboard and reference
  tools. NodeCanvas (3753 to 3759, header 497 to 499) only gains document
  injection and a duration query. The existing dispatcher, presentation model
  and renderer retain edit, invalidation and duration policy. ComparisonDock
  (885) changes engine type only. GraphCommandDispatcher (862) delegates
  presentation notifications to GraphDocument without a new graph revision.
  The audit still flags 28 files.
- The processor fixture checks audible keyboard playback, no canvas plan
  copies, layout vs audio edits, bound delay wet, unrelated output automation,
  undo and redo across editor recreation, session replacement, and pattern recall.

### Automation layout

Keep the preset and load action together at the left of a 38 px header.
A disclosure at the right opens automation beside the graph when at least
760 px remain for the workspace. In smaller windows it switches views.
Keep the graph instance alive in both cases. Use one scroll region with
16 px side insets, 32 px rows, 26 px selectors and 12 px section breaks.
Place each target beside its section heading. With no constant sources,
explain eligibility once. With sources, expose every utility slot.
Use shared precision rows with separate numeric entry and units. About
180 px of travel cannot resolve 10,000 percentage steps. Arrows adjust
one percent of range, Shift arrows 0.01 percent, and Shift drag gives
fine control. Exact values can be typed.

At 1240 × 800 the panel occupies x=816…1240 below the 38 px bar.
Its rows run from x=832 to 1224, centred at 1028. The header controls
occupy y=4…34 around y=19. At 900 × 600 the centred 680 px panel uses a
30 px stride so the empty state fits. Overflowing utility lists reserve
8 px for scrolling. With the default panel width the main track has
166 px of travel. The numeric readout keeps units outside the editable field.

AutomationPanel now owns grouping and layout (121 to 221 lines).
PropertySliderRow and PrecisionSlider own value editing and adjustment.
NodeCanvas (3759 to 3762 lines) remembers the fitted viewport revision
so resizing the hosted overview delegates to the existing fit operation
until the user changes the transform. PerformanceKeyboardChrome gives
the keys priority over empty controller slots under width pressure.
