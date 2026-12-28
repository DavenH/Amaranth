# Cycle V1 Factory Preset Library Migration

## Status

Complete for every representable preset in the expanded 276-source inventory.
Twenty presets remain blocked by Cycle V2 normalized model limits. The
converter emits no partial graphs for them. Generated
graphs omit structural no-ops, preserve authored modulation and spectral state,
and use compact, authorable, non-overlapping layouts.

## Goal

Migrate every Cycle 1 factory `.cyc` preset that Cycle V2 can represent into a
checked-in `.cyclegraph`, excluding presets already migrated. Preserve authored
state through the existing Cycle 1 migration and Cycle V2 graph boundaries,
and record unsupported features or product defects instead of silently dropping
them.

## Authoritative Implementations

- `PresetMigrator` and `Document::exportPresetJSON()` own legacy `.cyc` parsing,
  schema migration, default synthesis, and canonical Cycle 1 preset JSON.
- `scripts/port_cycle_v1_preset.py` owns the narrow translation from canonical
  Cycle 1 state into Cycle V2 graph ownership and routing.
- `scripts/simplify_cycle_v2_presets.py` owns conservative post-migration
  cleanup for both generated and previously protected factory graphs. The
  converter invokes the same cleanup before serialization so regeneration does
  not restore structural no-ops.
- Cycle V2 node definitions, graph validation, serialization, and runtime
  compilation own the target representation and acceptance contract.
- Mature Cycle 1 DSP, mesh, envelope, effect, and modulation implementations
  remain authoritative for behavior. The converter must not approximate or
  duplicate them.

## Design

Run one Cycle 1 automation session over the factory directory. For each source
preset, open the `.cyc` through the product loader and export canonical JSON.
The sweep records open/export failures independently so one malformed preset
does not prevent inventorying the rest of the library.

Classify each canonical preset before conversion:

- already migrated;
- representable by the current converter and Cycle V2 nodes;
- representable after a narrow converter mapping;
- blocked by a missing Cycle V2 feature or an ambiguous semantic mapping; or
- blocked by a Cycle 1 load/export or Cycle V2 validation/runtime defect.

Conversion is all-or-nothing per authored feature. Active layers, envelopes,
effects, modulation mappings, multisamples, or other meaningful state may not
be ignored merely to produce a loadable graph. A blocked preset remains absent
and its blocker is recorded in this TDD, `ui-bugs.md`, `audio-bugs.md`, or
`refactors.md` according to ownership.

The stable end state is a repeatable batch workflow around the existing
product export and graph converter. Canonical JSON is an intermediate build
artifact, not another checked-in preset format or compatibility layer.

### Cycle 1.7--1.8 split envelope storage compatibility

The 2014--15 presets retain envelope geometry under legacy
`AllMeshes/EnvLayer` and `AllMeshes/ScratchLayer`, while some files add a
property-only `EnvelopeProps` section. Cycle 1.7 contains both forms, so the
product version is useful supporting evidence but is not a sufficient schema
discriminator. Three archived files also report 1.2 in the header and 1.1 in
the preset root. The presence of `AllMeshes`, `ScratchLayer`, and property-only
envelope elements is therefore the authoritative structural contract; version
values are diagnostic metadata and do not select the translation alone.

`PresetMigrator` will perform a narrow ownership translation:

- preserve volume, pitch, and wave-pitch geometry from `EnvLayer`;
- restore every scratch envelope from `ScratchLayer` when that section exists,
  retaining the older `EnvSpeedMesh` fallback for presets without it;
- combine those meshes with the corresponding ordered property-only
  `VolumeProps`, `PitchProps`, `ScratchProps`, and `WavePitchProps` entries;
- translate the historical `sync` and `log` property names to canonical
  `tempoSync` and `logarithmic`; and
- preserve `OscControls` values unchanged. Its first knob is the authored
  master-volume value, so no speculative gain remapping belongs at this
  boundary. Restoring the volume envelope also restores the attenuation that
  was lost when the property-only section previously replaced it with an empty
  default mesh.

