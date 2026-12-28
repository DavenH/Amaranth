# Cycle v1 frontend in Qt Quick

**North star: get Cycle v1's actual frontend rendering and working in Qt Quick.**

Status: **supported frontend replacement implemented and verified**. Branch:
`integration/cycle-v1-qt-quick`. This is Cycle v1, not a Cycle v2 redesign.
Backend extractions and passing diagnostic tests are supporting work, not frontend completion.

## Product contract

- Recover roughly **95–98% of the original UI**: composition, geometry, assets,
  colors, controls and workflows. Text may depart more significantly from the
  original to improve legibility and crispness, including typography/rendering.
- Replace the JUCE visual/input tree with Qt Quick. Retain JUCE audio and mature
  data/DSP code, but no hidden old panels, forwarding bridge or copied domain algorithms.
- Diagnostic viewers and the authored-vertex sidebar are **not** accepted product UI.
- Work on the native application first. Plugin hosting is deferred; a minimal
  new JUCE `AudioProcessorEditor` shell is acceptable later, not the old frontend.
- Persist accepted parameter **model** values, not delayed view values.

## Execution priority

The supported synth frontend has reached the requested approximate visual/workflow
parity goal, with the specific limits below. This is an evidence-based scope
assessment, not a measured application-wide percentage or a claim of perfect
platform/display parity. Completed backend extractions support the real UI;
they are not independent product milestones still awaiting a new frontend.

Recorded MutedTrumpet pairs no longer reproduce the earlier Qt Waveform3D cadence
disadvantage. Latest Release also passes the sampled static-icon/Envelope-ink
continuity gate. Physical input latency and application FPS remain unmeasured;
keep that qualification without opening another profiler infrastructure project.
Further performance work should start from a concrete current reproduction.

The user's 2026-11-21 maintenance direction supersedes the old UI-test requirements:
keep tests for fundamental BLAS/numerics and complex algorithms, not UI behavior.
The migration's established pixel, model, event/lifecycle and QuickTest corpus is
retired. Do not recreate it or rerun broad suites/profile/scale matrices. Use a
targeted source/manual capture review when useful for a UI edit, keeping the
desktop undisturbed. See [the reduction contract](cycle-v1-qt-test-maintenance.md).
Historical test results below are evidence, not required maintained UI fixtures.

The maintained Qt corpus is now 491 lines covering eight headless coordinate
algorithm cases, down from 123,642 lines. Twenty unused model telemetry APIs and
their reporting helpers are also removed (450 production lines). Shared
BLAS/DSP/mesh algorithm tests are unchanged. Both app profiles build; the retained
cases pass. The remaining large Qt-local editor layer is a real maintenance
target: share command/lifecycle ownership with C1 and delete the parallel paths,
rather than introducing another facade or moving files without removing policy.

The follow-on [shared editor command train](cycle-v1-shared-editor-commands.md)
now unifies point/Pencil creation, owning membership replay/metadata and scalar
edit phase policy between C1 and Qt, deleting both replaced dispatch paths.
Both Debug/Release apps build and the focused headless algorithm checks pass.
The [coordinate history follow-up](cycle-v1-sparse-coordinate-history.md) also
shares sparse accumulation/replay, removes C1 whole-Vertex/owner snapshots and
enrolls implicit Envelope changes while preserving Curve/no-undo policy. C1
retains one pointer-only ordinal pass at commit. These extractions do not claim
all frontend orchestration or distinct toolkit history transports are shared.

For later fixes, reuse shared controls/assets and route real input to the existing
owners. Address a named visible behavior end to end, using source review and
production-size captures when useful. Record unrelated findings in
`ui-bugs.md`/`audio-bugs.md`; extract backend behavior only when it blocks that
specific frontend correction. Completed regions and historical next-step wording
do not create another migration or compatibility queue.

Do not start another open-ended backend parity, malformed-file recovery, framework
or hosting project as a prerequisite to rendering the frontend. Correctness,
shared mature behavior and safe ownership still apply; this is not permission to
ship failing code, fake controls or approximate DSP.

## Current checkpoint — supported frontend closure

The master integration retains PR #228's single float scratch allocation for
Cycle 1 spectrogram Unison rendering. Cycle 1 sample visualization uses master's
period-folding and spectrum helpers within the shared runtime and retains cached
harmonic sizing for synth updates. Master's
nonuniform spacing, stepped harmonic bins, and vertical overlay projection
extend the existing shared presentation components. The JUCE and Qt time surface
menus share the Raw Icy Hot default and retain persisted style IDs.

The product composition and supported working original workflows are delivered:
Time/Spectrum/Envelope/Guide authored editors, the original 3D surfaces and ink,
source/mesh selectors, scalar/Guide inspector, effects including IR WAV loading,
keyboard/audio/Playback/Transport, preset browser and full saving, supported
File/Edit/View/Audio/Help menus, Settings and About. Guide is present and editable;
it is not a remaining panel. Dark effect titles and opaque black striped menus
are restored. Text uses the authorized legibility exception. The compact header
now keeps all six real menu hit targets inside its reserved width: five-pixel
symmetric padding fixes the strict minimum-width failure without changing fonts,
shared layout or popup placement. The prior strict menu check verified that fix;
its migration-only source is now retired under the current test policy.
See [the delivered inventory](cycle-v1-native-parity-inventory.md).

The architectural end state is `C1/Qt → shared cores → toolkit paint/input`.
Production Qt links real instrument/data/DSP services and shared original
presentation/interaction owners; it contains no old panel, input host, parameter
widget, Initializer or diagnostic sidebar implementation. C1 geometry/behavior
bodies replaced by extractions are deleted. Qt owns events, windows, immutable
render products and GPU lifecycle; it does not duplicate DSP, mesh or gesture
algorithms. Native runtime exclusion passes after the final Release relink.

The final authoring train includes Selector Create/Erase, marker-aware Envelope
Axe Cut/NoHit, original held continuation and real C/E/Edit commands. Shared owning
Connect fixes the original dangling replay links. Shared Extrude replaces the
owner-copy temporary with a typed value endpoint, selects a stored corner and
owns one grouped inverse. Original/native comparisons retain exact coordinates,
frames, pivots, prepared products and replay; native Save As/reload preserves
ordered corners and reciprocal owners. Positive Connect/Extrude proof is the
fixed Waveform Cello gap with the shipping collision preference off, not a claim
of separate positive Spectrum/Envelope/multi-source matrices. See
`build/connect-integrated-verification.json`,
`build/extrude-integrated-verification.json` and
[the topology contract](cycle-v1-native-surface-topology.md).

Latest Ubuntu Release CycleQt, original Cycle and the existing GUI host build
with stable source/SDK inputs. A targeted Release milestone then passes three
named workflows: Envelope markers/coordinates + Guide + Delay → Save As →
replacement/reopen/replay; minimum Main menus + actual expanded Effects and
Unison Single/Group; and one held MutedTrumpet Blue pulse. There is no broad
regression or profile/DPR matrix. All use hidden Xephyr with no desktop input.
Original-size normal/compact, popup and effect captures are reviewed. Evidence:
`build/qt-final-supported-frontend/verification.json`.

The held Blue pulse retains exact scene pixels for five static controls and
visible nonempty Envelope point/rail ink, with one new scalar recipe and height
upload and no texture reallocation. It is an untimed sampled continuity check,
not continuous physical display or input-to-photon proof. Earlier paired rates
remain historical evidence: the later shared input boundary prevents inheriting
them as a current-binary FPS or speed ratio. Core DSP/scalar rendering and the
selected ordinary preparation methods remain unchanged; see
`build/qt-final-completion-readonly-review/performance-disposition.md` and
[the bounded performance record](cycle-v1-morph-repaint-performance.md).

The approximate parity assessment retains these explicit limits:

- Wrong-count C omits the original selection hint; Connect itself works.
- Original compact utility clipping and minimum Unison Single's 6×7 knobs remain
  inherited. No responsive redesign is implied by parity closure.
- Four fractional-DPR2 style comparisons remain **FAILED/OPEN** at the unchanged
  two-channel-step guard. One physical row has maxima of 5–6 steps, affecting
  at most 0.03796% of its fixture. This is a localized qualified visual exception,
  not strict GREEN or a whole-app score. See
  `build/qt-scalar-fractional-closure-review/review.md`.
- Screen-edge recentering, mixed-button/platform-control equivalence and physical
  latency/FPS remain unestablished; historical preference/audio/C1 findings stay
  in their named records. They are not a new backend prerequisite backlog.
- Plugin hosting, general sample/multisample/DrawWave/spectral modelling,
  deconvolution/sample playback and WavePitch authoring remain outside the agreed
  synth scope. Real IR WAV loading is delivered. Online Help has no original
  dispatch; no bundled Tour content was found. Original 3D Pencil's unfinished
  recorder/Edit stores only a hidden free point, with no new glyph or stroke;
  that persistence quirk is unported. Working 2D Pencil remains delivered.

## User review contract

The user's authored ink, Guide, playback, menus, general-control and text priorities
are implemented in the supported regions above. Keep original geometry and
behavior authoritative; text may depart to improve legibility. Any later reported
issue should receive a focused semantic/real-window check, using existing owners
and evidence rather than restarting completed slice matrices.

The following sections preserve implemented extraction contracts. Their historical
imperative wording records design requirements; it is not a new implementation
queue. Current status lives in this checkpoint and the delivered inventory.

## Current extraction contract

`C1/Qt → shared cores → toolkit paint/input`. EnvelopeGraphicSource borrows the existing
repository rasterizers and centralizes group/binding/publication facts. Original
configure-only startup, typed layer binding and three-envelope restoration preparation
remain distinct and unchanged. Strict preparation/capture validates dependencies;
`preparedCurrent()` is the O(1) last-prepared read under C1's existing rendering contract,
not a promise of current guide readiness. Qt retains the converted owning numeric DTO.

EnvelopeCurvePresentation, generic numeric color stops and ViewportPresentation own
original curve/grid/scale/mask recipes; replaced C1 bodies are deleted. Generic Qt
viewport code receives no envelope groups or topology. Vectorized alpha/log-grid math
is retained. Bounds-checking the original change-point read and handling zero before
`log(0)` remove undefined behavior without changing defined recipe output.

Cost: relevant source changes prepare only the selected cross-section. Duration edits
copy no samples; resize/pan/zoom prepare no engine resources, copy no domain state and
preserve history. Explicit invalidation handles same-pointer edits without pretending
slot stamps are geometry revisions. Background/curve/axis products invalidate separately.

EnvelopeEditorState now owns group/layer selection, enablement, configuration and
Scratch membership over the real library/settings/source/layer services. Both callers
use it on the serialized control path; toolkit code translates menus/notifications only.
The replaced interactor and automation menu bodies are deleted. Configuration targets
use load generation and slot identity. EnvelopeControlsPresentation owns the original
24px-column geometry/outlines for both callers. Metadata publication copies no samples;
activity scans occur at restoration, not configuration/enable commands. Membership
retains original voice binding, scratch-channel validation and dependency refresh.

Responsibility review: this control slice reduces EnvelopeInter2D from 1195 to about
1100 lines and Envelope2D 449→418. The interactor still owns topology/selection gestures,
preview and toolkit update routing; those remain future domain extractions. The shared
command owner is 263 lines and the Qt projection about 160; neither copies interaction
or DSP behavior. Tests scale unrelated inactive layers and count actual activity visits,
mesh copies, serialization and curve preparation, alongside complete native event paths.

## Spectrogram extraction and responsibility review

VisualDsp remains the authoritative numeric pipeline. Its timer, four update wrappers,
width acquisition and repaint calls moved to the C1-only VisualDspUpdater; original
construction/init slots remain unchanged. Its 1933-line implementation is now six
cohesive phase units (largest 485), with mature numeric bodies moved, not copied.
Panel3D shrinks 1070→728 lines after deleting its numeric surface bodies; the shared
ColumnSurfacePresentation owns projection/colour lookup/strip geometry. Qt translates
that product into one indexed stream with straight-alpha shader interpolation.

SpectrogramGraphicSource (436-line implementation, 164-line header) is cohesive:
admission, preparation planning and owning publication for one graphic product. It
contains no DSP algorithms, toolkit behavior or unrelated node-family adapter. Its
stable collaborators own numerical stages (VisualDsp), source indexes (MeshLibrary),
guide readiness (GuideCurveRuntime) and original target eligibility (GraphicRefreshPlan,
also used by C1). A single batch request merges actual stage coverage, not enum order.
MeshLibrary crosses the size review threshold (799→809 lines): storage, typed factory,
codec delegation, index ownership and listener responsibilities remain unchanged. The
small non-notifying dependency rebuild is extracted from its existing notifying path;
no second index/eligibility implementation was added. Further growth needs a focused
storage/codec/index responsibility review, not another facade or switchboard.
GraphicProductsModel now owns that single intent coordinator and cached columns/ramps.
SpectrogramModel shrinks 314→111 lines, retaining only view projection; Spectrum2DModel
borrows the same products. An explicit settlement boundary, including no-grid rounds,
orders local reads without polling or depending on subscription order. Neither renderer
consults engine, provider or topology during painting or navigation.

Counts prove no mesh copies/serialization/guide preparation, no Time geometry admission
for certified spectral/oscillator partials, and no upstream stages for effects-only edits.
The mature FFT's existing Time eligibility-metadata scan is retained, not claimed removed.
This extraction was verified before native realtime activation; processed-display
proof alone did not establish live audio. The later shared playback slice and its
actual-device evidence are documented in `cycle-v1-native-audition.md`.

Spectrum2DPresentation owns the original background, 2/4/7px bars, dense tail and scale
placement; Spectrum2D shrinks 592→217 lines after deleting the old recipes. SpectrumGraphicSource
borrows the existing selected rasterizer, with guide admission and original seed policy;
CurvePresentation remains the only authored-curve algorithm. Qt translates prepared numeric
commands and reuses the existing colored-strip renderer for the dense tail. No topology,
second grid coordinator, or copied shader entered the native painter. Inactive drawHistory
is unchanged; controls/editing/harmonic selection remain separate.

## Waveform3D surface extraction and responsibility review

Extend the same canonical preparation/publication round to capture owning time columns
from VisualDsp's selected ViewStage, under its existing lock. No second coordinator or
additional preparation pass. The active rectangular C1 path is ScalarSurfaceMaterial /
GLScalarSurfaceRenderer, not the spectrogram's palette-strip fallback: share its height
preprocessing, material/uniform policy and fragment body between C1 and Qt QSB submission.
Preserve float-texture orientation/filtering, default BlueDepth style and saved material
styles; use the existing column-strip path only for genuine ragged layouts.
Qt owns RHI texture/context lifecycle and consumes immutable products. Navigation may
reproject the quad but must not prepare DSP, rebuild height scales or upload unchanged
textures. Genuine ragged fallback retains C1's counted SIMD scratch/downsampling work
for its required local vertex product; do not misreport that as zero work or introduce
a unit-space approximation to avoid it. Compare independent original time samples/records and native/C1 shader pixels.
Fine mesh/intercept overlays and 3D controls remain outside this bounded surface slice.

Responsibility review: the original GL renderer shrinks 901→649 lines; its replaced
fragment, palette, quad and uniform recipes now live in the shared scalar presenter
(130-line implementation, 92-line header) and shader body. Qt's 456-line item owns only
shader ABI, RHI storage, immutable-frame projection and scene-graph lifecycle. The
284-line model selects rectangular/ragged submission and caches by publication/style/
visibility. GraphicProductsSource (renamed from SpectrogramGraphicSource, 436→459 lines)
retains the single preparation/admission owner; its only new domain product is owning
Time capture under the existing calculation/column locks. No DSP or projection algorithm
was copied. These remain serialized control-path producers and owning render-thread
consumers. Processed fill and IFFT outline now reuse the original interpolation/draw recipes;
waterfall remains separate.

