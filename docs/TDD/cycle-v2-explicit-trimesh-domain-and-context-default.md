# Cycle V2 Explicit Trimesh Domain And Context Default

Status: Complete

## Scope

Each Trimesh declares its signal type. Magnitude meshes also declare how
to shape harmonic values and which polarity to display. The expanded editor
exposes the choices as undoable header pills. Graph arithmetic is independent
of those choices. A single Voice Context applies to the graph without extra
edges. Multiple contexts require explicit assignment and at most one can
be active.

## Parked Proposal: Multiple Oscillators

Multiple Voice Contexts represent independent oscillators, but cross-context
cycle and spectral arithmetic is not yet defined. Spectral multiplication at
different pitches has no agreed bin/phase alignment contract. A future design
may introduce a per-synth-voice, post-oscillator combination phase where the
materialized outputs of independent contexts can be added or amplitude-
modulated before different polyphonic voices are mixed.

This implementation does not approximate that behavior. At most one Voice
Context may participate in oscillator regions. Additional Voice Context nodes
may exist but remain inactive until explicitly selected in a multi-context
graph; selecting a second context is a validation error.

## Semantic Contract

### Trimesh type

`signalType` is authoritative for the Trimesh output domain:

| Value | Output domain | Default polarity |
| --- | --- | --- |
| `time` | Time | Bipolar |
| `spectralMagnitude` | Spectral magnitude | Unipolar |
| `spectralPhase` | Spectral phase | Bipolar |

The shared three-segment pill edits this durable parameter through
`GraphCommandDispatcher`. Changing type preserves existing cables so ordinary
validation can identify incompatible destinations; it does not silently rewire
the graph.

### Magnitude mode and polarity

The magnitude choices in the Trimesh header edit `magnitudeMode`. Additive
(`spectrum`, the default) produces harmonic amplitudes. Filter (`filter`)
shapes existing harmonics with per-harmonic multipliers. Both support
Unipolar and Bipolar. The mode controls scaling independently of the
downstream Add or Multiply node. The stored values remain unchanged.
Phase meshes keep their Absolute and Velocity choices. Time meshes hide Mode.

The audio raster stays in the Cycle 1 range of zero to one. Applying
polarity before the range curve would clip the negative half of a filter.
The compiler records the source and any intervening Pan nodes through
single-input arithmetic. The prepared source configuration supplies the mode,
range, polarity and enabled state. All branches read the same shape, including
a mesh connected to both Add and Multiply. Each branch retains its own pans.

For canonical magnitude `x`, let `d` be `magnitudeDynamicRange(range)`,
`q = x^d`, `s = 2^d` and `a` be the harmonic-count additive scale.

| Mode | Unipolar | Bipolar | Disabled or fully panned away |
| --- | --- | --- | --- |
| Additive | `q * s * a` | `(q * s - 1) * a` | 0 |
| Filter | `q` | `q * s` | 1 |

The bipolar midpoint is zero in Additive and unity in Filter. Pan follows
the same mode when interpolating toward the neutral value. The preview and
audio paths share the source setting.

### Voice Context assignment

- With exactly one Voice Context, every cycle-generator source without an
  explicit context edge uses that context in the compiled plan. No implicit
  edge is added to `NodeGraph` or serialized output.
- With more than one Voice Context, no default is inferred. Participating cycle
  generators require explicit context edges.
- A multi-context graph may activate only one distinct Voice Context. Edges
  from a second context to any cycle generator are rejected until the parked
  oscillator-combination boundary is designed.
- Unconnected extra Voice Contexts compile as inactive configuration nodes and
  do not create oscillator regions.

The existing compiler-owned `GraphStepInput`/oscillator-region relationship is
the narrow boundary for inferred ownership. Domain resolution must not inspect
Voice Context parameters or traverse downstream consumers for Trimesh type.

## Migration

`GraphSerializer` preserves an explicit `magnitudeMode` even when the graph
changes. Legacy resolution happens once on load.

- Format 6 derives missing signal types from context and wiring. Legacy
  `additive` maps to `spectrum` and `multiplicative` maps to `filter`. Missing polarity uses
  the original Unipolar and Bipolar defaults respectively. The loader removes
  obsolete mode, domain and redundant single-context edges.