The mature legacy mesh/envelope readers and current `MeshLibrary`/`Envelope2D`
JSON readers remain authoritative. This adapter only joins geometry and
properties separated by the historical schema. It must not evaluate envelope
curves or alter gain semantics. The stable deletion target is the existing
duplicate envelope restoration in `Envelope2D::readJSON`; once envelope meshes
have one canonical restore owner, this join can feed that owner directly.

### Legacy effect and Guide coordinate versions

Legacy Guide, Waveshaper, and IR Modeller meshes share `Mesh::updateToVersion()`
as the authoritative coordinate migration. Only mesh versions in the original
`[1.0, 1.1)` interval store two-dimensional coordinates in `time` and `phase`
and require translation to `phase` and `amp`. The 2014--15 archive stores
decimal versions from 1.2 through 1.8 and already uses the current coordinates.

`PresetMigrator` must retain the XML version as a floating-point value while
deciding whether to apply this translation. Truncating `1.8` to integer `1`
misclassifies the newer mesh, rotating its coordinates and producing the
collapsed Guide and IR Modeller shapes. Successfully translated pre-1.1 meshes
are marked with the current mesh format version, matching
`Mesh::updateToVersion()`; newer meshes pass through unchanged.

### Arbitrary legacy modulation matrices

Cycle 1's `ModMatrixPanel::route()` is authoritative for matrix semantics: each
valid `(input, output, dimension)` tuple assigns one source to one destination
axis, and tuple order has no meaning. The 2014--15 library contains reordered
default matrices, intentionally sparse destinations, per-destination MIDI CC
sources, and Utility inputs. Comparing the serialized list against one fixed
ordering therefore rejects representable state.

Cycle 1 canonical export must include the twenty live Utility knob values owned
by `ModMatrixPanel` alongside inputs, outputs, and mappings. This is narrow state
exposure only; the mature legacy document loader remains responsible for
restoring the knobs before export. Current JSON reads restore the optional array
and retain zero defaults when older canonical data omits it.

The converter decodes each valid output ID to its exact retained Trimesh or
Envelope axis. One Modulation Triple attached to Voice Context carries the
modal source for each axis, including a constant at the authored morph position
when an axis is usually unmapped. Minority mappings use a target-local
Modulation Triple connected directly to the affected axes; this represents up
to three overrides without a row of redundant single-source nodes. An absent
tuple remains the node's authored constant. This reuses Cycle V2's existing
explicit modulation inputs and source runtime unchanged. MIDI input 101 remains
Mod Wheel, other 100--199 inputs become their numbered MIDI CC, and valid
Utility inputs 200--219 become their exported constant values. Historical
input IDs above the twenty actual Utility knobs were never driven by
`updateDsp()` in Cycle 1 and therefore retain the authored morph position.
Conflicting sources for one destination axis and references to unavailable
live Utility state remain explicit blockers.

The stable end state is native Cycle V2 graph modulation: there is no runtime
legacy matrix adapter. Generated layout keeps each override Triple adjacent to
its consumer, above magnitude/time targets or below phase targets, and avoids
routing control cables through unrelated nodes.

### Layer enablement

Cycle 1's `properties.active` is authored layer state for connected or populated
layers. Cycle V2 stores it as an `enabled` parameter on each retained Envelope
and Trilinear Mesh node and exposes that parameter through the enable action in
the expanded editor header. Empty spectral meshes and inactive unconnected
Envelopes are omitted under the no-op rules below.

The source node remains the sole durable owner. Runtime translation happens at
the existing DSP-configuration boundary:

- a disabled time-domain Trilinear Mesh publishes zero;
- a disabled spectral Trilinear Mesh derives its immediately downstream
  Add/Multiply topology, following one optional Pan, and publishes the operation
  identity: zero for phase/additive magnitude and one for multiplicative
  magnitude;
- a disabled Envelope publishes its purpose identity: one for volume, normalized
  `0.5` for pitch, and zero for generic control. A disabled scratch Envelope is
  treated as unavailable by the attached Trimesh so traversal falls back to
  voice time, matching Cycle 1.

The Pan node does not gain a second independently editable enable flag. The
factory already receives the immutable graph and node ID while preparing DSP,
so this is narrow topology translation rather than duplicated layer state.
Changing the source parameter or operation topology rebuilds the immutable
execution configuration; audio processing performs no graph lookup. Once
native Cycle V2 layer stacks own a first-class layer object, this downstream
inspection is a deletion target and `enabled` moves unchanged with that owner.