## Processed Waveform2D extraction contract

Authoritative behavior is Waveform2D::initXYArrays/fillCurveFromGrid/drawIfftCycle.
Extract their SIMD interpolation, unequal-row downsampling, opacity and projection
into WaveformProcessedPresentation; delete the replaced C1 bodies. Keep its existing
waterfall orchestration borrowing that same interpolation core. Do not introduce
another grid, DSP pass or approximate selected-row rule. Sample/DrawWave preparation
remains explicitly unavailable until its real pipeline is migrated.

Qt's borrowing model selects two rows from the existing owning Time publication only
after canonical settlement. Cache owning world samples by publication and interpolation
selection. Hover, visibility and navigation reproject those samples without interpolating
again. Preserve processed fill → authored curve → IFFT outline order, original opaque
fill-outline and hover-sensitive final outline. Extract the existing native curve-node
submission into CurveGeometryNode, used by both current authored curves and processed
fills. Qt's painter submits the shared final outline with native antialiasing to preserve
C1's line smoothing. Both boundaries translate numeric positions only.

Cost: C1 selects rows in O(1), then interpolates/downsamples/projects O(selected rows);
Qt must keep that bound independent of unrelated columns/layers. Navigation projects
only the retained local samples; no canonical matrix copies, guide/DSP preparation,
domain snapshots or history edits. Producers remain on the serialized control thread;
render consumers retain immutable products. Primary-position sequences, stage/eligibility, effects and undo, hover, activation
and navigation counts are covered. The actual-app comparison against the original
GL-inclusive panel remains explicit about missing mesh/intercept overlays.

Responsibility review: Waveform2D shrinks 267→208 lines and WaveformItem 239→163;
the removed interpolation/opacity/projection and render submission bodies are shared,
not copied. The prepared recipe is 139 lines; its native model is 147 lines and renderer
258, with domain decisions retained in the shared recipe. No new stage coordinator,
mesh interaction, grid algorithm or engine access enters native painting.

## Reuse already available

- `CycleEngineBootstrap` and shared mesh/effects/oscillator/morph document owners;
  production guide resources and phased preparation services.
- Original assets under `cycle-qt/resources/cycle-v1/`, shared `CycleLayout`, split,
  viewport/grid/zoom and selection/property-edit cores.
- Shared keyboard input/artwork over real AudioHub MIDI; indexed Unison editing
  without voice snapshots. Native audio/sample retuning and Unison undo remain open.
- Native HSlider, Knob, IconButton and TwoStateButton presenters under
  `cycle-qt/src/presentation/`. They do not yet establish complete input parity.
- Mature rasterizers and immutable numeric waveform publications. The diagnostic
  waveform is a **raw authored cross-section**, not processed synth output.
- One native session history for scalar amplitude and parameter deltas. This is
  not full original mesh, linked-selection, collision or topology interaction parity.

Consume these; do not rebuild them or polish the diagnostic arrangement.

## Ownership and behavior constraints

- One authoritative document/engine per instrument; projections borrow its session.
  Do not attach another engine beside a retained diagnostic model or history.
- QML owns composition and input presentation. Existing C++ domain owners retain
  editing, topology, persistence, rasterization and DSP behavior.
- Qt scene-graph consumers receive owning, immutable, pointer-free render products;
  never borrowed topology or mutable audio state. Replace the old GL draw/context
  boundary, not the mature numeric algorithms. No framebuffer-readback bridge.
- Preserve source-defined load/preparation ordering. Raw document restoration is
  not the full FileManager activation/reset protocol; do not claim native audio
  readiness from helper-prepared source tests.
- Read/admission rejection must leave the active document/gesture/history intact.
  Do not claim general rollback after arbitrary application exceptions.
- Keep audio envelope smoothing. Graphics may resolve targets explicitly; do not
  globally snap `EnvRasterizer` or invent audio advancement cadence.
- Preserve interaction cost per pointer-down, movement and commit. No full model/
  mesh copying, serialization or unrelated resource preparation during movement.
- Keep independent oracles immutable. Record intentional semantic corrections;
  never change a test to bless a simplified replacement for mature behavior.

## Frontend acceptance and deletion targets

For each original region: matched platform, size, scale, preset and state; original
geometry/assets; real routed input sequences; visible/model effects; undo/cancel
where applicable; screenshot overlay/diff. CPU Component captures omit GL: use the
verified whole-window reference workflow, not a blank-surface screenshot.

The completed replacement must remove the diagnostic composition and all prohibited
legacy presentation dependencies, restore the original editors/controls/menus/
dialogs and interactions, expose compatible load/save, and run the real instrument.
The supported authored workflows and final bounded integration are complete as
qualified in the checkpoint. Prepared surfaces and audio alone were not accepted
as substitutes for those workflows.

The bounded Cello Envelope coordinate/marker, Guide point and Delay edit→Save As→
replacement→Main reopen workflow is implemented and verified. Existing semantic
owners, session history and original codecs preserve exposed durable geometry,
marker indices and effect state; later group movement/Undo/Redo also passes.
See `build/qt-preset-cross-region-closure/verification.json`. This closes that
specific cross-region workflow; it does not certify every authored route or infer
canonical sample identity from UI counters. Later reported workflows must continue
through the existing owners, without another persistence adapter or coordinator.
A backend slice, static mock-up or polished viewer does not satisfy completion.

## Targeted evidence lookup — not default session context

- Build/run and focused test commands: [`cycle-qt/README.md`](../../cycle-qt/README.md).
- Original GL-inclusive reference: `build/cycle-v1-parity-os.png`;
  safe capture script: `scripts/capture_cycle_v1_reference.py`.
- Latest accepted morph evidence: `build/morph-document-review/review-manifest.json`.
- Known original UI/grid NaNs and hosting failures: relevant entries in
  `docs/TDD/ui-bugs.md`; audio smoothing/state-carry findings: `audio-bugs.md`.
  These are investigations, not a prerequisite backlog for Qt rendering.
- Detailed earlier contracts, proofs and provenance are preserved in the
  [historical evidence archive](../archive/cycle-v1-qt-quick/20261027-migration-evidence.md).
  Read a relevant section only when needed; it is **not the current plan**.

## Documentation discipline

Keep this active plan concise: goal, binding contracts, next visible slice and one
current checkpoint. Replace stale status rather than adding another dated report.
Keep commands/logs/manifests with their evidence; keep bugs in the bug trackers and
user preferences in the playbook. Do not load historical evidence or whole bug
trackers as routine compaction/resume context. More documentation is not progress
unless it helps deliver the next real Qt frontend region.

## Spectral DOMAIN extraction contract

Expose the original magnitude/phase selector through existing SpectrumGraphicSource
binding commands and PanelControlsPresentation DOMAIN geometry/atlas artwork. C1
retains only toolkit binding/repaint. Native selection must keep document/history
clean and publish a typed mode intent through the existing canonical coordinator.
VisualDsp already prepares both matrices: capture the newly selected frequency product
lazily, retaining Time identity and running no DSP, guide preparation or admission.
Cache alternatives until real preparation invalidates them; do not eagerly copy both
matrices. C1's mode change rebuilds the complete local palette surface, so one required
local owning capture preserves its complexity bound. Prove magnitude→phase→magnitude,
cache invalidation after effects, exact rows/local curves, titles/palette/icon changes,
unchanged history and zero upstream/Time-copy counts.

## Original source-layer enablement and spectral operation controls — implemented

Reuse OscillatorLayerState's indexed setters and source→model locking unchanged.
Expose an owning active/mode snapshot with generation/slot target validation; capture
that target at activation start so loads/replacement/domain changes cannot retarget a
stale click. Share C1's graphical-refresh gates with both callers. Invoke the original
SynthAudioSource::enablementChanged only after successful mutation/lock release; its
cold path uses real voices/library/JUCE note bookkeeping, with no hidden UI or device.

Publish typed Time/Magnitude/Phase changes and metadata activity separately from grid
preparation. Keep authored sample identities, selection and unrelated history; no mesh
snapshots, serialization or rasterization merely to update opacity. Existing C1 commands
have no undo. Native persisted changes mark modified without clearing history; C1's
spectral dirty-mark omission is an existing inconsistency to record, not a migration gate.
Reuse PanelControlsPresentation slot geometry: Time enable (4,16,24,27), spectral enable
(4,64,24,27), spectral additive/filtering (4,97)/(4,121), with original artwork and Phase
inapplicability. Expose only working controls. Prove complete toggles/mode sequences,
visible/downstream effects, retained samples/history, invalid-target rejection and costs
independent of unrelated layers. Movement has no work; capture/commit touch one layer
plus only the original required graphics/voice refresh products.


Source-control responsibility/refactor review: OscillatorLayerState owns validation,
mutation/locking and original graphics gates (178 implementation / 79 header lines).
PresetSession only coordinates mutation, real voice refresh, dirty state and typed
publication (789 lines, 19 added); no rendering or interaction policy was added there.
The native model translates owning target facts (130/67), while the paint item translates
shared slot/outlines (110/47). Spectrum2D metadata changes preserve sample ownership
without preparing authored geometry. Replaced C1 graphical gate expressions delegate to
the shared owner. No mesh copying, serialization or scalar DSP math was introduced.
The 343-line canonical coordinator remains preparation orchestration; stage algorithms
remain in VisualDsp. The source-control gesture adds no movement work; unrelated-layer
scaling tests retain zero snapshot/serialization/authored preparation counts. No Cycle V2
production files belong to this slice. Style/diff checks pass; clang-tidy is unavailable.


## Authored Time source lifecycle for original source controls — implemented

Authoritative rendering is the repository TimeRasterizer (GraphicRasterizer), including
GraphicMorphPositionPolicy/Scratch resolution, primary-axis request policy and
GraphicPlaybackPreparation. C1 configure-only startup, normal source/off-axis refresh,
selected-layer seed (`noiseSeedForLayer`) and actual primary-coordinate playback seed
are distinct lifecycle intents; shared TimeGraphicSource owns these facts. C1 delegates
those lifecycle sites and retains toolkit repaint/binding. The boundary borrows the
repository service under existing source/calculation/guide locks and captures owning
numeric samples; it contains no interpolation, rasterization or seed algorithms.

Native Waveform2DModel consumes existing canonical provider settlement before preparing
the selected authored cross-section. It retains pending intents through synchronous
successor work. Initial/document and off-axis/source/guide changes retain original seed;
actual primary movement uses original playback preparation; explicit selected layer
navigation uses original layer seed. The latest of those two accepted seed-bearing
events wins when graphical delivery coalesces; restoration retires older intents. Metadata-only activity changes preserve sample
identity. Resize/pan/zoom prepare no source/DSP and copy no samples. Pointer-down/edit
history stays semantic and immediate; graphical delivery may coalesce after canonical
settlement. A source refresh scales with the one required selected cross-section, not
unrelated layers. Guide/Scratch eligibility comes from the library dependency index and
existing shared refresh plan, never a second traversal policy in Qt.

Deletion targets: PresetSession's generic TrilinearMeshRasterizer, renderCrossSection,
renderPending, owning waveform and renderer-derived edit gate; PresetViewModel's local
numeric publication. Session becomes document/history/selection orchestration and emits
invalidation facts. PresetViewModel translates document state and delegates graphical
read/publication to Waveform2DModel. Tests of old generic requests must move to original
TimeRasterizer behavior; preserve immediate semantic edit/undo/retirement assertions
and test graphical ownership/settlement at the actual model boundary. Do not bless old
synchronous sample-publication assumptions or leave a fallback producer to satisfy them.

Proof required: exact original Time authored samples for saved presets, Time/Red/Blue
primary/off-axis positions, selected-layer and primary seed lifecycle, Scratch dependency
updates after canonical preparation, multi-update edit/commit/downstream/undo, retained
sample ownership, zero navigation preparation/copying, no legacy UI and original-app
production-size visual review. Source selectors remain next visible product work.


Time-source responsibility/refactor review: PresetSession shrinks 789→744 lines and
PresetViewModel 217→197; the former owns document/history/selection and cached semantic
admission, the latter translates those facts and delegates the shared numerical source.
One TimeGraphicSource (178 implementation/74 header lines) owns admission and original
configure/bind/prepare/publication lifecycle, borrowing TimeRasterizer, VisualDsp locks,
GuideCurveRuntime and the library's dependency index. Waveform2DModel (259/102) owns
serialized Qt invalidation/event order and immutable numeric publication, without DSP,
seed math or topology. The original C1 configure and layer-binding/seed bodies are deleted.
No per-projection sample conversion remains; peer projections share the one source.
Only O(1) intent facts are captured during movement. Original required selected-curve work
occurs after canonical settlement; navigation/metadata preserve samples and upstream data.
All changed production paths were reread for abstraction/style/hot loops; no new scalar
std math occurs in visualization loops, diff checks pass, clang-tidy is unavailable.
Graphical tests moved out of the document-only target; five pure cold tests retain its
no-Qt boundary and prove semantic edits/history independently of any raw producer.


## Original source Scratch channel selectors — implemented

Deliver original indexed Scratch combos in expanded Time/spectral source strips, at
(3,117,26,26) and (3,154,26,26), with original s.ch labels. Retain the full original
layout prefixes without drawing unimplemented deconvolve/model controls. Extract the
indexed combo arrow/text/border facts from AmaranthLookAndFeel for C1 and Qt, rather
than reproducing its decisions in a Qt paint class. Toolkit font AA remains excepted.

OscillatorLayerState owns selected source Scratch assignment under existing audio→model
locks, using source generation/slot/current-selection targets and destination generation/
slot/index targets. Destination channels need not be the current Scratch selection. Null
is an explicit owning choice; malformed or stale menus must not silently choose null.
Original choices include every channel, including inactive ones, and assignment does not
change Scratch selection. The owner returns original speed-applicability facts. C1's
PanelControls deletes property mutation/dependency/applicability decisions and translates
combo IDs, applies toolkit facts, refreshes its original source and restores focus.
Native marks accepted persisted changes without undo/history reset, then refreshes the
same source unconditionally; source enablement gates do not apply to Scratch routing.

MeshLibrary must distinguish Content, Selection and ScratchRoute causes in BOTH existing
layerChanged and effectiveMeshChanged dispatch passes. Forwarding overload defaults retain
each legacy callback once and preserve the original ordering; do not replace both passes
with a new combined callback or suppress inferred callback pairs locally. setCurrentIndex
marks selection without rebuilding dependencies. Scratch routing reuses the existing
layerChanged dependency rebuild exactly once and carries the edited source group.
Native canonical preparation consumes that typed source fact; Scratch curve/control
projections ignore routing-only notifications because the Scratch mesh did not change.
Authored Time/spectral projections refresh the edited source after canonical settlement.
Future selection navigation can thereby avoid combined-grid preparation in both passes.

Menu opening enumerates the required Scratch choices once (O(channels), matching C1).
Commit changes one property plus the existing original dependency-index rebuild and
required selected-source graphical products; no mesh copies, serialization, guide
preparation or unrelated histories. Opening/navigation does no DSP. Prove choose→visible
change→clear, inactive destinations, Time/spectral axis rules, stale source/destination
menus, original combo pixels/placement, unchanged history and operation counts. No new
routing framework or copied dependency/interaction algorithm is authorized by this slice.


