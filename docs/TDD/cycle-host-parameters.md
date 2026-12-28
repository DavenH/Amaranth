# Cycle host automation

In progress. Cycle 1 exposes the 30 controls below. Strata at 1fbbda4f
reported 2,112 parameters with 32 visible cells and the original Bypass
and Program IDs. The two-instance host test covers utility isolation,
Blue, delay and detune recall. The JUCE binding test exercises silent
host refresh, coalesced block updates and balanced native gestures.
Delay mixer edits retain pending echoes. Realtime instrumentation and
the remaining delivery gates below are still open.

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

### Cycle 1 candidates in priority order

| Group | Proposed ID and flat name | Unit and audio contract |
| --- | --- | --- |
| Morph | `morph.blue` · Morph Blue (Mod Wheel) | % of the existing CC1 source, follows patch routing |
| Modulation | `mod.utility01` … `mod.utility20` · Modulation Utility 01 … 20 | % per existing matrix input, inert when unassigned |
| Unison | `unison.detune` · Unison Detune | 0–70 cents from MaxDetune |
| Unison | `unison.spread`, `unison.phase`, `unison.jitter` · Unison Pan Spread, Unison Group Phase, Unison Jitter | % of group controls, stored while individual mode is active |
| Effects › Delay | `delay.wet`, `delay.feedback`, `delay.spin` · Delay Wet, Delay Feedback, Delay Spin | % of the corresponding controls |
| Effects › Reverb | `reverb.wet`, `reverb.width` · Reverb Wet, Reverb Width | % of knob travel, preserve wet gain scaling |

This is a proposed 30-control surface. Release each family only with audible
proof. Follow with EQ gain and frequency (dB and Hz), waveshaper gains and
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

### Cycle 2 assignments

Use a fixed bank of typed slots, each with its own stable ID and unit, e.g.
`morph.01.red`, `mod.01.amount`, `unison.01.detune`, `delay.01.wet`.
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