### Generated graph layout

Generated coordinates are durable preset presentation, not incidental output.
The converter owns a deterministic layout pass after semantic graph assembly.
It uses the production compact-node footprints from `naturalSizeForNode()` as
the acceptance authority and conservative shared cell/gap constants rather
than hand-authored coordinates for individual presets.

The main audio path reads left to right: Voice Context and time sources, FFT,
spectral fan-in, IFFT, effects, and Output. Magnitude meshes sit in aligned rows
above their accumulator operations; phase meshes use corresponding rows below.
Layer stacks remain in monotonic lanes because the operation rotator always
keeps its output on the right; a generated switchback would otherwise persist a
layout the user could not reproduce. Voice Context configuration sources occupy
one ordered column to its left, matching the destination-port order: Modulation
Triple, Unison, pitch Envelope, and the inherited scratch Envelope when present.
Voice Context is vertically centred against that compact stack, and the audio
mesh chain continues to its right. Scratch Envelopes assigned to individual
Cycle 1 mesh channels remain local attachments in a separate auxiliary lane.

Cycle 1 `scratchChannel` is authoritative per time, magnitude, and phase layer.
The converter attaches each effective scratch Envelope only to meshes selecting
its channel; a complete common fanout may collapse to the equivalent Voice
Context default. A missing or inactive scratch Envelope leaves the corresponding
scratch port unconnected and uses voice time. An active scratch entry with a
missing canonical mesh blocks conversion instead of borrowing Cycle V2's
default volume-envelope geometry.

The layout contract is mechanical: no compact node rectangles overlap after
Cycle V2 resolves their natural sizes, ordinary horizontal gaps are consistent,
the signal spine and accumulator lanes are monotonic, and generated port-side
overrides are reachable through the corresponding compact control. This is a
converter-specific presentation pass; it does not duplicate canvas routing or
become a hidden runtime auto-layout system. If user-authored graphs later need
automatic organization, extract a shared service around `naturalSizeForNode()`
and delete the converter-local footprint policy.

### General inline Pan

Cycle V2 already presents Pan as a cable-inline operation. Its current
`SpectralLayer` name and validator/runtime restriction are an incomplete
implementation, not evidence that time-layer panning has no graph destination.
Generalize that existing operation to accept time signals and apply the mature
`Arithmetic::getPans` channel gains without changing its spectral magnitude and
phase contracts. The three remaining presets then place Pan immediately after
each time Trimesh and before layer summation.

Pan is only stereo placement. It owns no spectral range or operation mode, and
a centred Pan is a graph no-op in every domain. The converter emits the inline
Pan node only when the authored value differs from `0.5`.

Spectral Trimesh owns Cycle 1 `range` (also called width) as a normalized
parameter and exposes it in the expanded editor. The mature
`SpectralLayerCore` remains authoritative for phase scaling and magnitude
shaping. Additive versus multiplicative magnitude behavior is inferred from
the downstream Add/Multiply topology, following one optional inline Pan; it is
not duplicated as node state. Disabled spectral Trimesh output uses that same
topology to select zero or multiplicative identity.

The graph loader provides a narrow compatibility translation for existing V2
graphs that stored `range` and `mode` on Pan: it ignores the obsolete Pan mode,
moves range to the directly upstream Trimesh after edges are loaded, and emits
only canonical Pan state on the next save. The stable end state deletes this
read-only translation when pre-correction V2 graph compatibility is retired.

### Authorable cable geometry

Persisted port sides must be states reachable through the production compact
node controls. Add/Multiply inputs use only the four operation layouts;
Trimesh outputs use only the output-side cycle; single-input/single-output
effects use only `NodePortLayout`; and FFT/IFFT retain definition-owned sides
until they expose a rotator. Envelope gains the same output-side control as
Trimesh, with its purpose icon shifted left so both header symbols remain
separate. Generated volume Envelopes retain the ordinary right output.