Scratch playback lifecycle refinement: GraphicRasterizer's original context assembly
becomes a shared capture method, including the selected channel's current Scratch lookup.
GraphicPlaybackPreparation captures those three owning contexts with O(1) work and no
samples/grids/meshes, and applies the original scale/resolve body once. GraphicProductsModel
records only accepted primary intent facts and publishes seeds after its existing canonical
preparation, before raw consumers. Time/Spectrum native primary entrypoints pull current
morph and render only the selected cross-section while retaining established seeds; they
never reseed peer roles. The existing C1 immediate entrypoints still delegate the same
original helper. Later Time layer selection may override only Time through its original
callback, preserving event order. Independent-engine source/routing sequence tests must
pass exactly; no epsilon or copied Scratch/seed algorithm may bless the prior failure.

Scratch responsibility/refactor review: MeshLibrary grows 809→841 implementation and
269→292 header lines. It retains storage/factory/codec/index/notification ownership;
the added typed causes belong at that existing boundary, while source refresh policy
stays in OscillatorLayerState/GraphicProductsModel. No second notification pass or
dependency builder exists. Waveform2DModel shrinks 259→251 by deleting inferred selection
pairing. ConsoleItem shrinks 149→91 by moving its unchanged native fitted-text lifecycle
to NativeControlText (89→147), reused by IndexedComboItem (149/78). OscillatorLayerState
(260/113) owns command validation/locking; its native projection (197/76) translates
owning facts. PresetSession remains orchestration (758). Original PanelControls Scratch
mutation/applicability and LookAndFeel combo recipes are deleted in favor of shared owners.
No Cycle V2 production changes belong to this slice; no new scalar std math occurs in
visualization hot loops. Review touched sizes and policy sites again before more growth.

## Original source Pan and Range/Width sliders — implemented

Deliver Time Pan and spectral Pan plus Range/phase Width using HSliderPresentation,
CycleSlider and PanelControlsPresentation's original slider rectangles (13px with 4px
gap). Fine is not a visible original source-strip slider. All three normalized controls
use interval .025 and original snap policy. Extend the reusable native slider's interval
input without changing Morph defaults. Preserve original Spectrum3D dynStr/StringFunction
formatting through a shared presentation boundary, including the literal original phase
StringFunction chain `.mul(5.f).pow(M_E)` in pi units. Its evaluator raises 5*x to e;
do not replace this with an exponential inferred from the method name.

Authoritative mutations are Waveform3D::updateDsp and Spectrum3D::updateDsp; extract into
OscillatorLayerState and delete both worker and repeated Slider::Listener assignments.
Time Pan sets the SmoothedParameter target; spectral Pan uses its original assignment
operator, never direct snapping. Range writes one property. Read targets for display,
save and undo. No voice recreation is part of these scalar edits.

Capture generation/slot/group/layer/parameter once at gesture start. Durable scalar
read/write validates that identity without requiring current selection; live admission
checks current selection/domain separately. Extend existing ParameterEdits with bound
scalar access retained by Delta/Action, preserving its reentrant retirement/history
sequence. Existing fixed effect clients retain their contract. Undo after selection or
domain change applies to the original slot; stale load/replacement rejects. Cancel an
active gesture on selection/domain replacement without retargeting its inverse.

Reuse ParameterGroup's gesture order: detail reduction at realtime start, significant
live graphics when realtime, one scalar history action at commit, and final detail restore
when eligible. Shared original gates require an active target and stage>=PostEnvelopes
for Time or stage>=PostSpectrum for spectral edits; global source-enable settings are
not part of these gates. Reuse existing original detail dispatch, no second interpolation
algorithm. Typed captured-source publication goes through the one canonical coordinator.

ParameterUpdatePolicy is the single original begin/live/finish graphical gate, extracted
from ParameterGroup and used by both C1 and the native source gesture service. Toolkit
callers keep reduce/refresh/restore dispatch and supply eligibility/realtime facts;
the native service does not independently decide that finish must publish when realtime
is disabled. Engine construction exposes only its existing rasterizer phase fact so cold
sessions can retain scalar/history behavior while omitting unavailable detail dispatch.

Press/movement/history work is O(1), with zero mesh copies, serialization, dependency
rebuilds or guide/table preparation. Only required original graphical products may scale.
Prove two updates/commit/downstream/undo/redo, replay after another selection/domain,
stale retirement, inactive/stage gates and operation counts with unrelated layers scaled.

Concrete input refinement: Qt 6.5.3 submits .5125/.4875 for angleDelta +/-60 from .5
at interval .025 (`build/source-parameters-wheel-probe.log`). C1's inherited JUCE linear
slider wheel path enforces a minimum interval before legal-value snapping. HSliderInput
extracts that exact linear recipe using JUCE NormalisableRange conversions/snapping;
both C1 HSlider's wheel override and Qt call it. C1 retains toolkit timestamp/button/
enabled guards and ScopedDragNotification. Qt translates angle units (120 per notch)
to the original Linux JUCE wheel units (50/256 per notch). SDK/generated sources remain
untouched; the inherited vendor recipe still serves unrelated JUCE widgets, while the
Cycle linear slider path has one shared policy. Nonlinear styles retain inherited input.
Prove the shared recipe and C1 notification sequence against an independent actual JUCE
Slider oracle. This is the stable boundary, not a hidden Slider proxy or Qt copy.

Original HSlider accepts middle positioning/drag and defines no reset. Generic native
ParameterSlider reuses its same begin/update/finish/cancel protocol for a middle MouseArea,
delegating coordinate/value mapping to the existing toolkit slider. Sources opt in;
IR retains its existing explicit middle reset. Prove noncentral multi-update middle drag,
wheel partial/full notches, exact interval, and one scalar history entry per operation.

Source-parameter responsibility/refactor review: OscillatorLayerState grows 260→326
implementation /113→132 header lines, retaining scalar mutation, durable identity,
locking and source-specific eligibility. ParameterEdits grows 241→310 /84→98, retaining
generic history/reentrant retirement while binding durable scalar access once; it has
no source groups or toolkit dependencies. Accepted float readback preserves exact inverse
and replay values. SessionHistory reports actual transaction-token movement rather than
JUCE's transaction-existed boolean when an action rejects a stale target.

PresetSession grows 758→784 lines: two session-owned source edit services and typed
publication/count aggregation only. SourceLayerParameterEdits (156/70) coordinates the
original shared gesture gate, detail dispatch and target-bound history; its Qt projection
(96/73) translates owning snapshots/captions and input. C1 mutation/listener duplication
is deleted; Waveform3D shrinks 534→523 and Spectrum3D 582→566. HSliderInput (19/12) and
ParameterUpdatePolicy (13-line header) own original wheel and gesture gates, reused by
both clients. Only required source products scale; movement does no mesh copying,
serialization, dependency rebuilding or guide preparation. No Cycle V2 production files
belong to this slice. Review/style/hot-loop checks find only per-event scalar math,
with no new per-sample/bin/pixel std math; clang-tidy is unavailable.

## Original layer selector navigation extraction

Navigation is implemented and verified. The original right-column Time and spectral layer
selectors provide drag preview, accumulated wheel input and the numbered context menu.
Add/remove/reorder remain separate slices. Arrow artwork must not become invented
click-step buttons: original SelectorPanel commits drag preview on mouse-up.

Extract SelectorInput state/operations from SelectorPanel into a shared toolkit-free
boundary. Original movement is `-(integer distanceY * count) / 60`, clamped relative
to the committed index. LayerSelectorPanel supplies wheel threshold .42 (base selector
.2): ignore inertia/zero, reset accumulation on reversal, and consume at most one
threshold per event before committing one step. C1 and Qt supply committed index/count
and translate returned intents; no domain targets belong in this generic input core.
Delete SelectorPanel's duplicated drag, wheel, clamping and commit arithmetic.

Extract SelectorPresentation from SelectorPanel::paint/resized and the existing
EnvelopeControlsPresentation::layerLabels. Share original number-dependent font/offset
facts, baselines and atlas cell (6,6)'s two 11x7 arrow crops. C1 SelectorPanel and native
source/Envelope selectors consume it; native code owns font measurement and toolkit
painting only. Delete C1's independent numeric/arrow layout and the Envelope-specific
numeric recipe. Converge EnvelopeControls.qml's layer selector on the same native
selector component, removing its substitute arrow buttons and one-step-per-wheel path.
Keep EnvelopeEditorState::selectLayer as its semantic owner; envelope group selection
and existing add/remove controls are outside this input extraction.

OscillatorLayerState should expose owning selection facts (current generation/slot/
group/layer and count), O(1) destination targets, and a target-checked selection command.
MeshLibrary::setCurrentIndex remains the sole storage/publication implementation. Add a
narrow target-checked overload sharing its existing mutation body so source/current and
destination identities are checked atomically; a storage-owned target type can replace
the identical oscillator target by alias. Release model gates before the existing typed
Selection/effective-mesh notification passes. Navigation creates no dirty/history entry,
voice recreation or dependency rebuild. Return after publication without touching a
session that a synchronous listener may have retired.

Capture the source context once at pointer-down; menu opening additionally captures
owning destination slot targets while enumerating rows. Retire preview/menu context on
load, displayed-domain/current-slot change and relevant structure notifications. Reject
stale source/destination choices instead of rereading a mutable displayed group. Preserve
ordinary scalar history and cancel live source gestures against their original targets.

Time already has the original prepareLayerSelection lifecycle: durable binding, layer
noise seed and selected raw update with established morph. Add spectral layer-selection
preparation matching Spectrum3D::layerChanged: admit/bind the durable selected mesh and
performUpdate without pulling/snapping morph or reseeding. Spectrum2DModel needs ordered
Selection/Primary intents like Waveform2DModel; its generic selection cross-section path
currently pulls morph. Selection-only notifications must continue bypassing canonical
combined-grid preparation in both library passes.

Source-lifecycle responsibility/refactor review: AuthoredSourceIntent (37 implementation /
32 header lines) records immediate accepted morph, retained seed choice and latest
projection lifecycle for both native source models. A later off-axis/content refresh
pulls/snaps morph without discarding the selection/playback seed; the models consume
both facts only after canonical settlement. Restoration clears earlier intent, while
later accepted input can replace it. Waveform2DModel grows 251→259 lines and deletes
its local event-order policy; Spectrum2DModel grows 315→349 to replace delayed primary
inference with the same ordered owner. Neither model owns seed math. TimeGraphicSource
grows 188→195 to compose its existing selected-layer seed and current-source pull into
one admitted raw update when a refresh follows selection.
SpectrumGraphicSource grows 219→246 with strict selection admission/publication and a
borrowed updateLayerSelection callback. Spectrum3D shrinks 566→562 after deleting its
independent bind/update body. Selection binds the durable mesh because the original
Interactor::getMesh does; ordinary cross-section preparation still admits preview meshes.
Source admission and existing rasterizers own preparation policy; toolkit projections
only retain intent/publication ownership. Added independent original callback sequences,
same-row/0-versus-12-unrelated-layer count checks, later off-axis/content refreshes and
preview coexistence assertions pass. The preview fixture now explicitly releases its
stack Mesh cubes; the clean rerun has no leaked objects. No canonical coordinator or
preparation path was added.

Pointer-down and every preview movement are O(1), with no DSP, guide preparation, sample
capture or mesh copies. Menu opening is O(layer count), matching the required original
list. Commit may render/capture the selected authored cross-section only; combined Time/
frequency identities, stage counters and unrelated models stay unchanged. Prove original
input traces/pixels, ten-plus-row layout, drag preview/release/cancellation, accumulated
partial notches/reversal/single-threshold consumption, context menus and stale retirement.
Independent C1 sequences must match raw points/seeds for selection, primary→selection and
selection→primary in Time/Magnitude/Phase, with deterministic operation counts at scale.


Selector responsibility/refactor review: MeshLibrary grows 841→893 implementation and
292→310 header lines. Its target checks belong with existing slot identity, current index
and publication ownership; aliases delete two separate identity validators. The header
threshold review retains those cohesive responsibilities, with codecs, dependency indexing
and factories as stable collaborators; it adds no selection eligibility or DSP policy.
SelectorPanel shrinks 206→171 and EnvelopeControlsPresentation 100→86 by deleting their
independent input/numeric/arrow recipes. Native SelectorItem (258/83) owns toolkit events,
preview and paint translation; LayerSelectorModel (146/78) owns borrowing subscriptions
and value translation; LayerSelector.qml owns transient captured contexts/menus. Domain
owners decide selection and source preparation. EnvelopeControlsItem shrinks 186→137
after removing the duplicate readout/arrow painter, and EnvelopeControls.qml deletes its
substitute click-step controls. Input and projection are shared by source and Envelope
selectors. No copied DSP, second canonical coordinator, mesh snapshots or serialization
entered the adapters. The only new scalar std math validates one event-level wheel
threshold, outside visualization loops; clang-tidy is unavailable. The repository audit
reports existing Cycle V2 size triggers; this slice contains no Cycle V2 production edits.


Rendering-test pruning: retired the nine historical external-oracle calibration/recovery
cases for HSlider, Knob, IconButton and TwoStateButton, plus their private JSON loaders,
region scores, glyph-distance checks and report exporters. Current geometry, original
assets, clipping, pass order, DPI and incoming-painter contracts remain. Four widget
files shrink 2207→651 lines; the unchanged suite main is now a separate 15-line file.
The same 94 active rendering cases remain registered, with no historical optional skips.
The focused retained widget run passes 13 cases/82892 assertions after the standalone
Debug target rebuild. Evidence: `build/qt-rendering-test-prune/manifest.json`. No disk
artifacts were deleted. Run focused relevant rendering checks during later slices;
repeat broader coverage only for shared changes or an unresolved regression.


## Source layer add/remove extraction

Deliver the original LayerAddRemover pair in Time and spectral strips. Reuse its atlas
cells (4,7)/(5,7), equal half-height button bounds, PanelControlsPresentation layout and
existing native IconButton renderer/input. Capture the selected owning slot on press;
reject a release after load, replacement, selection or displayed-domain change. Reorder
and mesh chooser remain separate slices.

The authoritative membership bodies are Waveform3D::buttonClicked and
Spectrum3D::buttonClicked over MeshLibrary::addLayer/removeLayerKeepingOne. Extract a
cohesive SourceLayerMembership command service; delete the C1 mutation/voice sequencing
bodies and retain toolkit selector/repaint dispatch. Add appends an empty typed default
layer and retains selection. Remove erases selected storage, or replaces the last layer
with one empty typed default; the legacy removal bool means reset-last, not success.
Time alone calls SynthAudioSource::prepareVoiceRasterizersAtSafeBoundary under its
existing audio gate. Spectral membership does not prepare/recreate voices. Keep source
locking and existing typed storage dispatch; no copied factories, erasure, dependency
algorithms or snapshot-based structural undo. Existing C1 edits are dirty/untracked;
native preserves unrelated scalar history and marks successful membership changes.

Retain storage's authoritative selected-slot identity comparison so the result can
distinguish append/erase/reset-last and a changed selected binding. The original
index-only selector refresh can miss deleting row zero while index zero remains; a
changed durable selected slot must rebind before the next raw read. Record and fix this
bounded lifetime defect in both callers rather than preserving a dangling rasterizer.

Before exposing Remove, replace AmplitudeEdits' raw retained Vertex* dereferences with
a captured checked scalar-target resolver. PresetSession captures durable LayerTarget,
vertex index and expected pointer once. Resolve under the model gate, validating slot
and index before returning a live vertex; never dereference an obsolete pointer. Use
this binding in begin/live/inverse/isApplied/replay. Other scalar bindings already
validate durable slots. Keep the existing inverse scalar algorithm and unrelated
history; no whole-document snapshots, history clearing or generic mutation framework.