- For an old automatic choice or a missing magnitude mode, follow Pan and
  single-input arithmetic. Only Multiply consumers select Filter. Mixed
  legacy branches had different shapes per consumer. One node cannot express
  both, so Additive wins independently of edge order.
- The Cycle 1 converter writes the layer mode before simplifying the graph.
  Removing a silent FFT and initial Add therefore leaves an Additive mesh
  even if it next feeds Multiply.
- Refresh clean factory graphs only when the entire diff consists of adding
  `magnitudeMode` fields. Older graphs keep their existing sound on load
  where it can be represented. Changing previously ported layers to recover
  Cycle 1 levels needs a separate review of gain and polarity.

## Authoritative Implementations

- `GraphDomainResolver` owns concrete signal-domain propagation.
- `GraphValidator` owns legal port/domain connections and the temporary
  one-active-context limit.
- `GraphCompiler` owns implicit single-context lowering and oscillator-region
  assignment.
- `TrimeshBlockwiseDsp` owns mature mesh point scaling. Preview renderers pass
  authored polarity for semantic display; audio renderers retain its native
  unipolar magnitude raster. `SpectralMagnitudeTransfer` reads the prepared
  mesh configuration and applies the shape to each operand.
- `SpectralLayerCore` retains the mature range, pan, and neutral-identity math.
- `GraphRenderSemanticResolver` and `TrimeshRenderProfile` remain the shared
  compact/expanded visual contract.
- `PropertySegmentedSelector` remains the shared pill implementation.
- `port_cycle_v1_preset.py` remains authoritative for Cycle 1 conversion.

## Complexity

Parameter reads and single-context lookup are O(1) per node after compile-time
graph scans. Transfer lowering walks only the transparent upstream chain of
each spectral arithmetic input. Live selector edits use the existing parameter
command path and do not clone a graph, serialize state, or scan mesh vertices.
Each consumer transforms only its own operand buffer with preallocated vector
operations; DSP work remains unchanged in asymptotic cost and allocation
behavior.

## Deletion Targets

- Voice Context `domain` parameter and domain selector.
- downstream spectral-domain inference for Trimesh.
- Trimesh `spectralMode` and its Auto/Add/Multiply selector.
- Pan `mode` persistence and downstream mode inference in compilation and DSP.
- converter-authored single-context source edges.

## Completion Criteria

- [x] New Trimeshes expose Type and applicable Polarity pills and publish each
  edit through one undoable command.
- [x] Trimesh output domains come only from `signalType`; incompatible existing
  cables remain visible and fail validation.
- [x] Polarity and Add/Multiply are independently represented in all four
  combinations without changing the mature magnitude-raster input range.
- [x] Mode changes survive save and undo. One mode applies across divergent
  consumers. The compiler and Pan configuration no longer infer shaping from
  Add or Multiply.
- [x] One Voice Context is inferred without durable source edges.
- [x] Multi-context graphs require explicit assignment and reject a second
  active context.
- [x] Legacy graph loading and Cycle 1 conversion map the two historical
  magnitude combinations and phase/time behavior to explicit semantics.
- [x] Clean factory presets contain no redundant single-context source edges or
  removed mode/domain parameters; user-modified presets remain untouched.
- [x] Focused tests, standalone build, native automation, production-size
  screenshots, style checks, and `git diff --check` pass.

## Verification

- All 63 focused C++ cases passed with 13,091 assertions. The fixed-frame
  test verifies Additive scaling through Multiply after a save and reload,
  then checks that undo restores the previous Filter render.
- All 82 Cycle 1 converter and graph simplifier tests passed.
- The standalone Debug app completed 27 steps in the signal-semantics
  automation fixture, including a Filter click, Phase visibility and undo.
- The graph, preset and spectral selection passed 233 of 254 cases. A clean
  build of `bacd4ce1` reproduced the same 21 failures in 252 cases.
- All 219 active factory presets loaded through CycleV2GraphMigrator. In
  109 files the only changes were 380 mode fields. The other 110 files
  also had unrelated differences and were left intact.

## Magnitude mode review

Sharing the selector bindings and layout reduced the expanded editor from
735 to 685 lines. Removing operation-based transfer selection reduced
GraphCompiler from 1568 to 1555 lines. The source lookup through Pan is
shared by render semantics and Pan configuration. No additional graph node,
audio-thread allocation or per-sample parameter lookup is needed.