The converter aligns the main signal path by actual port centres rather than
node centres. FFT magnitude/phase outputs, their serial operation lanes, IFFT
inputs, the post-IFFT chain, and Output share the corresponding y coordinates.
Layer meshes centre over the operation input they feed. Auxiliary Envelopes
sit near their consumers without occupying the main cable corridor.

The production `NodeCanvasScene` cable path is the acceptance authority for
signal-cable/node intersections. Generated layouts keep every ordinary audio
or control cable out of unrelated compact node bounds. Domain-context fanout,
configuration attachments, and processing attachments are excluded because
their distribution/bundle geometry is distinct; missing obstacle-aware routing
for domain-context fanout is recorded in `ui-bugs.md`.

A direct two-Trimesh spectral operation uses a vertical operand column feeding
a right-hand Add or Multiply through default right-to-left ports. A scratch
Envelope shared by that column sits to its left and centers across the targets,
so its fanout does not cross either node. Port rotations remain available for
longer accumulator chains where vertical clearance requires them. The explicit
global-audio lane stays below and near the left side of the voice graph instead
of being pushed below the deepest spectral auxiliary.

### Empty spectral-layer identity

An authored spectral layer with no mesh vertices has no spectral content.
Emitting Trimesh, Pan/range, and operation nodes for that empty branch obscures
the effective graph without preserving additional behavior. The converter
omits empty magnitude and phase branches and carries the corresponding FFT
output directly to the next non-empty operation or IFFT.

If both spectral branches contain no non-empty layer, the converter also omits
the FFT and IFFT nodes and connects the time-layer result directly to the
post-oscillator processing chain. Non-empty spectral layers retain their Pan,
range, operation topology, enablement, model, and guide/scratch ownership.

### Volume Envelope cable approach

When volume processing is active, generated volume Envelopes occupy a row below
and to the left of Multiply. The active Envelope is the rightmost sibling, one
standard gap from Multiply, so its normal right-side output approaches the
lower-left operation input without reversing direction or overlapping the node.
Inactive, unconnected volume Envelopes are omitted as structural no-ops.

### Inactive unconnected Envelopes

An inactive Envelope with no connection contributes no state to the rendered
graph. The converter omits these nodes regardless of purpose. Active and
connected Envelopes preserve their model and parameters.

### Post-migration structural cleanup

The checked-in library receives the same conservative structural pass as newly
converted graphs. It removes an isolated non-Output node only when no edge,
Guide assignment, signal probe, or audio binding references it. A Guide resource
is removed only when it has no assignment; heatmaps are retained while any
remaining Guide uses them.

A graph whose only Trimesh nodes are empty time layers and whose remaining node
kinds cannot generate or process nonzero content collapses to a single Output.
When an empty time mesh and FFT only provide zero inputs to additive spectral
accumulators, the graph instead starts in spectral Voice Context: the seed,
FFT, and first zero-input Add nodes are removed, each first populated spectral
Trimesh receives context directly, and its signal continues downstream. This
rewrite refuses non-empty time meshes, Multiply branches, ambiguous fan-out,
and removed nodes with probes, Guide assignments, or audio bindings. A direct
FFT-to-IFFT magnitude/phase pair is bypassed only when neither transform has
another branch or external reference. Legacy range stored on a centred Pan is
transferred to its upstream Trimesh before the Pan is removed.

### Large individual Unison layouts

Cycle 1 stores individual voices independently of its ten-position group
order control. Keep the group control, knob mapping and jitter table unchanged.
Use the ordered voice model as the sole individual count, allowing all 36
voices in Angry Lead. Replace the group bound in individual decoding, editing,
layout and rendering. Size oscillator state during preparation for the actual
lane count, with no allocation during playback. Verify every converted voice
against canonical export and exercise rendering past the tenth lane. Reject
oversized or non-normalized models without writing partial presets.

### Individual detune outside the knob range

Group jitter in `UnisonCore::makeGroupLayout` can push an outer voice
past either endpoint. Cycle 1 stores the resulting `finePct` as `fine`
and in individual mode computes cents as `width * (2 * fine - 1)`.
The nine remaining Unison sources span −0.013542 to 1.030008. Their actual
tuning spans −28.7495 to +32.4728 cents across the authored widths. Cycle V2
validates individual positions in [0, 1] and clamps them again in DSP.
Clipping to the knob range would change the outer voices. Group jitter is
already supported independently of the individual model.