Cost: press/capture and stale admission are O(1); there is no movement work. Append uses
the existing factory, erase retains original affected-vector shifting/stamping, and
Time retains original safe-boundary voice work. Only required selected/canonical render
products may prepare. Prove real saved presets with two Time/Magnitude/Phase layers,
append→unchanged selection, selected removal/rebind, reset-last, stale held press,
visible downstream changes, unrelated history and stale amplitude rejection. Prefer a
few complete sequence tests and operation counters over repeated established widget
rendering matrices. Active rendering checks now remain only where they guard a current
behavior; historical oracle/calibration proof is archived in Git.


Membership event/ownership refinement: MeshLibrary certifies EmptyAppend only when its
factory appends empty storage and the selected slot stays intact, forwarding that fact
through both original notification passes. GraphicProductsModel is the single native
owner that suppresses canonical DSP for this fact in source groups; it still schedules
settlement and the original active-layer metadata scan. Other group behavior and legacy
callback order stay intact. Raw sources retain the original local effective-mesh update.
Reset-last has no original storage membership callback: one owning typed session reset
fact reaches the canonical coordinator, raw sources and normal metadata reconciliation,
without a fake remove/content event or another preparation owner. Its subscriber delivery
uses the existing detached session lifetime token and validates the captured slot.
The shared command clears the removed mesh's authored selected-vector under a short
model gate before destruction, released before callbacks; final original selection
semantics remain unchanged and observers cannot read freed selected vertices.


Membership responsibility/refactor review: the shared command is 55 implementation /
41 header lines, retaining storage and Time voice policy with original collaborators.
C1 Waveform3D shrinks 523→517 and Spectrum3D 562→555; both mutation/voice bodies are
deleted. Native source controls remain a narrow value/command adapter (188/84), and
QML shares one captured-target press protocol across active/mode/membership buttons.
PanelControlsPresentation owns the equal-half recipe used by C1 and native painting.

PresetSession grows 784→883 implementation / 198 header lines. It still owns semantic
command/history orchestration, detached observer lifetime and existing native authored
metadata; no storage factory, DSP or source preparation algorithm entered it. A short
accepted-command preprojection keeps only affected names/vertex indices coherent before
synchronous storage callbacks. Load-generation and per-family command sequences retire
outer reconciliation after nested loads/commands; two callback regressions pass. Before
further authored editing growth, extract that cached Time selection/metadata/resolver
responsibility into a native TimeAuthoringState collaborator (recorded in refactors.md),
leaving engine policy in existing shared owners. No whole-state copies are introduced.

GraphicProductsModel (384/122) remains the single canonical coordinator; EmptyAppend
admission is centralized for both storage passes, with original metadata scanning. Raw
reset callbacks only record the shared source lifecycle and wait for settlement. MeshLibrary
(893/311) adds one storage fact and retains its previously reviewed identity/publication
responsibilities. Review found no new std math in hot loops or toolkit dependencies in
shared command code. The repository audit reports existing Cycle V2 triggers only; no
Cycle V2 production changes belong here. Diff checks pass; clang-tidy is unavailable.

## Spectral layer reorder extraction

Implemented and verified for the original spectral mover pair. Reuse MeshLibrary's two-full-slot swap and stamps, extracting
SelectorPanel's destination-selection/swap orchestration into a target-checked shared
command. Validate both slots again after the original Selection publication; abort if a
callback loads/replaces/redirects selection. Publish Reorder separately from Selection
so canonical Spectrum preparation occurs once and selected raw rendering retains the
original no-pull/no-reseed lifecycle. No vector rotation, voice work, mesh copy, guide
preparation or Scratch dependency rebuild.

Retain the original spectral 36px mover pair, atlas (3,1)/(4,1), equal 18px halves and
unconditional C1 boundary refresh; do not invent disabled boundary arrows. Preserve
original full Layer properties/Scratch/mesh-contained guide links through the swap.
Verify original updater boundary behavior and record the missing dirty notification
separately. Tests should compare original selection/swap/seed/morph traces, both directions,
boundaries, stale callbacks, exact operation counts and real routed visible movement.


Reorder design refinement: MeshLibrary returns an owning LayerMoveResult with
Rejected/Boundary/Moved and captures its final target before Reorder publication.
Original select-destination callbacks run before revalidating both slots/current group
and swapping; callers must guard lifetime/generation after publication. C1 facade return
signatures translate that result, with no new policy. A moved command marks persisted
state dirty in both frontends (the original spectral branch omitted this notification);
a boundary attempt remains clean but retains original Spectrum canonical refresh.

SpectDelegate's original Update rerenders the existing bound mesh without pulling morph,
advancing smoothing/random state, rebinding or reseeding. Boundary attempts can retain
the unchanged owning raw DTO and any pending raw intent while requesting canonical
Spectrum once. Successful moves finish with durable selected binding; the original
client update plus subsequent delegate update are redundant and coalesce into one native
selected raw preparation after settlement. Independent original-engine traces, including
a distinct preview binding at boundaries, must establish this contract exactly.

Unify the native typed source refresh fact as owning target plus changed-binding fact:
reset-last requests binding refresh; boundary movement retains binding/raw intent. One
canonical coordinator consumes both. Do not add fake storage notifications or another
projection lifecycle just to repeat an unchanged boundary render. Original O(1) press,
admission and two-slot swapping remain unchanged apart from required local products.


Reorder implementation checkpoint: shared moveDestination supplies the original adjacent
row fact so C1 updates its cached index before Selection notification. Without that
adapter step reconciliation produced an extra pre-swap raw callback; the new focused
C1 regression exercises actual SelectorPanel::refresh and preserves exactly one final
client callback. Completed moves retain their owning result after same-document selection
redirects, so dirty notification is not lost; generation checks avoid dirtying a later
loaded document. Stored authored selection clears only on a real move, matching the
original final client callback. Native source navigation now also requests the same
stored-selection clear through its existing atomic selection owner.

A canonical Spectrum round recaptures the displayed processed Time product after IFFT/FX
under the existing owner contract. Do not confuse that related product with the unchanged
authored Time curve or upstream Time rasterization/admission, which remain untouched.
Both moved and boundary original-engine tests retain this distinction and exact copy
counts; no second capture owner or publication optimization is part of this slice.

The final standalone Debug builds include Cycle_tests and Cycle. Focused storage, C1,
original numeric, native model and routed checks pass. The C1 panel is not a Component: its
callback guards the owned PanelControls component lifetime and retains repository-owned
watcher/library facts through publication. The scoped view test uses the existing owning
RenderState/SnapshotView APIs; no new production getters were introduced for a test.

Reorder responsibility/style review: MeshLibrary 893→932 implementation / 311→327 header
lines remains the owner of slot identity, selection, checked swap/stamps and publication.
One private primitive serves old and new APIs; no DSP, voices, callbacks into client policy
or topology algorithm entered storage. moveDestination provides the one adjacent-row fact
to both callers, eliminating arithmetic duplication while preserving C1 cache ordering.
LayerSelectorPanel stays 49 lines and PanelControls 259; their removed orchestration is
shared. Native SourceLayerRefresh unifies reset and retained-binding requests under the
existing coordinator. PresetSession 883→908 retains orchestration; its recorded Time
authoring-state extraction remains required before another editing responsibility.
Source paint items remain 201/74 lines and translate shared pair geometry/assets only.
Modified hot-loop self-checks and diff checks pass; clang-tidy is unavailable. The audit
reports existing Cycle V2 triggers, with no Cycle V2 production edits in this slice.

## Original waveform waterfall — implemented shared slice

WaveformWaterfallPresentation owns the original drawHistory trace selection, actual
column-x lookup, float depth stepping, back-to-front order, colour/alpha and existing
ViewportGeometry projection. It borrows WaveformProcessedPresentation's interpolation
scratch, never a second DSP/grid owner. C1 retains its grid lock/toolkit submission and
deletes the old recipe/helper. Defined rectangular and ragged inputs equal the frozen
original recipe; insufficient/degenerate/nonprogressing inputs produce no invalid trace.

WaveformProcessedModel retains canonical Time columns, with alias metadata built only
for a new publication. World traces cache by publication/progress/depth. Toggle off/on
reuses that cache; primary/depth updates interpolate only the required local traces.
Source copying and canonical preparation do not recur for toggle/navigation/hover.
Native submission draws history before current fill/authored geometry, with the final
IFFT outline above; PreProcessing history needs no current processed prepared product.
Serial/QPointer checks guard all three source reads and retirement clears both frames.

WaveformViewState shares the original global runtime flag; preset loads retain it,
preset serialization excludes it, and changes do not touch dirty/undo/DSP. Qt owns the
checked View action and toolkit lifecycle. Unsupported sample/DrawWave remains explicit.
No added disk persistence or diagnostic control. Current capture/verification and the
remaining whole-panel visual gap are reported in the checkpoint/evidence manifest.

## Implemented bounded slice: original source mesh chooser

Implemented for Time and Magnitude/Phase. The original mesh selector in the Time and
spectral control strips uses atlas cell (4,0), the horizontal pullout overlay (7,6),
the original category menus and live hover preview. The source menus place Save as...,
Copy, Paste and Double above the catalog. Envelope, effects and guide choosers can reuse
the catalog later but keep their distinct command/preparation owners; do not grow a
mixed-family chooser switchboard. Full-preset PresetCatalog stores DocumentDetails and
is not the mesh catalog boundary.

The authoritative catalog is MeshSelector::populateMenu/addFilesInDirectory: extract
its directory merging, gzip/XML load, filename naming, optional version migration and
cube.resetProperties into an owning toolkit-free mesh catalog. Cube reset clears guide
channels and must not be replaced by a new conversion recipe. Supply repository,
installed-content and user roots through the existing Directories/location policy;
native must not invent a second path convention. Preserve top-level repo→installed→user
files, case-insensitive sorted category names, category user→installed→repo order and
separators, duplicate entries and the existing within-directory enumeration. Catalog
rows own decoded preview meshes and opaque entry identity; popup descriptors contain
owning labels/paths/children, never JUCE components or borrowed directory iterators.
Opening eagerly decodes the catalog as C1 does. Selection freshly loads the chosen file
again, as C1 does, rather than committing the cached preview or deep-copying it. Keep
the current malformed-entry skip boundary without starting a file-recovery project.

Extract the source preview/commit lifetime from MeshSelector and MeshSelectionClient3D
into one shared source mesh-selection session. Capture the durable LayerTarget, source
domain, session/catalog identity and original ViewVertsOnlyOnHover at open. Clear the
original authored selection at that boundary. Hover installs the catalog-owned effective
preview and temporarily disables hover-only vertices; leaving starts the existing 50ms
revert delay, entering another row cancels that delay, and cancel/close restores the
durable effective mesh and captured view flag. Every deferred callback validates its
session and load/slot/current/domain facts. A retired menu cannot preview or commit to
a later layer/document or clear a successor menu's preview. The session/catalog outlive
all queued raw reads that can borrow a preview; rebind before releasing that ownership.

Source preview is local authored work: MeshSelectionClient3D::updateEverything binds the
effective mesh and renders with the existing graphical morph/current-target values and
noise seed. It does not pull, snap, reseed, enter the audio gate, prepare voices or run
combined DSP. Extract that exact binding/render entrypoint into TimeGraphicSource and
SpectrumGraphicSource. The current native generic effective-mesh callback performs
canonical preparation and a morph pull, so it cannot be reused unchanged. Add one
authoritative preview cause/fact to the original effective-mesh publication, preserving
legacy dispatch/order; the canonical provider ignores source preview while raw models
record the shared effective-binding lifecycle and retain normal event ordering. Do not
route preview as LayerSelection (spectral selection deliberately binds durable storage).

Commit revalidates the captured target, retires affected live scalar gestures while
their targets exist, and replaces only the selected durable mesh. Reuse the storage
replacement body and slot stamping through a narrow target-checked ownership transfer;
do not hold an outer model gate across callbacks. Preserve layer properties, original
source/audio locking, enablementChanged and Time-only safe-boundary voice preparation.
Keep toolkit render locks/repaint in C1; native uses the existing canonical coordinator
once after acceptance. Old durable ownership stays live through original publication,
then retires once. Explicitly end the session's preview before releasing catalog meshes:
the old source client leaves previewMesh installed on commit, so a later catalog rebuild
can otherwise delete a still-bound pointer. This bounded lifetime correction belongs in
both callers. A reentrant load or selection retires later work and cannot dirty a new
document. Successful source replacement remains dirty/untracked as C1; preserve unrelated
scalar history and reject stale retained targets rather than snapshotting or clearing it.

Keep all exposed actions real. Save as... reuses Util::saveXml, its user mesh folder,
extension and existing folder/name behavior; Copy/Paste reuse MeshLibrary's clipboard
and existing group compatibility; Double reuses Mesh::twin and its original refresh
sequence. Copy and save are clean; inspect and record original mutation/dirty omissions
instead of inventing an undo system. Extract their command/file mechanics for both
frontends; Qt owns form fields, popup placement, hover timers and painting only. Native
Time authoring metadata/resolver responsibility must move into the already-recorded
TimeAuthoringState collaborator before adding mesh-replacement bookkeeping to the
908-line PresetSession. Session remains semantic/history/publication orchestration.
The native extraction baseline is 908 cpp lines: remembered names/indices, durable
binding observation, source eligibility, cube inspection and checked scalar target
resolution move to TimeAuthoringState (174 cpp/79 header lines before integration).
Session drops to 794 lines before its narrow replacement bridge and finishes at 881 cpp/195 header lines. Its remaining responsibilities are session lifetime, history and semantic publication orchestration, delegating source metadata/resolution to TimeAuthoringState and source mutation/preparation to shared owners. Library identity and
shared TimeGraphicSource admission remain authoritative; no policy is duplicated in a
shared core with Qt dependencies. Prepublication membership metadata deltas retain their
existing generation/sequence retirement. Existing scalar/membership/callback operation
proofs guard this move; broad metadata rebuilds on individual edits are deletion targets.

Cost and completion: open is O(catalog files plus decoded catalog geometry), matching
C1; each hover/leave is O(1) admission/lookup plus one required local authored render,
with no file reread, mesh clone, serialization, unrelated source scan or canonical DSP.
Commit loads one chosen mesh and performs only original affected-source work. Copy,
paste, double and save may scale with that selected mesh as their mature bodies do.
Use real waveform quad-saw/square/triangle and spectrum filters/phase/formants assets,
plus private installed/user roots to prove categories and duplicate precedence. Compare
independent original hover→hover→leave→cancel and preview→commit traces, exact raw points,
morph/seed, durable identity/audio safety, dirty/history and operation counts. Exercise
load/domain/selection/replacement and projection destruction during an open menu, delayed
revert after a successor opens, commit while hovering and safe catalog teardown. Prove
copy/paste/double and saved-mesh reload with actual codecs. Capture production-size native
menus away from the screen origin. Completion deletes C1's catalog decoding/order and
source lifetime/ownership recipes from MeshSelector/MeshSelectionClient3D; retain only
toolkit adapters. No diagnostic chooser, duplicate loader, new DSP coordinator or fake
disabled menu action counts as completion.

### Source chooser Save, Copy, Paste and Double command extraction

SourceMeshCommands reuses Util::saveXml,
MeshLibrary::copyToClipboard/pasteFromClipboardTo and Mesh::twin(0,0), with no copied
codec, topology or clipboard implementation. Save path/name formatting is extracted
from SaveItem's existing folder/extension rules; Qt supplies raw form values and owns
its 300ms warning timer. Copy and Save preserve the current effective mesh read and
remain clean. Their chooser/catalog stays alive until that read completes.

The original valid source Paste deep-copies into the effective mesh, then calls the
source client's same-pointer setCurrentMesh: dirty, enablementChanged, Time-only voice
preparation and explicit global refresh. Double instead calls twin and
Interactor::postUpdateMessage: local raw update always, global refresh only when the
layer is active and UpdateGfxRealtime is enabled. It has no enablement/voice work and
omits dirty notification. Preserve these different preparation routes; do not force
Double through the replacement/voice lifecycle. Correct Double's dirty omission as
an explicit bounded source-command correction, preserving unrelated scalar history.

Paste/Double retire preview before mutating the captured durable slot; the old effective
pointer path can otherwise mutate a catalog hover candidate and discard the edit on
revert. Use audio→model exclusion around the one mature in-place mutation, with no
clone-before-mutate. A narrow Before hook retires live scalar gestures while their old
vertices exist. A Prepared hook receives the stamped owning target and resulting mesh
after mutation, outside the model gate and before native publication, so Time authoring
metadata and dirty state reconcile before observers run. C1 retains only toolkit gates,
raw repaint/dispatch and form controls. Load/slot/domain rejection must not dirty a new
document, and the two affected lifecycle hooks must not become a generic command bus.

The existing clipboard owner has a concrete first-use null dereference: its Mesh and
EnvelopeMesh unique_ptr fields are never initialized before copy/paste dereference.
Initialize those existing typed buffers with their original destroy+delete lifetime,
use a Null group sentinel, and centralize compatible/nonempty readiness there. Do not
create another clipboard or change non-source family compatibility rules. Copy and
Paste each retain their one original deepCopy cost; Double retains twin's one mature
copy/transfer; Save retains one selected-mesh serialization/file write. Each may scale
with that affected mesh only. Prove real copy→mutate→paste isolation, stale target
rejection, exact raw/global gates, saved-mesh reload, dirty/history and operation counts.

### Double ownership correction

Mesh::twin is the authoritative transform/transfer body used by source Double and by
GuideCurvePanel, WaveshaperUI and IrModellerUI with their existing padding. No second
mesh twin/duplicate implementation was found in Cycle V2 or the shared mesh editors;
cyclic rasterization policies handle phase wrapping while sampling and do not define
a different structural edit. The source square.mesh has 32 vertices/four cubes with
phase approximately .751..1.751: out-of-unit coordinates are normal source geometry.
The old twin retains/does not transform original out-of-window vertices, deletes their
copied counterparts, then transfers all copied cubes still referencing those vertices.
This is a normal-path dangling pointer, not a malformed-file prerequisite.

Fix ownership only. Preserve both mature numeric window predicates and phase formulas:
original vertices in [padLeft,1-padRight] move into the first half; copied vertices in
[padLeft,1-padRight) move into the second half; values outside each window remain as
they were. Transfer all copied vertices with their copied cubes, including unchanged
out-of-window endpoints, instead of deleting vertices still owned by transferred cubes.
The complete copied vertex vector is the smallest existing ownership boundary; it also
retains free copied vertices and needs no new traversal, welding, clipping or wrapping
algorithm. Explicitly empty the temporary owner's pointer vectors after transfer.

Pure mesh tests must load real Square, an interior waveform and nonzero-padding effect
fixtures, verify every transferred cube endpoint belongs to the owning vertex vector,
validate owner relationships, preserve non-phase values/guide metadata, and check exact
old formulas for defined vertices plus unchanged out-of-window values/counts. Compare
an interior waveform's rendered numeric product to an independent instance built from
the original two affine halves. Do not claim a new globally periodic frequency-doubling
contract for wrapped/out-of-window geometry; any stronger cyclic Double redesign is
outside this migration and requires its own domain decision and reference evidence.

Source command boundary/refactor review (implemented and verified):
MeshSelector is now 453 lines versus 576 before catalog extraction. Its remaining
responsibilities are the original SaveItem form/timer and popup/custom-row translation;
the 450-line header trigger is reviewed, with no catalog/codec/topology/source-family
policy left there. Generic MeshSelectionClient owns the existing default command
sequences and a generic save outcome, not SourceMeshCommands types or source-only
classification hooks. SourceMeshCommands (231 cpp/55 header) owns source admission,
mutation ordering and original preparation distinctions; MeshPresetSaveFile (48/35)
owns the existing name/folder/write rules for C1 and native callers. Source3D delegates
and retains only render gates, interactor reset/repaint and returned global dispatch.

Two bounded user-visible corrections accompany the real command path. Empty/incompatible
source Paste uses the owner's actual readiness and is disabled, avoiding the old
no-op replacement/dirty cycle. SaveItem previously moved its meshFolder argument before
using that same moved-from argument to derive savePath; derive the captured folder path
before any move so source saves reach their intended waveform/spectrum catalog. Raw
folder/name text, platform separator, case-sensitive extension and warning timing stay
unchanged. No unrelated scalar history is cleared and no whole-mesh snapshot is added.

The chooser borrows the original Directories service rather than introducing another
location policy. Native cold DSP startup remains unchanged: optional
CycleEngineBootstrap::constructDirectories installs/initializes that repository-owned
file service only for the new file workflow. C1 retains its original initialization
slot. This also supplies its existing document-directory constants and configured
repository/content/user roots to the chooser; pure cold reference proofs still omit
the optional file-service phase.

User-directed popup correction (2026-10-31): the captured JUCE source menu's white/bright
striped underlay is a defect, not the visual target. The shared C1/Qt painter uses an opaque
black menu background with the existing grey .06 horizontal lines every two pixels and
the original gradient border. Retire the translucent/desktop-white fallback machinery;
new rendering evidence must compare against the corrected C1 reference. This explicit
user instruction takes precedence over reproducing the old platform artifact.

Popup coverage completion is implemented and verified: Envelope configuration roots/children,
modulation roots/children and its separate cell menu, and layer-selector popups
now share that painter. `PopupMenuBackgroundItem` replaces the fallback at six
QML sites; retain their row contents, geometry, menu ownership, command IDs and
callbacks. The before captures also expose white hover rows: Qt 6.5.3 Basic
MenuItem reads palette.light/midlight rather than the configured highlight.
Immutable existing-color facts supply those roles without QQuickPalette binding
loops; intended text roles cross the actual delegate/factory boundary. No new colors, renderer
algorithm or menu lifecycle abstraction is needed. This is constant-sized visual composition; menu input and domain costs
remain unchanged. Real root/nested/cell/selector captures were compared at production size. A shared
Qt fixture helper samples the actual window composition in an exposed inset,
checks opaque black/.06-grey stripes plus dark hover/readable ink, and retains
the existing semantic command/history/preparation checks. The Envelope sequence
moves the pointer onto Duration before opening its child; synthesized clicks
alone retained an earlier row hover and correctly caused Qt to close the child. The existing
shared painter/C1 proof is the rendering authority; do not add another renderer
oracle or repeat established control matrices.

## Preset toolbar and full-preset Save

The visible slice is implemented and verified at the current checkpoint. It delivers the original PRESET cluster
(save, browser, previous, next atlas cells/geometry/label), original Save-as fields and
real File Save/Save as actions. Browser/navigation reuse PresetBrowserModel and the
existing PresetOpenController confirmation owner. Do not fill Tool/Transport slots with
inert controls. GeneralControls::resized and RetractableCallout remain the geometry
reference; extract shared numeric placement and delete the replaced C1 placement body.

FileManager::saveCurrentPreset and Dialogs::promptForSaveApplic have the authoritative
current-file/overwrite, metadata and default user-directory policy. Extract those rules
into CyclePresetFileCommands used by both callers. The shared owner captures accepted
document identity and path, returns immutable Save-as form facts and accepts raw user
fields; Qt owns form input, focus and dialogs. Adopt path/details/title only after an
accepted open or a confirmed successful write. A stale form cannot save a successor
document. Successful save preserves original EditWatcher reset behavior (clean and
cleared undo); failure/cancel must preserve dirty state, history and destination bytes.

Document remains the single codec owner. Reuse its existing details header, registered
schema-2 sections and gzip writer; expose a checked result instead of returning void
and silently treating failures as success. Write to a same-directory TemporaryFile,
check compressor/output status, close it and replace the destination only after the
complete write succeeds. Stage metadata separately until replacement succeeds. Delete
the old direct-delete/write path and caller-side unconditional clean/reset behavior.
No alternate preset exporter or opaque original-JSON preservation layer is permitted.

Before serialization the native session completes its active semantic edit through
its existing edit owner, including source detail restoration and Unison finalization.
This is fixed-count orchestration, not a new generic mutation framework. Revalidate the
captured document after callbacks. A failed save may leave that gesture completed but
must retain its accepted model value, dirty flag and undo entry; it must never serialize
live values and then cancel/invert them afterward. Serialization scales with the whole
document only on explicit Save; navigation, form typing and layout drag do not serialize.

The remaining UI-owned persisted section is MainPanel's nine layout ratios. Move its
existing JSON/XML codec into CycleLayoutDocument, registered once as mainPanel/MainPanel
for C1 and cold native composition. MainPanel deletes Savable and its four codec bodies;
CycleLayoutItem deletes independent durable ratio ownership. Both hosts retain tabs,
geometry, gestures and subtree resizing. A movement publishes one O(1) ratio delta plus
one required subtree resize, stays clean as C1 does, and preserves requested finite
out-of-range ratios (pixel constraints belong to layout). Loading retires gestures even
when the section is absent, while absent fields retain current ratios. The legacy direct
XML read's CV_SurfEnvDragger differs from writer/migrator CV_EnvSpectDragger; preserve and
record it, without silently changing a schema. Normal legacy opening uses the existing
migrator, which already handles the writer key.

Completion proof uses real edits to meshes, effects, Envelope, morph and layout followed
by Save/reopen through the mature codecs; staged write failures/cancel preserve the old
file and state. Cover two live updates before Save and subsequent reopen, stale forms,
metadata/path adoption only on success, and original successful-save history clearing.
Use one focused routed toolbar/form fixture and production-size original/native captures.
Retain existing cold/no-legacy boundaries; no second DSP preparation coordinator.

### Original control and authored-interaction extraction boundaries

Ordinary source layer commands now have shared owners; the remaining blank Time
control-strip slots are the sample-only model/deconvolve actions guarded by
WaveLoaded and DrawWave. The original fine slider is constructed but never added to
the strip. Do not invent a visible slider or expose unsupported sample actions.
Layer SelectorPanel itself is never collapsed. The remaining compact-selector work
belongs to RetractableCallout clusters for spectral domain/operation and Envelope
group/loop controls. Reuse CalloutPresentation's frame, popup, retained child bounds
and 400ms hover lifetime; native code supplies toolkit events and timers only.

Authored canvases still require actual hover/selection, point overlays and editing.
Interactor's action dispatch, Interactor2D/3D, VertexTransformUndo and EnvelopeInter2D
retain the authoritative pointer, linked-selection, collision and loop rules.
MeshSelectionGeometry, VertexPropertyEditing, VertexValueDelta and PanelPointerEvent
are existing reusable boundaries. A bounded first editing slice can extract original
Time hover/click admission and selection into a shared target-pinned owner, publish
owning point/selection geometry, and feed the existing scalar amplitude edit from that
real selection. Delete the replaced C1 admission/selection bodies rather than copying
them into Qt. Full pointer dragging then needs its original gesture/collision/linked
frame extraction; new QML coordinate arithmetic is not an equivalent implementation.
Envelope Loop/Sustain commands require an authoritative selected cube and cannot be
completed with inert icons before that selection boundary exists.

Save-form leaf presentation reuses FileBrowserPresentation's original row recipe and
the SDK FileListComponent formatting for size/date. Extract AmaranthLookAndFeel's
TextEditor outline, including its unchanged three-pixel SDK bevel order, into numeric
TextEditorPresentation shared by C1 and native painting. Native adapters translate
owning row facts and colour/focus state, never create hidden JUCE editors or perform
file discovery. File listing, selection and accepted Save remain their existing owners.

The original eighteen-pixel resize grip keeps C1's drawLine primitive and numeric
line order. Native path antialiasing differed by eleven channel steps at an actual
corner pixel. Reuse the mature CPU line rasterizer to prepare one transparent owning
ARGB artwork at logical-size or device-pixel-ratio change, then transfer its premultiplied
pixels once and paint the cached native image. Qt scene/DPR notifications update the
cache; prepare the original logical primitive under the device scale, retaining its
one-logical-pixel endpoints, and tag the image with that same DPR. This fixed artwork
(324 pixels at DPR 1, 1296 at DPR 2) has no Component, context capture or per-frame JUCE
forwarding; window resizing and native image lifetime remain Qt-owned.


Current Save integration boundaries: Document now owns the trusted nonserialized input
file/context, carried by detached decoding and adopted only on accepted load or confirmed
write; native Session requires no optional file-service attachment. Save metadata/title
uses State/EditState publication, not DocumentChanged, so it cannot impersonate a load
and prepare graphical DSP. The existing PresetOpenController now owns one pending Open
or Close intent and one Save continuation; successful clean Save or explicit Discard
alone may continue, and failure/cancel retire the intent. A view's teardown retires only
its UI requests. File browser enumeration/filter/sort uses public Qt FolderListModel;
shared cores own the original browser/form geometry, row styles, editor borders, button
styles and New Folder filename/create operation. No hidden JUCE browser component or
private Qt file-dialog implementation is present.

One bounded browser edge remains: the SDK FileBrowserComponent's private
updateSelectedPath walks an invalid typed directory back to its nearest existing parent.
Native valid-directory input/navigation is functional; invalid typed paths report an
unavailable directory and preserve the current folder. Do not copy that private traversal
into QML. Record the missing adapter/extraction as an open parity detail, rather than
claiming complete browser parity or starting a file-recovery project before visible UI.
The original New Folder Cancel incorrectly returned the same modal result as Ok; the
C1 button now returns zero and native Cancel closes without a filesystem action.

The user explicitly requested Guide. Its completed controls, rendering and authored
workflows are part of the supported frontend; this original slice contract must
not schedule another Guide or backend project.

## Guide Curves authored viewport and level controls

The Guide viewport, controls and authored workflows are implemented and verified.
The following records the original bounded viewport/control extraction. In unified layout, `guideCurvePair` already occupies the bottom
middle region between Envelope and IR (`xv_dfrm_imp`); its leaves are `guideCtrlBounds`
and `guideCurvePanel`. The existing shared pair fixes the control strip at 64 pixels.
Collapsed layout uses the existing `Top::GuideCurves` branch of `cv_middlePair`, selected
by the original Spectrum/Guide Curves top tabs. Qt exposes both leaves and that top selection through literal CycleLayout projections;
no new placement rules are introduced.

The first bounded visible outcome is the authored curve, original background bands,
horizontal zoom/pan, a working layer selector, and the three original level sliders.
Use real Cello guides (ten layers, with distinct saved curves/levels) for initial proof.
Add/remove and the guide mesh chooser follow as named working controls; preserve their
original slots while absent, without rendering inactive substitutes. This first outcome
does not complete guide vertex creation/dragging, selection overlays or mesh commands.

Authoritative numeric/rendering paths are GuideCurvePanel, EffectPanel, Panel2D,
CurvePanelDrawing::drawGuideBackground and FXRasterizer. Guide samples remain unipolar;
the curve presentation uses the bipolar fill baseline at 0.5. The shared viewport facts
are EffectCurvePresentation colours, title `Guide Curves`, name corner (-25,5), zero
pixel padding, x background padding 0.05 at both ends, initial x=.025/width=.95, and
horizontal scrollbar only. Extract the existing background body to owning numeric
fills/lines and make both C1 and Qt consume it; retain its integer edge projection,
unsmoothed boundary lines and ordered translucent noise/DC/phase bands. Reuse
CurvePresentation and WaveformCanvas/NumericCurveSource for the curve; do not introduce
another curve evaluator or hidden EffectPanel/GuideCurvePanel.