## Lifecycle And Ownership

- Cycle 1 owns `.cyc` loading and canonical export on its GUI/message thread.
- Each export batch rebuilds and launches the current Cycle 1 target so recent
  `PresetMigrator` schema fixes cannot be bypassed by a stale application bundle.
- The batch driver owns only command sequencing, artifact paths, and a result
  report; it contains no preset-domain translation.
- The converter owns offline type/value/routing translation. The Cycle V2
  `GraphSerializer` owns final `.cyclegraph` defaults, model versions, numeric
  spelling, and formatting; the converter normalizes only line endings after
  invoking it. Re-serializing converter output must therefore be byte-identical.
- Cycle V2 owns load, validation, compilation, save/reload canonicalization,
  preview, and audio-render verification.

## Migration Slices

1. Added a repeatable Cycle 1 factory-library export sweep and inventoried every
   source preset against existing Cycle V2 migrations.
2. Added converter diagnostics that enumerate unsupported authored features
   without mutating the source or emitting a partial graph.
3. Added narrow mappings for Cycle V2 layer stacks, Guides, Envelopes,
   Waveshaper, drawn impulse response, group Unison, EQ, Delay, Reverb,
   oversampling, oscillator controls, and fixed modulation routing.
4. Added durable Envelope and Trilinear Mesh enablement in graph, runtime, and
   expanded-editor UI ownership.
5. Repeated conversion and Cycle V2 load/compile/save/reopen verification until
   only the time-domain layer-pan feature gap remained.
6. Recorded final counts, verification evidence, and deletion targets here and
   in `refactors.md`.
7. Codified compact non-overlapping generated layout, generalized inline Pan
   to time signals, and migrated the final three presets.
8. Restricted generated port overrides to authorable states, removed neutral
   time Pan, aligned connected ports, and added whole-library rejection of
   ordinary audio/control cable crossings through unrelated nodes.
9. Elided 79 empty additive phase layers from the regenerated graphs and routed
   volume Envelope cables monotonically into Multiply.
10. Move spectral range from Pan to Trimesh, infer magnitude mode from graph
    topology, omit every centred Pan, empty spectral Trimesh, redundant
    FFT/IFFT pair, and inactive pitch Envelope, expose range in the expanded
    Trimesh editor, and add undoable Stop Panning authoring.
11. Audited all 230 checked-in factory graphs and applied the shared conservative
    cleanup to generated and protected content. Added a whole-library invariant
    covering isolated nodes, unused Guides, empty spectral meshes, centred Pan,
    empty time seeds, direct transform round trips, loading, and compilation.
12. Promoted the remaining additive empty-time spectral seeds to spectral Voice
    Context, removed their zero FFT/Add scaffolding, and horizontally compacted
    the downstream graph while preserving authorable port positions.
13. Audited the expanded 276-file 2014--15 Cycle 1 library, joined split legacy
    envelope geometry and properties, restored `ScratchLayer` stacks, and added
    focused canonical plus live-document regressions for envelope and master
    control restoration.
14. Preserved decimal legacy mesh versions before applying the mature pre-1.1
    Guide/effect coordinate migration, preventing 1.2--1.8 Guide, Waveshaper,
    and IR Modeller meshes from being rotated as version 1 data.
15. Removed the stale IPP-only gate around per-voice sinc setup and tail
    finalization, allowing AcidStab3's authored realtime sinc mode to use the
    existing JUCE/Accelerate resampler on Apple Silicon. Also restored the
    resampler's intended exhausted-window rejection boundary before its source
    copy so invalid state cannot become realtime memory corruption. Restored the
    downsampled output count lost in the Accelerate oversampler port so cyclical
    oscillator tails wrap only their produced samples.
16. Restored individual-mode Unison conversion as structured voice state. The
   Blinding migration now carries all ten authored detune, phase, and alternating
   hard-pan values into the shared Cycle DSP layout instead of substituting the
   default group layout. The initial migration rejected presets above ten voices.