Move C1's selected local FXRasterizer into one shared GuideCurveGraphicSource, installed
with the existing graphical services. C1 EffectPanel receives that same rasterizer via
its existing suppliedRasterizer constructor, as WaveshaperUI already does. The source
owns effective binding, selected authored SnapshotView, clean/update and the original
selected-table operation from GuideCurvePanel::rasterizeTable. GuideCurveRuntime and
GuideCurveResources remain the sole owners of guide tables, noise, seeds, codecs and
bulk preparation. The selected-table operation passes its existing sampler to
fillPreparedTable(Preparation::Single); it must not invoke a second bulk bake. Loading
keeps GuideCurveRuntime's existing migration/bulk preparation and listener ordering.
Native publications own numeric products; zoom, pan, resize and hover only reproject.

Extract a narrow target-pinned guide level owner around the original slider callbacks:
three enum parameters, snapshot(Target/three display values), durable read/assign and
current-target continuation eligibility. Reuse MeshLibrary::LayerTarget stamps and
GuideCurveRuntime::setLevels; preserve square-on-write/sqrt-on-display, range 0..1,
step .025, initial zero and original noise/offset/phase colours/help. No reset gesture is
configured for these original sliders. C1 delegates
its sliderValueChanged/updateKnobsImplicit math and detail eligibility. Pointer-down
captures O(1) facts; movement edits one scalar and may perform the original selected FX
render plus 8192-sample table fill and required dependency render. It must not copy meshes,
serialize, prepare every guide or scan unrelated mesh data. Use existing dependency
index/GraphicRefreshPlan and canonical queueGuide; do not emit a fake load or construct
another graphics coordinator. Preserve real-time/reduced-detail and final restore order.
GuideCurvePanel's current sliders do not mark dirty or create undo; record a bounded
dirty-policy correction if making these accepted persistent edits trackable, rather
than silently treating an existing omission as a required undo implementation.

Guide selector navigation reuses SelectorInput/SelectorPresentation and LayerSelectorModel
owner facets over the library's atomic source/destination selection. C1's layerChanged
rebinds the authored source and rebuilds guide dependency connections, but does not bulk
prepare tables or change persisted levels. Preserve actual effective-binding/client
notification order; capture a C1 event trace before fixing exact raw-update counts.
Guide membership subsequently reuses its existing MeshDefaults initialisation,
runtime parameter removal/ensureCount, MeshLibrary reference repair and one original
bulk-preparation boundary. Its chooser uses MeshPresetCatalog<Mesh>(guide-curves/mesh),
the generic clipboard/save helpers and a guide-specific preview/commit lifetime; do not
extend source-only chooser commands with another node-family switch.

Principal deletions are GuideCurvePanel's owned selected rasterizer, setMeshAndUpdate
and rasterizeTable orchestration, numeric preDraw body, duplicate slider value mapping,
and later its membership/mesh mutation bodies. Keep toolkit selection/focus/render-lock
translation in C1. Proof must compare real original/native curve samples and rendered
bands, two slider updates plus final restore and observable referenced-source response,
stale selection/load rejection, save/reopen of levels, and zero DSP/table work for canvas
navigation or selector preview. Existing guide runtime and bulk/single fallback tests
remain authoritative; do not replace them with a synthetic diagnostic viewer.

Guide level publication preserves the original no-undo contract. Accepted changed
levels mark untracked dirty in both frontends (a bounded correction to the original
missing dirty notification). Native Session coordinates the target-pinned scalar owner,
one selected Single fill and the existing owning SourceLayerRefresh event. It adds no
bit, library content event or second coordinator. Library content notifications rebuild
dependency indexes and therefore are not a slider-movement substitute. With graphical
realtime disabled, movement assigns only the scalar/dirty state; release prepares and
refreshes once. Begin/finish retain the original reduced/full detail policy.

Queued guide refreshes retain the edited channel. A level change followed by selection
before the canonical queue drains must not query dependencies of the successor selection.
The existing request now owns only unique changed channel indices; the same prepared
dependency map accepts an explicit layer index, and the current-selection helper
delegates to it. One preparation plan unions the requested dependencies, validates the
relevant edited channels and runs the earliest downstream stage once. No new table bake,
dependency scan or coordinator is introduced by this consumer. Original keyboard value
changes retain their realtime gate with no drag lifecycle; wheel input carries its
existing scoped-drag distinction through a generic slider submission hook.

Responsibility review for this slice: GuideCurvePanel shrinks 392→356 lines by deleting
its selected FX ownership, binding/Single recipe, slider mapping and numeric background
policy. Its remaining responsibilities are C1 toolkit selection, render/client locks,
Updater transport and the subsequent membership/chooser workflows. GuideCurveGraphicSource
(173/68 cpp/header) owns the one selected FX role and current-target preparation;
GuideCurveLevelState (105/52) owns three persisted scalar mappings/selection admission.
Native GuideCurveModel (322/108) borrows those services and owns one numeric publication
and its input lifetime; native background/controls translate shared numeric products.
Session grows 962→1001 only for fixed guide command/finish routing and existing history/
publication bookkeeping; its domain math remains in the shared owners. GraphicProducts
retains one coordinator and the existing downstream merge policy. MeshLibrary's existing
storage/dependency-index responsibility gains one keyed lookup, rather than another
traversal or policy owner. Both already-large files remain cohesive at these boundaries;
further source/guide mutation policy belongs in the existing domain modules.

### Implemented bounded slice: Guide membership

GuideLayerMembership now owns the original GuideCurvePanel membership branches,
addNewLayer initialization and rasterizeAllTables preparation. Both hosts use captured
MeshLibrary::LayerTarget admission and return Append/Erase/ResetLast, previous/current
targets, selected-binding change and the original global-refresh fact. Affected level
gestures and authored selection retire while their old targets exist. Audio exclusion
is preserved, and storage notifications run outside the outer model gate.

Add uses the existing library factory, initializes only the new guide through
GuideCurveMesh::initialiseIfNeeded, ensures runtime entries and performs one original
bulk-table preparation. Remove calls runtime.removeParametersForLayer before storage
erase/reset, then the existing library guide-reference repair and dependency rebuild,
followed by one bulk preparation. Preserve the runtime's explicit index-zero parameter
retention and reset-last's empty factory mesh; do not initialize a replacement waveform
on removal. A repaired reference or removal of index zero requests the existing
SourceWaveform3D/Unison refresh. The removed reference is absent from the rebuilt index,
so querying only the successor guide's dependencies cannot replace that original fact.

Membership publication has one bounded timing correction: original addLayer publishes
its new empty slot before GuideCurvePanel initializes its mesh/runtime entries, and
remove publishes before guide-reference repair and bulk preparation. Target-pinned
storage overloads now share those same factory/erase bodies and run a narrow Prepared
hook outside the model gate, before original raw notifications. The guide owner completes
defaults, resource/index repair, one bulk bake and selected binding in that hook.
PreparedMembership is a generic completed-preparation fact; raw consumers must not
repeat the table or canonical work. The owning command result carries the original
globalRefresh decision to existing native/C1 routing. Reset-last still emits no fake
layerRemoved event. Acceptance first retires affected input while its vertices exist,
may abort, and is revalidated before destructive runtime changes. Synchronous callback
load/replacement/selection must not let a later publication reuse a retired mesh pointer.

Pending explicit guide-channel requests now pass through the existing
MeshLibrary::guideReferenceAfterRemoval rule. The Session records each completed
erase in its existing ordered pending facts before public storage callbacks, then
delivers the facts in that order at the outer mutation boundary. Nested removals
cannot reverse the transformations, and raw prepared notifications cannot overwrite
a successor selection with an older strong binding fact. This touches only queued
channels, not meshes, samples or dependency-index contents.
A saved MutedTrumpet regression proves that Guide7's Phase request cannot acquire
Guide8's shifted Pitch dependency, and that the Pitch request still reaches its
original owner after the shift. Legacy source removals remain content refreshes
even when their surviving selection changes.

Qt shares the captured press-target button transport with source controls. Guide
membership uses the cached storage target independently of scalar readiness, so a
retained empty or quarantined slot remains repairable. Destructive commands retire
held level input without inverse edits or a final Single fill. Both hosts mark
accepted membership changes untracked dirty and preserve unrelated scalar history.

Responsibility review: the shared owner is 79/47 cpp/header lines; GuideCurveModel
is 370/121, C1 GuideCurvePanel 360/76, and the common captured button is 65 QML lines
(source controls shrink 279→215). MeshLibrary grows 1014/362→1073/381 solely within
its existing storage factory, target and notification ownership. Interactor's existing
clear body gains one optional callback before listener delivery; it retains its
selection algorithms. Session grows 1001→1045 for fixed command/lifetime routing;
Guide mutation policy and bulk preparation remain in the domain owner. No new
coordinator, copied mesh recipe, source voice work or guide-table owner was added.

### Implemented bounded slice: Guide mesh chooser

The extracted owners are MeshPreviewLease (shared Source/Guide target, token,
expected-pointer and revert revision), GuideMeshChooserSession/GuideMeshCommands
(Guide admission and original selected FX/Single preparation), and MeshChooserModel
(one owning Qt catalog/menu/token/timer/Save transport). Source keeps its domain-specific
hover-only flag, binding and voice behavior. SourceMeshChooserSession drops 236→181 cpp
lines; SourceMeshChooserModel 345→70. Thin Source/Guide owner facets supply literal
catalog facts and callbacks; the common Qt transport contains no node-family switch.
Session's one shared Guide command route retires input, then marks dirty and records
owning completed binding/refresh facts after successful preparation and before raw
observers. Its 1045→1105 lines remain serialized lifetime/history/routing; catalog,
preview, topology, scalar mapping and table algorithms live in their named owners.
MeshLibrary grows 1073→1092 only at its existing ownership-transfer publication seam.

The C1 adapter owns its complete chooser lifetime in GuideMeshSelectionClient
(220 cpp/53 header lines), including the core session/commands/token and weak toolkit
callback framing. GuideCurvePanel shrinks from the first integrated 524 to 362 cpp
lines (360 before this slice), with an 80-line header; it retains authored rendering,
levels and membership, with four thin preview delegates for existing integration
proofs. Generic MeshSelector targets the owned client and is destroyed first, so it
retires borrowed catalog meshes through a live client. The widget's semantic selectMesh
hook retains the old lock/set/unlock default for other clients; source and Guide
clients delegate without an outer gate across notifying shared commands. CycleTour
now includes its own Directories dependency rather than borrowing it transitively
through the removed chooser header.

Active Guide previews retire at C1's existing UI-resource/engine-quiesce boundary
while services live. Empty-token cleanup creates no new weak reference after its
master is cleared and touches no borrowed audio service. Active core destruction
retains original audio exclusion; MeshPreviewLease::hasPreview is a lifetime-only
pointer fact. No repository destruction-order policy was changed.

Qt submenus use only the top menu's modal blocker so sibling categories remain
hoverable. A narrow toolkit anchor adapter maps the full button rectangle and chooses
an available below/above origin, retaining Qt's edge containment. It translates the
original target-rectangle intent rather than duplicating SDK popup positioning or
using private Qt flags. Neither behavior introduces domain preparation.

The Guide mesh catalog uses folder `guide-curves`, extension `mesh`, horizontal=true,
saveAtTop=false, updateMeshVersions=true and Double enabled. Commands follow the catalog
after its separator. Reuse MeshPresetCatalog's eager decode, version update, cube-property
reset and fresh selected-file reread, plus the existing clipboard, MeshPresetSaveFile
and Mesh::twin bodies. Guide admission, locking and preparation belong in Guide-specific
session/command owners; do not add Guide branches to source-only chooser adapters.

Extract the existing common preview lease from SourceMeshChooserSession: captured
target, session/revert revision, expected-preview retirement and original 50ms delay.
Both domain sessions use that one lifecycle, supplying literal admission and synchronous
role-binding callbacks. Source policy retains its hover-only vertex flag and source
replacement/voice work. Guide policy retains its original audio/render/guide access;
it does not toggle that source-only view flag. Qt shares catalog-row/token/timer transport
and the existing mesh menu/save presentation, without duplicating the preview state
machine or introducing a node-family switchboard.

Target-pinned replacement will share MeshLibrary's existing ownership-transfer/stamp
body, adding a generic preparation hook outside the model gate before raw publication.
PreparedContent certifies completed domain preparation; it does not encode Guide rules.
The shared Guide session owns the one table-free preview FX update after begin/end
publication, rechecking its expected mesh, token and retirement revision. C1 skips
repeating that work; Qt queues a read of the completed role after the serialized command
returns. Pre-retirement bind-only callbacks release borrowed pointers before catalog
destruction, and a nested successor preview prevents obsolete retirement preparation.
Source retains its existing listener-owned source preparation and hover-only policy.

Guide hover binds and updates only the selected authored FX role. It neither fills a
table nor prepares combined DSP; the canonical provider must ignore Guide Preview
notifications. Cancel, delayed revert and invalidation synchronously retire the borrowed
FX binding before catalog ownership is released, without disturbing a successor preview.
Accept rereads one chosen file, target-checks durable ownership transfer, preserves guide
levels, clears selection and performs the original selected Single-table/refresh path.
Paste uses that same guide-specific preparation. Double uses twin(padding,padding):
postUpdateMessage always performs selected Single/local work, including realtime-off,
while its final global refresh is realtime-gated. Neither path performs source voice or
enablement work. Copy/Save stay clean. The established source-command correction also applies in
both Guide hosts: empty/incompatible clipboard content is rejected before mutation,
stamping, dirtying or table preparation, rather than the original generic Guide
client's unconditionally enabled no-op Paste path. Accepted persistent membership/mesh edits extend
the recorded untracked-dirty correction to both frontends, preserving unrelated history.

Delete the replaced GuideCurvePanel membership, replacement, preview and mesh-command
recipes after C1 and Qt delegate; toolkit gates, repaint and returned Updater dispatch
remain in C1. Hover is O(1) admission plus the required local authored render, with no
file reread, mesh copy, serialization or table preparation. Membership retains only
the original affected initialization, reference-repair traversal and one bulk-table
boundary. Paste/Double/Save may scale with the selected mesh through their mature bodies.

Proof uses Cello's ten guides and real catalog fixtures such as basic/vibrato,
noisiness/wriggle, decays/expntl and spectra/phase-diffuse. Cover append with retained
selection, middle removal with exact parameter/seed/reference shifts, reset-last,
stale/load rejection and publication-time callback coherence. Reuse existing guide
availability/reference-repair proofs. Independent original traces must cover hover,
stale leave tickets, cancel, preview-to-accept and retirement, exact FX samples and
Single/bulk counts. A real Copy/Double/Paste/Save/reload sequence must retain padded
topology ownership and the original preparation distinctions; no whole-document or
whole-mesh snapshot is added to live interaction.


### Implemented bounded slice: Guide authored points and point drag

Complete the named Guide region after its chooser, using the original Phase/Amp
point-list path. Interactor2D owns nearest-intercept-in-X hit/matching, Interactor
owns button/Shift selection, axis lock, snap and checked movement, and the no-hidden-
dimension branch returns before mesh collision/topology refinement. Extract that
existing branch for both callers; do not substitute generic nearest-XY picking or
start a general interaction framework. MeshSelectionGeometry, VertexValueEdit and
CurveReshapeStrategy remain authoritative collaborators. Alt neighbor bounds use
the original adjacent phases ±.0005, and Guide edits retain original [0,1] bounds;
the visible padded band is not an editing clamp. Never sort durable vertex order.