17. Rebuilt Cycle 1 after the v1.8 envelope/effect compatibility changes and
   regenerated a five-preset review batch. Removed the invented default scratch
   model, preserved per-mesh `scratchChannel` routing including two-channel
   presets, carried the shared Cycle 1/Cycle V2 voice-length unit value unchanged,
   and reorganized Voice Context attachments into a compact left-hand stack.
18. Canonicalized the obsolete Cycle 1 pitch-envelope modulation destination
   `401` to its current `450` identifier at the converter boundary. This keeps
   the existing Cycle V2 Modulation Triple path authoritative and admits the
   replacement Blinding preset without treating its ordinary ModWheel mapping
   as an unsupported modulation feature.
19. Folded the reviewed Blinding arrangement into the generated-layout rules:
   direct spectral operands stack vertically with default ports, their shared
   scratch Envelope fans out from the left, and the global lane stays closer to
   the main graph. Routed final converter output through Cycle V2's serializer
   so the first ordinary save no longer rewrites legacy precision, defaults,
   model versions, and JSON shape across the whole file.
20. Added a second four-preset review batch: Acid Loop, Ambi Wave, Rise and
    Shine, and Woaio. Generalized shared scratch-envelope placement across
    consumers in different columns so the envelope remains left of the whole
    fan-out instead of sending control cables across intermediate nodes. Replaced
    the first review fixture's ineffective duration-existence checks with exact
    Voice Context parameter assertions.
21. Added arbitrary per-destination modulation conversion using native Cycle V2
    Modulation Triple inputs, a collision-safe lowercase kebab-case batch tool,
    explicit normalized-model diagnostics, and the remaining 236 representable
    expanded-library graphs. The ten reviewed graphs were preserved unchanged.
22. Separated individual voice capacity from group order and converted the ten
    large layouts. Updated the converter for current Unison geometry and port
    order. The converter follows the signal path when placing Gain, wet effects
    and Global Out. Preview generation now recognizes Global Out.

## Verification

- Every `.cyc` opens and exports through Cycle 1, or has a recorded failure.
- Every emitted `.cyclegraph` parses, validates, compiles, and survives a
  Cycle V2 save/reload cycle.
- Converter tests cover every newly translated feature family and reject
  unsupported active state.
- Representative presets receive focused state and audio assertions where a
  successful compile alone cannot prove the mapping.
- No existing migrated graph is overwritten, including local user changes.
- `git diff --check`, applicable Python tests, Cycle V2 semantic tests, and the
  standalone build pass.
- The expanded Cycle 1 library sweep exports all 276 files through the product
  loader with zero failures. For all 75 property-split presets, source and
  canonical volume, pitch, wave-pitch, and scratch vertex/layer counts match;
  all authored `OscControls` values match exactly.
- A second 276-file product sweep compared all 28,924 Guide, Waveshaper, and IR
  Modeller vertices against their source XML coordinates with zero differences.
  Focused migration tests cover both a true version-1 coordinate conversion and
  unchanged 1.7/1.8 coordinates through canonical and live-document loading.
- The regenerated five-preset review batch loads and compiles with exact
  Cycle 1 voice durations of 1.450489, 1.266986, 0.998458, 1.121317, and
  1.521729 seconds.
  App-rendered screenshots confirm restored effect curves, compact Voice Context
  fan-in, and local placement for the two channel-specific scratch Envelopes.
- The second four-preset review batch loads and compiles with exact Cycle 1
  voice-length unit values. With Voice Context active, Cycle V2 realizes them as
  1.386431, 1.266986, 4.042836, and 4.463208 seconds. Production-size canvas
  captures cover an absent scratch connection, a shared scratch fan-out across
  four meshes, a four-layer magnitude chain, and short and long global effects
  lanes.
- The focused resampler regression recreates the exhausted source window and
  passes without an invalid copy. The oversampler regression checks the exact
  wrapped-tail extent. The AcidStab3 live fixture holds MIDI note 41 for four
  seconds and requires non-silent realtime output without a crash.

## Current Inventory

- Original Cycle V2 migration inventory: 229 source `.cyc` files. The expanded
  Cycle 1 compatibility inventory now contains 276 files; producing or updating
  Cycle V2 destinations for that expanded set is a separate migration pass.
- Existing source-derived Cycle V2 graphs protected from regeneration:
  African Horn, Alto Sax, Baroque Flute, Stengah, and the Subbass parity graph.
- Direct canonical migrations: 229. Four early ZIP-container presets
  (`guitar-1`, `punk-2-a`, `punk-2`, and `simple-2`) are unwrapped at the file
  boundary and passed to the existing XML migrator; later header+gzip XML/JSON
  documents continue through the existing path.
- Cycle 1 live-document crashes discovered while establishing the direct
  boundary: `calming-keys` and `cluck-2`; tracked in `ui-bugs.md`.
- New checked-in migrations: 224. Together with the five protected prior
  migrations, all 229 Cycle 1 sources have a Cycle V2 destination. The bundled
  library contains 230 graphs because `spectral-reference.cyclegraph` is a
  native Cycle V2 reference rather than a Cycle 1 migration.
- Every new graph preserves all populated time and spectral meshes and all
  connected volume, pitch, and scratch Envelopes, including meaningful inactive
  layer state. The converter omitted 60 empty magnitude meshes, 79 empty phase
  meshes, 183 inactive unconnected pitch Envelopes, and 622 centred Pan no-ops.
  Fifty-one presets with no populated spectral layer omit the FFT/IFFT pair.
  Modulation blue-axis routing preserves the legacy distinction between
  velocity (input 2) and mod wheel (input 101).
- The post-migration audit removed 133 inactive, unconnected Envelope nodes and
  142 unassigned Guides. It also removed one empty spectral branch, two remaining
  centred Pan nodes, and one direct FFT/IFFT round trip. Nine wholly silent
  presets (`by-myself`, `empty`, `env-test`, `envelope-test`, `layers`, `now`,
  `power`, `sitar-model-1`, and `speed-test`) now contain only Output. The final
  68 empty time seeds were removed: three through user-authored reference edits
  and 65 through the conservative shared cleanup pass.
- Remaining migration blockers: none. `crash`, `cymbal`, and `downfall` retain
  their two active time layers and opposite stereo placement through the
  generalized inline Pan operation and the authoritative
  `Arithmetic::getPans` gain law. The direct-spectral Japan Drum graph exposes
  an open prepared-oscillator bit-exactness regression recorded in
  `audio-bugs.md`; its magnitude is below `3.1e-8`, but the exact host-partition
  contract remains intentionally failing until the runtime boundary is fixed.
- All ten large individual Unison presets now have factory graphs. The
  177 voice records include `angry-lead` (36), `octave-lead` (12),
  `saw-lead-3` (13), `silver` (19), `silver-2` (26), `snappy-saw` (12),
  `squishy-saw` (12), `string` (18), `string-2` (18), and `supersaw` (11).
  The inactive group order stays within 1–10. Individual playback uses all
  stored voices.
- The replacement `Blinding.cyc` is emitted as `blinding.cyclegraph`. Its v1.3
  matrix uses the obsolete pitch-envelope output ID 401; the converter
  canonicalizes that representation to ID 450 before recognizing its standard
  ModWheel-based Modulation Triple mapping.
- Of the 276 sources decoded by the Cycle 1 document reader, 256 now pass
  conversion validation. The original expanded migration covered 246.
  These counts track source compatibility across library revisions, including
  archived graphs. Twenty sources still have values outside normalized ranges.
  - individual Unison values outside Cycle V2's normalized model:
    `aah`, `calming-keys`, `esurience`, `esurience-2`, `ping`, `pwm-lead-2`,
    `syn-brass-2`, `trance-stab-4-b`, and `trance-stab-6`;
  - IR vertices outside the normalized curve domain: `bass-5`,
    `bass-trumpet`, `brasshat`, `harpsichord-3`, and `saxophone-2`; and
  - negative Guide sharpness outside the normalized curve domain: `dicey`,
    `tanpura`, `tanpura-pad`, `tanpura-pad-2`, `tanpura-pad-3`, and
    `tanpura-pluck`.