Share the existing Panel/Panel2D authored point/highlight paint facts: black5/white2,
selected magenta3, hovered yellow7, PointSizeScale, order and hover-only visibility.
Qt owns projected points and reprojects immutable world facts during navigation
without FX or table preparation. A GuidePointEditor owns durable layer/vertex target
admission and the semantic gesture below Session; storage selection remains durable
truth, while toolkit focus/capture stays outside that owner.

Original hover is O(n) intercept/point lookup; press selects the cached hover,
captures O(k) moving frames, then performs a trailing O(n) locate at the press
position without DSP. Current and moving points can therefore differ; the first
drag adds an unselected current point and rebuilds its frame before movement.
First changed movement captures n vertex values once for original undo, then
default DraggingVertex writes its one current point from singleXY plus the required
local FX render and 8192-value Single table. Shift-selected peers remain selection
metadata; selectedFrame group movement belongs to later box/corner gestures. An
outward clamped candidate can still request original local preparation even when
the actual coordinate delta is empty; keep this separate from persistent change.
This selected preparation also occurs realtime-off; live combined Guide refresh is
realtime-gated. Release restores detail and requests a combined refresh regardless
of realtime. A real recorded transform adds its original asynchronous refresh;
clamped-only or net-zero movement has no transform action. Release captures/compares n values once
and records TransformVerticesAction plus its final selected refresh. Native may use
k invertible Phase/Amp deltas in the existing SessionHistory/VertexValueDelta boundary,
with no mesh clone, aggregate serialization or unrelated traversal during movement.
Characterize original final/asynchronous FX counts before fixing exact phase counts.

Coordinate history will reuse the existing AmplitudeEdits action/gesture mechanics
through VertexCoordinateEdits, with one checked batch of distinct coordinate deltas
on one captured vertex. AmplitudeEdits remains a scalar facade; Guide supplies Phase
and Amp. This boundary owns quiet preflight/write/composition, not pointer policy,
FX preparation or publication. Remove the old scalar action implementation after
delegation. The required local point product may copy selected mesh coordinates;
hover changes only current-highlight metadata and navigation only projects them.

The original trace exposes stale Single tables after TransformVerticesAction undo:
raw coordinates and authored FX restore, but the runtime table retains the dragged
shape. Correct this at a bounded shared replay seam: an optional captured admission/
preparation hook on the existing transform action, supplied only by the Guide owner.
GuideCurveGraphicSource prepares the captured durable Guide using existing Single
table bodies; noncurrent replay must not rebind the selected FX role. Other transform
clients retain their existing behavior. Native inverse actions use that same domain
preparation boundary. Record and prove this explicit correction instead of blessing
the stale table as desired parity or redesigning the complete legacy undo system.

The no-hidden-dimension selection branch also needs a bounded original correction:
without prior hover, doClickSelect resolves a closest fallback but originally left
currentVertex null while building its moving frames. An already-selected fallback
then has an empty singleXY frame, so its first drag cannot move it. Both hosts now
establish that fallback as current after shared selection and before frame capture.
Hidden-dimension paths and cached-hover A / press-position B ordering are unchanged.
The no-hover proof retains an already-selected Cello point, performs two movements,
releases and undoes, checking exact coordinates, authored FX and Single tables.

Proof must use real Cello/vibrato pointer-down, two changed movements, release and
undo/redo with exact vertices, independent FX/Single products and downstream refresh;
cover Shift/Cmd/Alt/snap and realtime modes. Selection, load, membership and chooser
replacement retire old targets before point destruction. Scale unrelated guides/history
while holding the selected delta fixed and assert unchanged copy/serialization/bulk
counts. Point creation, deletion, reshape, box and pencil remain subsequent named
working gestures; no inert menu actions or copied topology bodies are accepted.

Responsibility review: Interactor shrinks 2432→2249 lines, Interactor2D 584→444,
Panel 1220→1151 and Panel2D 452→407 by deleting the extracted decision/paint bodies.
GuidePointEditor (548 lines) owns captured Guide targets, gesture phases and owning
point publications; PointListInteraction/MeshSelectionGeometry own pointer policy,
VertexCoordinateEdits (187) owns inverse coordinate history, and the existing
GuideCurveGraphicSource owns preparation. Qt input (254) owns capture/lifecycle;
PointOverlayItem (237) owns projection/paint caching. PresetSession grows 1105→1128
only for service composition, typed refresh/history/save routing and retirement;
no hit, movement or paint policy moves into it. Generic cores have no Cycle or Qt
types. The architecture audit passes with existing V2 size warnings; new hot paths
contain no scalar std math loops. clang-tidy is unavailable on this host.

### Implemented bounded slice: Guide point creation and deletion

EffectPanel::doCreateVertex/addNewCube and Interactor::eraseSelected's no-hidden
branch are authoritative. Creation uses the opposite Selector button, appends the
original Vertex(x,y) with Curve=0 without sorting, and selects it. Pointer conversion
clamps Phase only; do not impose drag's Amp clamp on creation. Deletion removes the
actual selected pointers and permits zero/one survivors, retaining the original
Single-table fallback. Characterize a subsequent zero-delta movement of a point
created outside drag's Amp bounds: clamping can change actual values without a
changed unconstrained candidate; history/global intent cannot depend on whether
local preparation happened. Original create-and-drag records separate insertion and
transform actions. Characterize press, movement, release, action-async and replay
counts before deciding preparation/publication boundaries.

Original baseline now passes 1 case/1084 assertions in
`build/guide-membership-original-trace.log`, with realtime off/on. Creation fills
Single once synchronously and once from its insertion action; each changed move
and release fills once (five total for create→two moves→release). Membership undo
and deletion leave the table stale until the action's asynchronous Single fill.
Addition undo also leaves selected/current pointers detached; the trace records
that defect before correction. C1 retains its create dispatch phases. Native
coalesces the identical initial sync/action preparation into one completed Session
publication; it uses one exact Single fill per create/delete/replay, without
changing the FX/Single algorithms or their independently compared products.

Implemented: GuidePointMembership owns quiet affected-only
history around the shared delta; GuidePointEditor delegates commands and retains
pointer phases. Deletion during a held drag first commits that coordinate action,
then records deletion, so release cannot replay a transform against a different
point count. Replay clears detached selection/current references before observers
and prepares only its captured Guide. A source-identified padded-create defect
was corrected in both hosts: translating an Amp outside [0,1]
can clamp its actual value even with an unchanged candidate. Preparation now
observes actual writes as well as the original candidate flag; zero-delta clamp
tests check the independent FX and Single products, followed by two undo/redo steps.

Extract the simple point-membership body into one reversible PointListMutation
used by both C1 and native history hosts. Retain affected point identities/indices
and ownership of detached vertices; do not copy whole meshes or serialize aggregate
state. Reuse Mesh's original insertion/removal behavior, Vertex initialization,
SelectorAction, SessionHistory and the captured Guide preparation seam. A Guide
command owner supplies admission, input retirement, selection cleanup and refresh
facts; do not grow the point gesture owner into a topology/history switchboard.

Original pointer-vector actions replay through the current Interactor and leave
detached points unowned. Correct those bounded target/lifetime/selection defects in
the extracted delta: noncurrent replay prepares its durable Guide without rebinding
another selected FX role; releasing abandoned history frees only detached points;
selected state cannot retain removed pointers. Creation remains O(1) amortized plus
its original O(n) capture/preparation boundary. As with coordinate edits, point-list
membership retains the durable mesh's storage target and publishes completed Guide
refresh facts; do not stamp it as a whole-mesh replacement. Such stamping would
retire the separate transform action across insertion undo→redo and break the
original two-action workflow. Whole-mesh replacement and layer lifetime still retire
the captured target. Deletion uses stable compaction and a backward merge for undo,
giving expected O(n+k) work in both directions and O(k) retained history, rather
than repeated vector insertion. Original pointer-vector undo was O(n); replay must
not regress to O(k*n). No live movement gains a membership scan or aggregate copy.

Use real Cello/vibrato create→drag→two undo/redo steps, Shift-multiple deletion,
delete-all→first/second point recovery, noncurrent replay, stale load/chooser/layer
retirement and unrelated Delay history. Prove detached ownership release as well
as exact vertices, ordering, FX and Single products. Reshape, box-handle movement
and pencil remain subsequent named gestures.


Responsibility review for point membership: EffectPanel shrinks 135→131 lines by
removing pointer-vector capture/action creation. Interactor grows 2249→2268 only
for shared command routing, held release and actual-write facts; the no-hidden
erase body and its whole-vector history are deleted. PointListMutation (158 cpp /
58 header) owns only ordered inverse membership and detached vertices. C1 action
(159/44) and native GuidePointMembership (130/56) translate history, target lifetime
and selection; neither contains topology/DSP algorithms. GuidePointEditor grows
548→602 by delegating these commands and sharing captured-table replay preparation.
Session adds no routing or policy. Qt facade/input are 208/270 cpp lines and only
translate ownership/events. No new domain-kind switchboard or scalar std math loop
was added. The architecture audit retains its existing V2 size warnings; clang-tidy
is unavailable. Actual counters prove no deep mesh/vertex copies, aggregate writes,
bulk Guide preparation or unrelated-guide work during the native gesture.

### Implemented bounded slice: Guide curve reshaping

Reuse Interactor2D::doReshapeCurve and CurveReshapeStrategy. Shared SelectorAction
already decides Cmd/near-curve reshaping; existing Qt capture/hover/navigation stays
the transport. Extract the remaining quiet curve-index/controlY/frame lookup and
Curve delta from the mature path for both hosts. Keep hidden-linked target expansion
in C1. The prepared curve's live tp.scaleY must be read each movement; freezing its
press value changes the original result. Preserve durable vertex order and existing
current-intercept + padding/fallback rules.

Characterize press, two movements, release, realtime modes, proximity/Cmd intent and
Escape/retirement with actual Cello data before extraction. Original reshape has no
transform-undo start; preserve that policy if the trace confirms it, mark accepted
persistent edits dirty, and document the missing undo rather than expanding this
slice into a history redesign. Valid reshape can request ReduceDetail without a
changed Curve; local FX/Single work occurs only for an actual write. Keep preparation
and phase facts below orchestration and reuse the captured Guide table boundary.
A cohesive GuideCurveReshape collaborator owns this gesture; the existing editor
routes it without absorbing the numeric curve recipe. Hover/press retain original
lookup complexity, movements write the affected Curve and prepare only their
required products, and navigation reprojects immutable publications.

Original baseline passes 1/964 assertions across realtime off/on and near-curve/Cmd
entry (`build/guide-reshape-original-trace.log`). Press prepares nothing; two moves
and release fill Single once each. Global FX refresh is 1 with realtime off or 3
with it on, with no action-async pass. No vertex/mesh copies occur. The original
has neither an undo row nor a dirty marker after release. Escape deselects while
retaining the active reshape/current point; exit retains values too. Native keeps
those accepted values and the no-undo policy, marks writes persistently dirty, and
finishes capture on Escape/focus retirement. Storage retirement abandons the lease
without inverse writes or discarded-table preparation. This toolkit lifecycle
translation does not introduce a rollback or a second curve recipe.

Implemented: the shared CurveReshapeStrategy frame owns index,
padding, control-height and live-scale lookup. C1 delegates that body and retains
its hidden target expansion. GuideCurveReshape owns the captured native target and
one Curve write per changed callback; its SessionHistory gesture reserves editing
without creating an undo action. The editor routes this concrete gesture and
reuses the existing movement preparation/publication pipeline. No hidden JUCE
interaction tree or new Qt input state machine is involved.


Responsibility review: Interactor2D shrinks 444→432 lines by deleting frame/control
lookup and delegating selection replacement. CurveReshapeStrategy is 59 cpp/40
header lines; its existing numeric methods are unchanged. GuideCurveReshape is
85/75, owning only captured target, quiet Curve update and no-undo gesture lifetime.
GuidePointEditor grows 602→711 for concrete intent/token routing and completion;
common movement preparation/publication is extracted once for both gestures.
Session and Qt input/facade gain no policy or new modes. There are no new node-kind
branches, mesh snapshots, scalar std math hot loops or duplicated numeric recipes.
The architecture audit retains existing V2 size warnings; clang-tidy is unavailable.
The next group-edit slice must use concrete collaborators and keep this editor
below a general gesture/controller switchboard.

### Guide box selection and working handles

Reuse Interactor::doBoxSelect/doDragCorner, MeshSelectionGeometry selectionBox,
selectionHandle/constrainSelectionCorners and existing SelectorAction. Original
marquee selection is cumulative additive/removal membership in durable order, with
Cmd removing hits; shrinking a rectangle does not reset its previous additions.
Selection-only phases do no FX/Single, dirty or history work. Rounded screen pixels
and raw press position remain authoritative. Final box painting and marquee have
separate visibility gates and original order; share the CommonGfx::drawFinalSelection
and Panel::drawSelectionRectangle recipes, including the existing grip asset/bake
facts, rather than draw an independent Qt box.

Handle indices are screen Left0, Bottom1, Right2, Top3, interior Move4. Preserve the
expanded finalSelection/noZoom denominators, press-time selected origins/corners,
Cmd arithmetic-mean pivot, per-point clamps, reversible X and minimum signed Y scale.
Edges transform cached corners while their finalSelection bounds stay fixed until
release; Move recomputes actual bounds. Nonempty handle frames request local
preparation even for zero/clamped deltas, independently of inverse-history changes.

Extract only the required numeric group/marquee/paint cores and delegate from both
hosts. Native uses a concrete selection-transform collaborator. Reuse the existing
VertexPropertyEditing WritePacket ordered inverse/rollback mechanics through a
small low-level extraction and extend VertexCoordinateEdits with batch bindings;
keep scalar/point wrappers, one action and one captured Guide preparation. Capture
k targets/origins once, resolve/preflight every changed target before any write,
retain O(k) history and no mesh copy or serialization. Do not add k whole-mesh
searches at press/movement or stamp point edits as whole-mesh replacements.
Characterize expand→shrink/Cmd removal, all five handles, two moves/commit/undo,
retirement and unrelated-data counters before implementation. Keep future pencil
and hidden topology outside this bounded slice.

Original baseline passes 2/6862 assertions in
`build/guide-selection-original-trace.log`: cumulative/fractional marquee selection,
all five handles with realtime modes, mean pivots and zero/net-zero/clamped updates.
Selection changes do no FX/table/history/dirty work; nonempty handle updates retain
their original preparation intent even when values do not change. Existing final
box/corners are persistent UI state: ordinary point dragging does not resize them;
Shift selection, marquee, handle/ClickSelecting release and zoom do. Preserve that
cache through view-tagged owning paint facts rather than recomputing it independently.

Implemented and verified at the current checkpoint. SelectionTransform owns the extracted pivot/affine/
corner/marquee/merge bodies; sparse C1 frames retain per-point limit facts, while
uniform native frames use ordered Buffer operations. VertexValueBatch is the original
WritePacket body moved below both clients; VertexCoordinateEdits adds batch bindings
while scalar/point callers keep their existing facade. GuideSelectionTransform owns
the concrete native group gesture and persistent box. Selected-only ptr/index facts
come from existing point hits and the original marquee scan, remain bounded by k,
and are validated directly at handle press; no whole-mesh index rebuild or per-move
index search is introduced. Alt on a sole retained point keeps C1's existing
O(n) prepared-intercept neighbor query; indexVisits counts selected identity capture,
not that mature query or required local curve preparation. Selection/cursor paint
recipes and original asset coordinates are shared with C1; Qt owns submission/cache/
capture. Actual TextureGL grip baking and literal premultiplied-RGB/SRC_ALPHA
behavior pass focused GPU verification, including original half-pixel coverage.
Geometry comes independently from original/model traces, not the GPU fixture's
native-supplied corners. The bounded proof is DPR 1/edge0; outlines retain a one-pixel
alias footprint tolerance, not whole-image channel equality.