- Thirty-four emitted presets require non-default per-destination modulation.
  They use 65 target-local Modulation Triples in total; every other retained
  destination inherits the modal attached Triple. The generated 236-graph set
  has no compact-node overlaps. The only overlap in the current 246-graph root
  library is in the protected reviewed `acid-loop.cyclegraph`.

## Final Verification

- For the large layouts, all 177 ordered detune, pan and phase triples agree
  with canonical Cycle 1 export to the graph serializer's five decimal places.
  Re-serialization is byte-stable for all ten graphs. The standalone app
  generated spectrum thumbnails and reopened and compiled every graph. Each
  offline render produced finite, non-silent audio on both channels. A separate
  isolation test confirms voice 36 reaches the right channel with its own phase.
- Converter and batch migration tests passed all 69 cases. The shared DSP and
  focused Cycle V2 Unison suites passed 11 and 18 cases respectively.

### Earlier library verification

- Converter unit tests: 66 passed, including legacy pitch-envelope modulation,
  reordered and sparse matrices, MIDI CC, Utility, channel-pressure overrides,
  conflict rejection,
  direct spectral operand layout, serializer idempotence, empty magnitude and
  phase meshes, shared scratch fan-out across columns, all-empty spectral
  stacks, centred Pan, range ownership, and inactive pitch Envelope omission.
- Cycle 1 archive migration tests: 111 assertions across 5 cases passed.
- Cycle V2 layer enablement tests: 14 assertions across 2 cases passed.
- The focused layout coverage passes 308,437 assertions across 9 cases,
  covering compact node overlap and actual production cable paths across all
  224 regenerated graphs.
- Focused graph/preset coverage passes 370,085 assertions across 6 cases;
  Envelope/output-layout authoring and hit routing pass 54 assertions across 4
  cases.
- Cycle V2 Pan tests: 169 assertions across 11 cases passed, including direct
  time processing, chained oscillator rendering, and a two-update cable edit,
  commit, downstream effect, and undo sequence.
- Native Cycle V2 batch verification: all 224 generated destinations loaded,
  compiled, saved, reopened, and compiled again; 1,120 automation operations
  completed with zero failures across the batch sessions.
- Empty-time spectral promotion: 12 simplifier unit cases passed; the 230-file
  structural load/validate/compile invariant passed 6,375 assertions, and the
  compact-node/cable-layout invariant passed 261,878 assertions. The full suite
  passed 896 of 897 cases; the sole exact-float Japan Drum partition failure is
  tracked in `audio-bugs.md` with a focused reproduction.
- The spectral Trimesh range automation fixture passed 12 commands, including
  a real drag, visible-state update, commit, and undo, and captured the expanded
  editor at `/private/tmp/cycle-v2-spectral-trimesh-range.png`.
- Post-migration simplifier and converter tests pass all 38 cases. The
  whole-library structural invariant loads and compiles all 230 presets and
  passes 5,813 assertions.
- Production-size macOS captures include the final authorable Envelope and
  operation layout in `/private/tmp/cycle-v2-layout-thrash-final.png`, and the
  empty-phase bypass plus down-left volume Envelope placement in
  `/private/tmp/cycle-v2-phase-bypass-alto-sax-1.png`.
- The expanded 246-preset current library opened and compiled in one Cycle V2
  application session; all 492 open/assert automation commands passed. A
  production canvas capture of `satisfaction.cyclegraph`, the densest emitted
  modulation case with seven local override Triples, is stored at
  `/private/tmp/cycle-v2-satisfaction-layout.png`.
- Standalone Cycle and Cycle V2 builds passed on macOS.
- The complete Cycle V2 binary passes 612 of 615 cases. The three unrelated
  failures are `african-horn.cyclegraph` lacking newly explicit default
  `enabled` fields and two pre-existing Stengah probe expectations for a probe
  that is no longer present in the graph.

## Completion Criteria

- All source presets are accounted for by destination graph or explicit
  blocker.
- No active authored feature is silently discarded.
- All representable presets are checked in and discoverable as factory content.
- Remaining limitations identify the missing Cycle V2 feature or precise
  defect and the authoritative implementation needed to resolve it.
- Batch/export scaffolding is either retained as a narrow reusable tool or
  removed; temporary canonical JSON and reports are not checked in.