The composition review resolved two release/limit boundaries with focused proof.
A zero/net-zero inverse may need no further table preparation, but must still emit
RestoreDetail for the captured current/effective/bound role. Preparation publication
and role admission are separate facts; obsolete or noncurrent storage receives no
restore. C1's corner gesture writes its proposed Phase before querying adjacent
limits. A retained box with only one selected Guide point and Alt therefore queries
against the proposed Phase, unlike ordinary point dragging. Preserve this ordering
through shared unclamped affine proposals and an explicit numeric phase-query fact;
native must not temporarily mutate the model to discover limits. Do not silently
replace this original edge behavior with pre-write neighbor clamping.

The composition review found a provisional 856-line editor. The refactor extracts
its existing single-point drag state/quiet-edit lifecycle into GuidePointDrag and
deletes the old parent bodies; the parent is now 773 lines (711 before this slice).
GuidePointDrag is 159 lines and borrows the same checked coordinate/history owner
as group editing. The parent retains target admission, hits/selection, input tokens
and one common preparation/publication path. Existing numerical methods remain
shared; gesture-specific state stays in concrete collaborators. No second gesture
framework, mesh snapshot or duplicated numerical policy is introduced.


### Implemented bounded slice: Guide pencil drawing

Deliver original Selector/Pencil tool access and real Guide create/edit strokes.
GeneralControlsPresentation/GeneralControls and KeyboardInputHandler own existing
TOOL placement, atlas facts and 4/5 keys. Extract one small Settings::Tool owner for
both hosts. Reuse the existing native callout/timer transport rather than copy
PresetToolbarItem's state machine. Show only implemented tools; do not introduce
inert Axe/Nudge actions. Route numeric keys only from authoring focus, preserving
Save/editor text input. Finish held semantic input before changing tools.

Authoritative behavior is Interactor's Pencil dispatch/doDragPaintTool/mouse-up,
Interactor2D::commitPath and Panel::drawPencilPath. Default right creates and left
edits; SelectWithRight reverses those buttons. First move appends raw start/current,
subsequent moves append prior + 0.2*(raw-prior), capped at 2048 before the release's
unsmoothed endpoint. Extract this path/action core and delete the replaced bodies.
The shared PointListPencil owns captured storage, quiet history and gesture state;
GuidePointEditor retains admission, tokens and existing prepare/publication routing.

Creation paints only a path during movement and calls the existing
AutoModeller::modelToPath(path,1,false) once at release. Preserve returned ordering,
Curve values and the original fitter, including its pre-sort sampling offsets.
AutoModeller is now a plain class but C1 commitPath still looks it up as a singleton;
restore explicit ownership through the shared pencil collaborator. Split the live
modelToInteractor toolkit adapter into a C1-only translation unit: numeric fitting
must not pull Interactor2D/Panel symbols into Qt. A seed-taking constructor may
retain the wall-clock default while enabling two authoritative fitter instances
with the same RNG state for focused original/native proof.

Replace the original point-list range erase/append as one ordered owning membership
delta, reusing PointListMutation's storage/replay rules. The old range-for erase
invalidates iterators and can retain deleted selected pointers; preserve its defined
range/order semantics through the checked owner, not undefined storage behavior.
Preserve the original half-open [start,end) range predicate, including end-point
retention. No per-point history loop or whole-mesh snapshot. Live edit scans only the current
Guide's points and uses the last smoothed segment, existing Resampling::lerp and
Amp limits. Extract that numeric proposal and delete the old no-hidden edit body.
Retain update intent for equal-valued hits independently of changed scalar deltas.
The native quiet coordinate owner admits an empty edit reservation and checked
first-touch batch inclusion, so history captures only the k points touched by the
stroke, not n unrelated vertices. Subsequent proposals merge into that same action.
Capture/preflight rules remain centralized in VertexCoordinateEdits; a pencil child
must not implement another inverse packet/history host for scalar edits.

Before adding the new gesture branch, extract the editor's cached hover/current/
trailing-hit and point-selection preparation into a concrete GuidePointSelection
collaborator delegating MeshSelectionGeometry/PointListInteraction. It owns that
cohesive point-selection state and counts; the parent retains box/gesture routing,
tokens and preparation/publication. Reduce the original editor materially, keeping
it below 800 lines after the pencil addition. No partial-class helpers dump or new
generic gesture framework.

Cost: create moves append in O(1); their required owning path render product may
copy/project p stroke points, matching C1's existing paint preparation. Count this
work explicitly instead of describing immutable publication as free. Release owns existing path sort,
1024-sample fitting and O(n+m) local membership work. Edit moves retain original
O(n) point scan plus k writes and the required local curve product, independent of
other guides/history. Navigation reprojects owning path geometry with zero fitting,
DSP or Single work. Paint order remains final box, blue raw-pointer tail, smooth
orange path, then marquee, including inherited original line width. Characterize
forward/reverse/repeated-X create/edit traces, two moves/release/undo, cancellation,
retirement and focus-safe tool keys before claiming completion.


Pencil integration is implemented and verified at the current checkpoint. Shared
PencilInteraction owns action precedence, bounded smoothing/endpoint append and
ordered sparse edits; Resampling owns block interpolation. The installed IPP's
optimized 32f division differs from original scalar division by an ULP after
ippInit (ratio 0x3fa1e6fb vs 0x3fa1e6fc; final 0x3f757b94 vs 0x3f757b96).
Constant division also differs, and Accelerate uses a reciprocal. The shared block
lerp therefore retains only scalar float division as an exact-rounding fallback;
subtraction, separate products/addition and clipping remain Buffer operations.
Strict bit equality is retained. Diagnosis: `build/guide-pencil-lerp-diagnosis.log`.

Original release uses the last recorded drag pointer; it does not ingest new
release-event coordinates. Original Escape deselects and clears the box while
leaving Pencil action/path active. Native routes Escape as that semantic command
and retains its input token so drawing can continue. Actual Qt capture loss ends
ownership: accepted Edit values are committed, while a not-yet-accepted Create path
is discarded without fitting. No inverse or discarded-table work occurs during
destructive target retirement. Per-event touched intent controls movement preparation. Active C1 refresh clears
Pencil's DidMeshChange to LoweredRes=false, so only a touched raw release endpoint
requests another local table/Restore. Earlier changed scalars remain in the one
history action and its global publication; hit→miss→miss-release adds no local work
after the first hit. History intent and table preparation are separate facts.

The tool slice extracts one AuthoringToolState and shares original button, collapsed
trigger and caption-span facts. Tool layout/popup retains four original slots and
TOOL caption over slots0..2; only the real Selector/Pencil buttons are exposed.
Existing preset C++141→12 and QML139→37 delegate one shared native callout transport;
TOOL paints transparently over the one preset-owned general background. Focused 4/5
keys belong to the authoring input and cannot consume Save filename typing.

GuidePointSelection (178cpp/81h) now owns checked point identity/query/publication;
the editor remains 799 lines after tool/Pencil routing (799 before that extraction
and the later stroke integration).
The behavior-working refactor separates press admission from Selector dispatch and
point selection, and centralizes deselection publication and shared movement settings.
The parent no longer includes the mature Mesh/PanelState layouts. PointListPencil is a
concrete quiet stroke owner; VertexCoordinateEdits shares first-touch
batch capture rather than storing all Guide points in history. Point identity/query
mechanics, quiet stroke state, ordered membership, publication/preparation and toolkit
submission each have an explicit owner; no mesh snapshot or second fitting algorithm
is introduced.


A real repeated-X Create reproduced Rasterizer2D.h93/94 guards then SIGSEGV. The
shared fitter now rejects exactly its original pre-sort endpoint span==0 before
allocation, path mutation or RNG use. Every defined nonzero span, including reverse
strokes and original pre-sort sampling offsets, remains unchanged. Strict seeded
valid→rejected→valid proof checks path/RNG continuity. This is a bounded safety
correction to formerly undefined vertical creation, shared by both hosts.


### Implemented cross-region reload collider lifetime

The combined real Envelope coordinate/marker, Guide point and Delay workflow
preserves full exposed Envelope membership, prepared marker indices, Guide point
triples and Delay owner JSON through physical private Save As, another preset and
public Main reopen. A further Cello reload and two group movements, followed by
exact Undo/Redo, guard the storage lifetime rather than only final saved values.

EnvelopeEditSource retirement now replaces its cached Key collider after revoking
ready/serial/epoch admission and before its final scalar-retirement callback.
This follows the existing surface-owner lifetime. Old scalar contexts keep their
checked target and cannot admit retired storage; new contexts receive fresh empty
collision ownership. No collision algorithm, per-move work, domain branch or
second lifecycle protocol is added. The replacement allocates fixed state at
retirement; normal old-cache destruction remains local to its retained cache.
Production changes two lines in one cpp with 619 lines; its 152-line header is unchanged.
Refactor/style/hot-loop review is complete. LLVM18 exits0 with two advisories at
unchanged source sites 196/302; no diagnostic targets the change. No executed
baseline-lint comparison is claimed. Current evidence, baseline failures and
visual qualifications are in the cross-region verification artifact.


### Implemented primary-axis and morph-link keyboard parity

Unmodified 1/2/3 select Time/Red/Blue; t/7,k/8,m/9 toggle their links. The six
original metadata/default-key recipes now live in MorphPanelPresentation and
reuse JUCE KeyPress's modifier/ASCII-case matching. C1 retains its MainPanel
primary orchestration and existing link/highlight completion. The replaced C1
metadata and action branches are deleted. CycleMorphDocument is unchanged.

Qt routes through Main's existing after-child handler, excluding TextInput and
TextEdit focus, and calls the same owner operations as its pointer controls.
There is no global shortcut, copied interaction policy or second preparation
coordinator. Decoding costs six commands/two aliases independent of document size.
Link keys preserve authored values and perform no canonical graphics stages or
publication in the checked sequence. Primary changes retain the existing source
refresh. Modified keys, filename/numeric entry, effect arrows and tool keys 4/5
remain with their original owners.

Actual held Envelope input retires synchronously when Key2 mounts E3; a late old
item event cannot write values or history. Both normal and minimum Main work at
DPR1/2. Test setup fences content size and width publication after resize/load;
its initial stale viewport observation is preserved, with the original point-hit
predicate retained. Unique capture tags preserve each size separately. The full
nine-check morph window suite passes Debug DPR1/2 and Release. Fifteen related
model cases pass 4,093 assertions with the sealed original receipt resolved;
five original geometry/registration cases pass 722 assertions. No optional model
reference skip is counted as success. Transport/editor and tool checks pass;
the existing live-audio Transport opt-in remains explicitly unrun.

The production boundary is six cohesive files (111 added/43 removed), with cpp
sizes 126/220/568 and headers 70/92. Four LLVM18 advisories remain at unchanged,
source-mapped sites; no new decoder site is reported. No executed baseline lint
comparison is claimed. The broad C1 presentation tag additionally reaches an old
MorphSlider paint fixture with an unregistered document dependency and crashes;
that was recorded separately and has since been retired in the authorized
test-pruning slice after preserving its independent original overlay coverage.
Refactor/style/hot-loop/size review is complete. Final receipts, visual
qualifications and source projection proof:
`build/qt-morph-policy-shortcuts/verification.json`.


### Established MorphSlider source rendering-test pruning

The obsolete instrument-bound C1 Morph paint case and its exclusive helper are
removed. Its frozen original overlay arithmetic, clipping, eye placement and
opacity now supply the existing Qt case across all 36 original states. Exact
geometry/ink assertions remain independent of the shared production overlay.
Qt image qualifications stay at the existing 98% aggregate/95% close-pixel
thresholds; the old same-backend exact C1 bitmap calibration is retired, not
claimed as exact cross-toolkit pixels. The two original base-slider cases remain
byte-identical and pass 86,521 assertions; nine native slider/Morph cases pass
104,635 assertions, with no diagnostics. Only two test files change, net −24 lines;
shipping rendering and instrument owners are unchanged. The reviewed patch,
coverage transfer and guarded build/run receipts are indexed by
`build/qt-rendering-test-prune/verification.json`.


### Implemented modified morph endpoint keys

Shift Home/End target Red 0/1; platform Command Home/End target Blue 0/1. C1 command
IDs/defaults/labels remain unchanged and four old metadata/action branches are
removed. CycleMorphDocument captures an owning completion receipt without accepting
again or incrementing generation. Both acceptance and completion use its existing
origin scheduler, preserving synchronous Slider assignment boundaries. C1 retains
its display/graph/live body; Qt owns only exact modifier translation and per-control
receiver-bound coalescing. Pending work clears before delivery, reads latest owner
state and survives projection retirement during notification through a weak owner.
Destruction before queued delivery cancels that control's callback.

PresetSession accepts shortcut controls with its existing origin excluded, then
publishes focused control values. It preserves ordinary quiet Playback handling;
a discarded global quiet guard had suppressed real frame refresh and is removed.
No new bypass state, transaction, preparation coordinator, DSP or geometry algorithm
is added. Each key has O(1) numeric/queue work plus the existing canonical render
route. The new sequence proves no mesh-owner copies, codecs, file loads or history
entries, exact isolated/coalesced/latest-owner Blue rows, reentrant input and both
receiver retirement boundaries. C1 adds a queued completion notice; historical
observer totals are not claimed unchanged. Exact 0/1 endpoints and the tested float
intervention do not certify arbitrary-double display echo.

The production boundary has thirteen files; largest coordinator growth is
PresetSession 1,594→1,604 cpp /295→299 header. Its ten-line method keeps origin ownership
private and delegates acceptance/publication to existing collaborators. It adds
no domain decision or node-family switch. C1's eleven speculative guard lines are
removed after sharing dispatch; its original live route tail is restored. Refactor,
style, hot-loop and responsibility review are complete. Final source hashes, actual
Debug/Release checks, original numeric references, visual and lint qualifications
and the separately retained audio-reference RED are in the verification manifest.

### Implemented zoom-scaled morph navigation

MorphPanelPresentation owns the original command metadata, twelve ordered defaults,
modifier-to-axis rule and float position recipe. C1 retains Tour arbitration,
unregistered manual command fallback and primary Playback orchestration; its old
axis/math and metadata bodies are deleted. Qt translates keys/modifiers, supplies
the actual Waveform3D raw zoom width and delegates to the existing control queue.
Strict default matching does not create aliases for combined modifiers.

Playback reflects already accepted progress under its existing retained HostState
and scoped guard, covering both primary-accept sites without advancing the observed
morph snapshot. The later ordinary completion remains observable; equal clamping
still requests primary progress. Four canonical stage counters exclude original
Playback raw preparation and cannot establish zero total work. Numeric/key/queue
work stays O(1); mature owners retain simulation and local/canonical preparation.
No copied interaction/DSP algorithm, preparation coordinator or persistent state is
added. Refactor, style, hot-loop and responsibility review cover eight production
files; Main grows eight routing lines, all changed C++ stays below review triggers.

The native twenty-row case uses recorded float words and original phase facts.
Actual UI retains local-slider arrows, genuine text fields and exact modifiers.
QtTest multiwindow keys target the active window, so focused-control helpers now
verify Main activation before physical keys; intentional capture/focus-loss paths
are unchanged. The first composite Blue-value failure remains preserved and
unattributed, with improved failure facts and later strict passes. Original numeric
outputs, cancelled-run limits, source-qualified lint sites and visual comparisons
(including one retained 1×19 Morph-edge difference) remain explicit in the manifest.
