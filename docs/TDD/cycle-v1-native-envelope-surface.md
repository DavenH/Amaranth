# Envelope surface display

Status: display/authored rails, bounded Volume selection, inspector rejection,
middle navigation and admitted Amp Guide gain are implemented and verified in
Debug and Release. The bounded SimpleBass Volume/Red non-marker coordinate
sequence also preserves exact raw/completed products, release and sparse Undo/Redo.
Other-group input, remaining coordinate routes, Envelope topology and nontrivial
implicit markers remain in progress. This does not complete frontend parity.
Original observation baseline is Create commit `40dd1e78`. The companion owned
Connect/Extrude probes are separate rejection/no-op observations and are not
included as implemented topology in this slice.

The visible contract is MainPanel's existing envelope slot: Time primary shows
Envelope2D; Red/Blue show Envelope3D. Envelope2D's group/layer/configuration
controls remain above either canvas. `addCorePanels`, `toggleEnvPanel`,
`setPrimaryDimension`, and CycleLayout's envelope leaf selection are the
authorities. Before this slice, native Main.qml always displayed EnvelopeCanvas
and CycleLayoutItem always read the Envelope2D leaf. The actual Main RED exited
with one missing `originalEnvelopeSurfaceCanvas` failure after a physical Red
button click, with no warning and stable source/runnable inputs. The real Time
window was captured before Red. Evidence:
`build/qt-envelope-surface-integrated/native-dpr1/native-red/receipt.json`.

Actual C1 Volume Red/Blue lifecycle output is 493×128 samples, with a true
Waveform3D drawable width 493 versus the Envelope3D drawable width 685. Return and
ordinary UI-drained products match the subsequent explicitly requested E3 Update
byte-for-byte. Disabled Volume remains visible/active and retains identical
numeric values; switching to Time unmounts the surface and keeps its last Blue
owning column data. This establishes the display source contract only, without
pixel or authoring parity claims. Source/recipe/object/library/runnable closure
was unchanged around both serial probe processes; no repeat run was needed.
Evidence: `build/qt-original-surface-probes/attempt-01/first-outcome-review.json`
and its immutable per-probe logs, JSON and closure receipts.

## Original observation gate

The applied producer
`cycle/src/App/tests/TestEnvelopeSurfaceDisplay.cpp` reuses
OriginalSurfaceAuthoring::Fixture and its real C1 repository/services, public
MainPanel primary changes, actual Pitch/Volume Button callback objects, and the
existing public enable-control callback. No mesh coordinates, morph values,
owners, grid values, or private update flags are injected.

One case/tag `[original-envelope-surface-display]` produces
`volume-display.json`, twelve ordered phases:

1. Time/Volume after actual group callbacks, normal Main layout at 1920×1016.
2. Red switch return; ordinary UI drain; explicitly requested E3 Update.
3. Disabled Volume return; ordinary UI drain; explicitly requested E3 Update.
4. Blue switch return; ordinary UI drain; explicitly requested E3 Update.
5. Re-enable through the control and return to Time; ordinary UI drain.

Only the three explicitly named phases call `E3Rasterizer::performUpdate`.
Every lifecycle row is captured before that intervention. The fixture itself
has an existing public Red→Time setup prefix and does not supply an untouched
cold E3 grid; the output prefix states that fact. Reusing previous E3 columns in
Time or observing stale columns after a primary switch is evidence, not a
fixture failure to fix by refreshing early.

Each phase captures actual mounted envelope zoom panels and their bounds,
EnvelopeDelegate's separate `surface.isVisible()` fact, Main/controls bounds,
real Waveform3D and Envelope3D drawable widths, current group and both
interactor group facts, props-active versus E3 input-active, E3 base current/
target/depth morph, dimensions/detail/increment, mesh counts and existing
canonical update hooks. Numeric columns are copied under E3's `arrayLock` into
owning native Float32/base64 bytes, with exact offset/count/x/key metadata and
content-addressed deduplication. No sampler or interpolation is copied.

`CYCLE_ENVELOPE_SURFACE_EVIDENCE_DIR` writes a checkpoint after every phase;
`CYCLE_ENVELOPE_SURFACE_ORIGINAL_DIR` compares the completed JSON byte-exactly.
This is a source/product gate, not a rendered screenshot or authoring gate.
The explicit Update phases check only the existing width/increment and 128-row
source contract. Lifecycle rows never assert those columns are fresh.

## Active display implementation design

The approved implementation shares C1 E3's small resize/bind/sweep recipe through
EnvelopeSurfaceGraphicSource::prepareGrid. The C1 wrapper retains its array lock
and rasterizer; the native facade owns a separate instance of that same shared
EnvelopeMorphSurfaceRasterizer, private mutable grid, and one owning float/record
capture. VisualDsp::resizeArrays retains envelope key metadata and row packing.
No interpolation or sampler is copied. The C1 wrapper shrinks from 53 to 35 cpp
lines. The facade reads the current durable selected mesh, matching E3; chooser
preview binding remains the existing separate Envelope2D behavior.

EnvelopeSurfacePresentation shares the original title, blue gradient and literal
viewport facts between C1 and Qt. ColumnSurfacePresentation::Builder gains a
bounded uniform linear-grid prepare/project split. Rectangular eligibility is
collected in its existing sizing traversal, preserving mature operation counts.
Both callers use the same existing value/palette and position helpers; C1 moves
its vectors back before projection to preserve allocation reuse. Logarithmic and
ragged grids retain their established path. Projection retains the exact
ramp(0,slope), including ignoring firstX, and terminal scaled first-row Y+15.
Navigation projects immutable colours/strip metadata without copying source
samples or performing DSP, palette mapping or downsampling. Each owning projected
product copies its prepared RGB/strip arrays and writes emitted XY vertices; this
is O(emitted vertices), not a zero-memory-work claim.

EnvelopeSurfaceModel participates in the existing subscribeAuthored Source
phase; GraphicProductsSource and canonical preparation are unchanged. It quietly
installs owning numeric/colour state before checked metadata/column notices,
using the existing round and QPointer guards across destructive callbacks.
A child-QObject QPointer declared before owned fields survives their teardown:
source() and projectSurface() consult it before touching metadata/caches, so an
attached viewport's metadata.destroyed callback is safe while the outer QObject
still exists. This observes actual lifetime, not provider availability/readiness.
The same lifetime case retires GraphicProductsModel while E3 remains alive and
projects another zoom from its retained owning grid without source preparation.
Time mode retains cached Blue/Red data. Current-primary movement reuses
CycleMorphDocument::requiresGraphicGridRefresh and retains the prepared grid;
secondary morph and selected source/group/layer changes request the existing
completion queue. Existing MeshLibrary admission rejects retired/nonselected
source events. No new epoch, publication queue or source-family switch is added.

The native facade preserves E3's default-null Guide provider. Original bootstrap
binds only Time/Spect/Phase rasterizers and never installs an E3 provider; the
shared rasterizer establishes its own scope from that field. It also preserves
the original aliased getMorphPosition() call form during the sweep, rather than
assuming an independent copied base context is equivalent. The resulting owning
context is captured for exact original comparison.

Main uses the real public primary to choose the existing shared 2D/3D layout
leaf and canvas. Existing group/layer/configuration controls remain. The new
canvas has original column rendering and native viewport navigation, with no
point/input authoring owner. QuickTestMain constructs the same real model for
all test roots. The same Main workflow covers 1920×1016 and 880×540; each init
reloads Cello, with separately named Time/Red/disabled/Blue/navigation/layer
captures. Native tests use real PlaybackModel, keyboard and position publication
with frozen Float32/metadata, plus navigation/group controls/counters and
checked/destructive Source publication. The shared test reuses its frozen
original recipe at three zooms after source/palette retirement.

## Restored WavePitch admission

Final source review found the native facade's Volume..Scratch range guard added
an admission policy absent from C1. Forced WavePitch restoration is already an
admitted ordinary FX mesh state (`EnvelopeEditorState::selectGroup(group, true)`),
even when sample-dependent interactive group selection is unavailable. C1 E3
reads that current mesh and uses the same Mesh-capable surface rasterizer; an
empty-cube mesh yields owning zero-filled columns, not no product.

A separate original selector restores WavePitch through the real public
EnvelopeInter2D::switchedEnvelope(group, true, true) path, then observes public Red
and ordinary UI drain before any explicit E3 update. It reuses the owning column
writer without changing the frozen twelve-phase Volume oracle. Native restored
selection must retain that owning surface. The facade reuses the now-public, otherwise unchanged EnvelopeEditorState::hasGroup
query for membership; do not substitute groupAvailable, enabled or configuration rules.
This preserves restored display, without exposing unsupported sample editing.

## Verification checkpoint

The independent original display gate passes 13,031 assertions over twelve
phases. After the shared extraction, the unchanged producer passes 13,034
assertions including three added reference-comparison assertions: the complete
JSON is byte-exact to the frozen first result. The separate restored WavePitch
original case passes 996 assertions and produces 493×128 zero-filled columns from
its empty ordinary mesh. The final combined original run passes two cases / 14,030
assertions, with both complete JSON files byte-exact to their frozen references.
This does not normalize or force normal-lifecycle products before observing them.

Four native model cases cover original owning Float32 values/column metadata/base
morph and lifecycle facts. The restored WavePitch regression first fails at null
publication, then passes 2,993 assertions after the shared membership fix. The
focused native regression selection passes 48 cases / 78,198 assertions, including
all four new cases, Envelope curves/controls, layout and graphic completion.
Shared column presentation passes eight cases / 870 assertions over exact original products,
ragged/log operation counts and prepared navigation after source retirement.
Focused RHI column rendering passes seven cases / 794 assertions.

Actual Main passes normal 1920×1016 and minimum 880×540 at DPR1/2: four behavior
rows, eight reported QtTest checks, 64 captures, stable source/binary windows and
no warnings. The final workflow also restores WavePitch through the shared command
and captures its retained surface plus the returned Time canvas. Physical
Red/Blue/Time controls, retained disabled gradient, wheel zoom/pan and group/layer changes use the real products. The first integration's
wheel assertion accidentally retained a live QML QRect reference; recording its
primitive width fixed the observer without changing product navigation.
The first isolated renderer run exposed missing authoring-type registrations in
its older canvas fixture; adding the real four types restored its seven checks.
Both failed runs remain in the evidence package.

Original GL-inclusive Time/Red/Blue screenshots use the qualified pre-extraction
Release C1 runnable. Normal frame geometry matches the native frame at
(67,849,699,165). Original-resolution review of normal/minimum DPR1/2 finds no
blocking display discrepancy; exact field pixels are not claimed across different
startup prefixes. See `build/qt-envelope-surface-integrated/visual-review.md`.
This does not establish missing rails/intercepts, inspector authoring, physical
middle capture, latency or continuous flicker behavior.

Final Debug app/model/QuickTest/shared/C1/rendering targets and both Release
applications build. The exact native-presentation exclusion check passes once in
each profile. All six final closure commands succeed with unchanged watched inputs.
LLVM18 analysis of seven production units leaves eight advisories reproduced at
identical source lines/checks/messages in the committed baseline and zero new
findings. The final restored facade rerun has zero diagnostics. Hot-loop math and
whitespace checks are clean. The compiler access error from initially calling the
private membership query is retained; moving that unchanged query to its public
accessor group fixes it without duplicating policy.

Evidence: `build/qt-envelope-surface-integrated/manifest.json`, final closure
receipts, semantic-final and native-dpr1/2/restored-integration. Production
review records cohesive owners and exact arithmetic/lifetime checks in
`build/qt-envelope-surface-integrated/display-final-production-review.json`.
The new model is 208 cpp / 97 header lines: Source queue participation, owning
installation, checked notification and cached viewport projection for one surface.
Its stable collaborators are EnvelopeSurfaceGraphicSource, GraphicProductsModel /
GraphicCompletion, NumericCurveSource and ColumnSurfacePresentation::Builder.
Sampling, source/group commands and projection maths stay with those owners;
no input/history or unrelated-family policy enters the model. C1 E3Rasterizer's
wrapper shrinks from 53 to 35 cpp lines; its old local preparation recipe is
removed. ColumnSurfacePresentation grows from 231 to 343 cpp lines for one
prepare/project contract used by both callers. Main stays composition-only at
786 QML / 512 C++ lines. No Cycle V2 production source belongs to this slice.
Further envelope authoring belongs behind a separate concrete host over shared
interaction cores; its first original observation must preserve the normal
lifecycle before any separately labelled explicit input update.

## Display scope and following authoring gate

Deliver non-Time envelope surface display, automatic Time/Red/Blue switching,
shared controls, current group/layer/morph updates, original grid/title/blue
gradient and navigation. Reuse `EnvelopeMorphSurfaceRasterizer` unchanged for
cross-sections. E3's C1 wrapper supplies width, 128-row resolution, dimensions,
selected envelope mesh and Time-reset base morph; an envelope-specific source
boundary must own the equivalent product independently of toolkit components.

Envelope3D uses Panel3D's column-strip gradient path: its inherited
`getScalarSurfaceMaterial` returns false. Use the existing shared column
presentation and Qt ColumnSurfaceItem, not the Waveform scalar material. Keep
sample preparation/capture in the existing graphics coordinator's completed
round; Qt owns immutable product projection and GPU lifecycle. No second
coordinator, canonical DSP copy, or preparation from paint/navigation.

E3 preparation scales with the requested columns and each existing 128-sample
cross-section traversal. Existing column presentation scales with emitted
vertices/values; count its work truthfully. If navigation needs a preparation/
projection split, extract it inside the existing builder for both callers;
do not reproduce its palette or projection algorithm in another model.

Authoring remains a following bounded gate: actual hover/down/two distinct
moves/up/Undo/Redo and inspector publication. It must establish envelope=true,
ignored Time, Phase-as-Time vertical coordinates, Key collision, no opposite
interactor and actual disabled/RT rules. Current SurfaceAuthoring's concrete
Wave/Spectrum composition must not grow an Envelope family switch. Reuse
neutral selection/movement/topology cores behind a concrete envelope host.

Source-derived questions remain observable: E3 getMesh follows the current
Envelope2D group while its layerType remains Volume; MainPanel's envelope
visibility callback is empty while CycleUpdater's graph-rewiring method is
separate. Do not silently repair either, prefill a generic wireframe, assume
Envelope2D loop-duration semantics apply, or refresh away stale lifecycle data.


## Active original authoring observation

The dedicated original input producer is applied after the verified display
commit, with native authoring still unimplemented. Its authority is the real
EnvelopeInter3D / Interactor3D and shared selection/movement owners. It composes
the existing real Time/Time host only for repository/services, then uses public
Pitch→Volume controls, the actual enable callback if required, normal Main layout
and public Red switching. No Envelope family is added to the old mandatory-
opposite fixture. Three literal mesh/inspector serialization leaves gain narrow
overloads; old wrappers and field order remain unchanged.

Run `[original-envelope-surface-input]` first. It observes normal Volume/Red/RT-off
hover, down, two held movements, up, actual Undo and Redo, with separate return and
UI-drained phases. Empty pairs, no current point, no movement/history and no paint
commands are valid observations. No input cache, selected vertex or mesh data is
injected. Only after inspecting that normal result may the separately fresh
`[original-envelope-surface-input-capability]` selector call one labelled original
input Update and repeat the sequence. Capability must never replace lifecycle.

The recorder owns only toolkit submission facts and numeric JSON. Passive work
counters outlive their real host; E3 listener/resources/renderer restore before
host teardown. Event-return and post-original-paint copy/update snapshots precede
serialization. Inspector target specs are separate from actual focus ownership;
opaque addresses are diagnostic only. A nonzero process exit with an incomplete
checkpoint is a failed attempted phase, not a successful no-op. Evidence is
written under `CYCLE_ENVELOPE_INPUT_EVIDENCE_DIR`. Static peer review and exact old
wrapper-substitution checks pass. The selectors build and complete their
observations; current outcomes and qualifications follow below. The original
phase-cost contract and middle-input design remain in the evidence package; do
not add a native authoring target or advertise middle capture until this gate
establishes the real focus/cache semantics.


### Correct original visibility wiring before native input

The sealed original normal probe completes 15 phases / 6,135 assertions with zero
pairs, no movement and no history. A separately fresh explicit input update
completes 17 phases / 7,919 assertions, populates 48 pairs, but its two movements
are rejected and emit MeshVertexMovement.cpp:205 rollback assertions. Neither
sequence establishes successful editing; the rejected gesture stays an open,
previously observed collision-diagnostic family.

MainPanel::envelopeVisibilityChanged was an empty stub. The existing
CycleUpdater::envelopeVisibilityChanged already owns exactly the required
idempotent edge switch: envDlg→env2 in Time, envDlg→env3 otherwise. Main already
calls its visibility callback after mounting the corresponding panel, and updates
E3 dimensions before SourceMorph publication. The bounded fix delegates that
callback to the existing owner. It adds no graph algorithm, direct cache update,
new state or new preparation coordinator. Source work stays the required local
interaction preparation after existing envelope work; pointer-phase algorithms
and their complexity do not change.

MainPanel remains its existing 1,123-line composition/router: layout delegates to
CycleLayout, toolkit mounting and existing service callbacks remain local, and
all dependency policy stays in CycleUpdater. This one-line delegation removes an
unimplemented routing boundary without adding another responsibility. The new
regression follows public Red→Time→Blue switches and requires prepared pairs
without an explicit input update. The regression passes 11 assertions. The
unchanged normal sequence now completes 15 phases / 7,075 assertions with 48 pairs
throughout, preserving the exact baseline column metadata, sample bytes/hash and
owner morph (opaque storage addresses are deliberately excluded). It still rejects
the tested drag with two existing collision assertions and no mutation/history.
One additional real interior low-pole target, selected inside the viewport's 5–95%
phase band, also completes 15 phases / 7,075 assertions with that rejection. The
first point was near phase 0.0339, not exactly an endpoint; the interior point is
phase 0.0669. Do not infer that all original editing routes are unsupported.

Both Debug targets and the Release normal app build. Actual Release GL-inclusive
Time/Red/Blue captures complete with unchanged inputs, a clean filtered log and
visible rails/points over the original gradient. Root reviewed the normal Red
image at original resolution. Evidence: `build/e3-wired-release/receipt.json` and
`e3-input-candidate/original-outcomes.json` under the display evidence root.

The Debug app crashes in JUCE LinuxComponentPeer::repaintOpenGLContexts at
juce_Windowing_linux.cpp:358 after Red. The identical Debug control with the empty
callback reproduces the same SIGSEGV; it is not attributed to this delegation.
GDB evidence is in `build/e3-wired-gdb/` and `build/e3-baseline-gdb/`. The failed
capture also reports an existing startup VisualDsp.cpp:32 NaN guard. A preceding
harness timeout used a 112-byte Unix-socket path; the successful Release run uses
a short path. These failed attempts remain preserved; no SDK or unrelated DSP
change is included.

The pre-fix traces are sealed; never replace them or present explicit capability
as normal behavior. This repairs original interaction preparation and supplies
honest reference data, not native authoring completion or an admitted drag claim.
Continue native authored visuals using the shared cores without making the
existing rejected gesture a prerequisite for legitimate visible overlay work.


Final style closure: LLVM18 analyses the actual Debug app MainPanel.cpp recipe;
all four warnings reproduce at identical unchanged baseline source/check/message
sites, with zero new findings and unchanged input windows. The first baseline
archive missed tracked cycle/CycleDefs.h; that exact baseline header is restored
and only the baseline TU rerun. Failed and corrected logs are retained. The final
public-switch regression passes again after the interior probe is added; Debug
app/tests and Release app builds complete. No new math or domain algorithm enters
the one-line production delegation. Detailed receipt:
`build/qt-envelope-surface-integrated/e3-input-candidate/verification.json`.

## Active native authored visuals

Implement the bounded read-only authored passes independently of rejected drag
behavior. EnvelopeSurfaceOverlayModel owns one existing MeshSurfaceOverlay and
owning SurfaceOverlayProduct/PointOverlayProduct publications in the existing
Decoration phase, after Source binding installation. Shared slicing, guide paths,
point capture, projection and toolkit paint remain authoritative. No Envelope
family is added to the Wave/Spectrum authoring orchestrators; no input, history,
hit-test hover or physical middle capture is advertised by this slice.

Supply original E3 facts: Red/Phase/Blue dimensions, ignored Time, no Scratch
applicability, nonwrapping Phase range, fixed Volume selected-list group, original
ownerless-point depth ranges and no opposite cube. Authoring lines use the real
repository Guide provider even though the numeric E3 grid has no provider.

Extract the existing graphical-mesh getter into EnvelopeGraphicSource and reuse
it from C1. Typed-null remains null; only missing effective WavePitch may use C1's
supplied private backup. Native creates no backup. Authored paint follows the
admitted graphical preview while the numeric grid remains durable. Membership,
effective identity and the actual bound getter establish ownership; numeric E2
readiness and enablement do not establish or deny E3 ownership.

Dirty source/selection intent retires the local pending notice. Lost ownership
masks owning paint synchronously, and publication rechecks ownership as well as
the existing round. Do not add another epoch, coordinator or preparation queue.
Paint products own numeric data; retained navigation never borrows mesh topology.

The read-only authored implementation is verified. Three focused native cases
pass 4,412 assertions against the frozen normal-wired original: exact pairs,
free/selected/current points and ordered line commands, graphical preview versus
durable numeric ownership, disabled/unready membership, stale notices,
retirement/reentry and owning navigation. Existing Wave/Spectrum default-fact
behavior and E3 display regressions pass the complete frozen-reference run:
13 cases / 226,458 assertions with no skips or JUCE assertion diagnostics.

Actual Main normal/minimum and DPR1/2 pass four reported checks per scale and
produce 32 images each at `native-dpr{1,2}/authored-first`. All input windows are
stable. Read-only actual-size review accepts the rails, outlined points, crop
alignment and group transitions. All 28 panel crops are exact full-window regions;
Red and disabled surfaces match in every size/scale pair. Matched normal Red has
mean absolute RGB difference 0.4293/255 from the actual wired C1 capture, not pixel
identity. Blue/later groups retain prior navigation; they are qualitative views,
not matched-viewport point-count or pixel oracles. Original minimum/DPR2/group
pixel references are absent; exact owning facts/commands and all-scale native
geometry provide the qualified proof. Review:
`e3-authored-visuals-candidate/visual-acceptance.md` beneath the evidence root.

EnvelopeSurfaceOverlayModel remains 230cpp/80h. MeshSurfaceOverlay is 278cpp/162h;
new optional domain facts preserve existing callers' defaults and delegate free
points to Mesh2DSelection. No new family switch or copied algorithm is added.
The existing C1 graphical getter is deleted in favor of EnvelopeGraphicSource's
shared exact getter; typed-null and missing-WavePitch fallback stay distinct.
Pure line reference assertions and the existing E3 fixture are shared between
tests; no new rendering or input implementation exists only for a test.

Both Debug/Release native apps and C1 build. Relevant owning/RHI/original-GL
regressions pass; native presentation exclusion passes in both profiles. LLVM18
finds no new production diagnostics after exact baseline qualification. Shared
ownership/lifecycle tests cover destructive notifications and no domain work on
passive navigation. Manifest/checklist:
`e3-authored-visuals-candidate/verification.json` beneath the evidence root.
Native input/inspector focus and admitted movement remain explicit subsequent
work. This visual slice does not bless the original collision-rejected drags or
complete full frontend parity.

## Active bounded native click, inspector and middle gate

Read-only authored visuals remain verified. The next supported slice is real
Volume/Red hover/current, click/up selection and inspector focus, plus middle
navigation. The sealed normal original trace already proves hover and down
success before the rejected movement; isolate a no-move release and separately
observe middle-down/two fixed-local-X upward moves/up/Undo/Redo next. Use the
actual original objects, current zoom and delivered integer pixels, with no
forced input update, selected/cache writes, collision disabling or replacement
mesh. Middle inherits ViewportNavigation and bypasses vertex movement normally;
its runtime outcome and exact phase/cost facts remain required. Do not infer
admitted point movement from either sequence.

Transfer the current model's binding/facts/MeshSurfaceOverlay into one concrete
session-owned EnvelopeSurfaceAuthoring; retain owning toolkit publication and
GraphicCompletion order in the model. Reuse SurfacePointSelection, selection
frames, inspector publisher, AuthoredPointInputItem/MiddleZoomCapture and shared
viewport math. Do not add Envelope to SurfaceAuthoring's family switch, compose
an Envelope2D input owner or create a second overlay/preparation authority.
Shared source facts must carry Key collision and envelope pivots while keeping
old Wave/Spectrum defaults exact. Extract only checked index/coordinate storage
from PreparedMeshSelection for the E3 owner; remove the original bodies and
reuse the existing MeshCubeIndex. Binding currentness must have one authority.
No per-event mesh scan/copy/serialization, fake opposite or curve preparation.

SurfacePointSelection and PresetSession exceed size review thresholds. Record
responsibility transfer/deletion and policy owners before implementing; session
work is composition/retirement only. View capture must share original down
frames/focus ordering without starting a coordinate/history transaction. E3's
empty extra release must not borrow Envelope2D marker completion. A QML input
component slot can reuse existing surface visual composition. Preserve disabled
Volume display/input facts, pending input fencing and current read-only group/
preview behavior; other-group storage quirks and admitted drag remain separate.
Authority/cost/source audit and exact saved successful facts:
`build/qt-envelope-surface-integrated/e3-input-candidate/next-native-input-gate.md`
and `next-input-existing-success.json`. The next small original selectors and
native behavior remain in progress, not complete frontend parity.

The isolated original gate now completes with stable inputs and no assertions:
click has seven phases / 3,279 test assertions; middle has fifteen phases / 6,928.
Click selects vertex 8, retains inspector E3 focus through release, and changes
neither mesh, zoom nor history. Middle delivers x 256 with y 97→89→81; zoom changes
(0,0,1,1)→(0.001946419244632,0,0.994701981544495,1)→
(0.003882524790242,0,0.989432036876678,1). Inspector remains E3; mesh and history
remain unchanged. Undo/Redo are no-ops and preserve the released zoom.
All event-return copy/serialization/deep-mesh counts and nine update-hook rows
stay zero; guide preparation stays at 10. Grid bytes/metadata remain owned observations.
These successful view/selection sequences do not certify collision-admitted drag.
Evidence: `e3-input-candidate/click-middle-candidate/{click,middle}/receipt.json`.

The next reuse extraction consolidates the three identical live-edit storage
identity checks in MeshLibrary::isCurrentEditableMesh. It preserves non-current
durable history resolution and effective-preview display admission separately.
MeshPointStorage transfers only the existing PreparedMeshSelection vertex map,
lookup and checked coordinate-target capture, borrowing an existing MeshCubeIndex.
Concrete owners keep target/mesh facts. Remove old map/capture bodies; no second
cube rebuild, binding authority, source epoch, eligibility switch or curve/DSP
preparation belongs in this helper. Exact policy/cost/deletion plan:
`e3-input-candidate/shared-storage-extraction-design.md`. This supporting
extraction is now implemented and verified; the concrete native host remains
pending. Old count meanings and existing publisher epoch retirement are preserved.

The final policy search also finds the identical live-edit decision in
SelectionGesture, GuidePointEditor, TimeEditSource and both membership owners.
Include those five literal delegations in the same extraction, retaining their
concrete group guards and leaving durable resolve methods unchanged. The shared
query owns current durable/effective identity; source readiness, publisher epochs,
history admission and preview display remain with their existing owners. This
closes eight duplicate decision sites without expanding the helper's policies.

The two new real-fixture contracts pass 612 assertions, including two coordinate
updates/commit and actual Undo/Redo while the durable layer is nonselected.
Existing selection, preview, inspector, membership and history regressions pass
33 cases / 663,401 assertions. All 35 cases have no reference skips or assertion
diagnostics. Debug Qt/model/C1 and Release Qt/C1 builds finish with unchanged
source windows; both native-presentation exclusion checks pass. Five production
units pass LLVM18 with 19 exact unchanged baseline warnings and no new findings.
Untimed semantic checks overlap only the separate Release build; no timing or
presented-frame claim is made.

PreparedMeshSelection loses its vertex map and checked-target implementation
(321→307 cpp); the noncopyable MeshPointStorage is 64cpp/40h and borrows the
original cube index. MeshLibrary's query stays in its target-identity boundary
(1119→1132cpp, 390→392h); SurfacePointSelection and GuidePointEditor only lose
duplicate predicates (863→861 and 975→974cpp). Their existing responsibilities
and stable collaborators are unchanged; no source-family dispatch, second cube
pass, source epoch, DSP/sample preparation or new toolkit behavior is added.
Ordered review and exact proof:
`e3-input-candidate/shared-storage-candidate-v2/verification.json`.

The shared input fact/view-capture design is implemented and verified at
`e3-input-candidate/shared-selection-view-design.md`. It supplies literal collider
and extra-up facts, passes the existing envelope spec to frame/drag algorithms,
and shares down-frame/focus preparation without a semantic middle transaction.
LayerTarget remains storage identity: the existing toolkit capture serial owns
event identity. The concrete host must have one input component and prove stale,
nested, rebound and cancelled physical delivery before enabling this route.

The shared view sequence and same-target publisher retirement pass two cases /
301 assertions; existing Wave/Spectrum click/focus, dragging, group selection,
Create/Erase and lifetime regressions pass 32 cases / 7,535,675 assertions without
skips or diagnostics. Both Qt application profiles build and pass native frontend
exclusion; four production units have two exact old LLVM warnings and no new ones.
Wave/Spectrum's disabled model middle routes remain disabled. This shared gate
does not enable native E3 input or establish physical capture parity.

The first reentrant assertion incorrectly expected a deferred session notice to
run before the core's return value formed. The corrected test preserves the
nested successor and explicitly assigns physical outer-down rejection to the
toolkit serial; no production behavior or target-identity guarantee is changed.
Failed/corrected evidence is retained. SurfacePointSelection grows 861→936cpp and
157→175h: existing preparePress, selector facts and focus/locate are shared,
concrete extra-up moves to owner-supplied facts, and no geometry/selection math is
copied. Source/frame/drag collaborators retain their respective policies; the
new methods coordinate their existing operations. Detailed review:
`e3-input-candidate/selection-view-candidate/verification.json`.

Source review also establishes that E3's inspector has deferred SourceEnvelope3D
scalar updates, while its raw/gain path prepares the actual E3 grid. The current
shared source interface conflates those callbacks; split that explicit facet
before claiming real E3 edit preparation. Cold bootstrap has no original E3
rasterizer/interactor to borrow. Reuse EnvelopeSurfaceGraphicSource's existing
grid recipe and one owning product, preserving Source/Decoration completion;
never substitute the 2D curve role or report a queued request as prepared. E3
inherits active=true, [0,1] scalar limits and empty extra-up. The common original
scalar callback also invokes implicit marker synchronization through E2's current
state; the separately named Amp observation now establishes the tested rejection
and completion behavior. Click/middle references remain immutable. Source and
retirement audit: `e3-input-candidate/native-host-source-authority.md`.

The real original Amp down/two-values/end/Undo/Redo sequence completes in RT-off
and RT-on: 19/21 phases, 9,174/10,140 assertions, stable source/binary windows and
no diagnostics. Both requests (0.837441265583038 and 0.712441265583038) restore
0.962441265583038 immediately and after drain, with the original overlapping-lines
feedback. Mesh, 493×128 grid, 48 pairs, markers and history remain unchanged; no
accepted scalar write or inverse is established. E2 binds the same Volume mesh
but both its current pointers are null, so implicit synchronization is false.

RT1 down delivers Reduce hooks while all four actual canonical detail flags
stay false. End return transiently reports pending-restore intent/increment 6;
after normal drain it is false/1 with Restore+Update. Preserve that queue phase;
do not invent a reduced numeric grid or report zero direct E3 preparation from
zero Updateable hooks. The inherited E3 raw snapshot is empty/nonsampleable,
not a required ready E2 curve. These facts support real context/rejected controls
and deferred end refresh; they do not establish accepted scalar/marker/gain
work. The subsequent accepted Guide gain checkpoint is below. Independent
40-phase analysis and immutable expected subset:
`e3-input-candidate/inspector-amp-candidate/independent-review.md`.

The subsequent native input integration is verified at the checkpoint below.
The session owns one EnvelopeSurfaceAuthoring, composing the existing MeshSurfaceOverlay,
MeshPointStorage (borrowing its cube index), SurfacePointSelection and inspector
publisher. The former model facts/admission bodies move unchanged; Qt retains
owning paint, completion transport and numeric/source QPointers. Required raw
input preparation is now explicit alongside deferred scalar preparation. The
existing EnvelopeSurfaceGraphicSource performs real raw work into a private
pending owning column product; the ordinary Source phase consumes matching
full-detail columns before Decoration publishes the overlay. No half-cohort
paint, second sampler or E2 readiness substitution is introduced. Detail uses
AsyncUIUpdateIntent's actual pending-restore semantics.

The shared AuthoredSurfaceCanvas gains a typed input-component slot; E3 reuses
its points, lines and tags while the existing AuthoredPointInputItem and
MiddleZoomCapture retain physical capture. Session owns primary/tool/load/chooser
retirement, save completion and history replay. E2's real pre-mutation and
before-detach boundaries revoke E3 borrowed input/index state before freeing
storage. Coordinate notices retain locally certified preparation; unprepared
notices await preparation without clearing unchanged indices. The facade queues
existing pending interaction effects before requesting the graphics cohort.

Display eligibility stays separate from durable Volume input eligibility. Other
groups and previews retain display only. Generic surface topology is explicitly
disabled for E3 pending reuse of its Envelope topology owner; do not expose an
unsafe generic Create/Erase path. The exact E2 implicit scalar-completion hook is
shared without manufacturing current vertices or selection. Accepted coordinate
dragging, nontrivial marker completion and additional groups remain unproved;
admitted Guide gain is verified separately below.

Both concrete host and Qt facade grow over 200 lines; their responsibility and
collaborator review is recorded in
`e3-input-candidate/host-bridge-candidate/responsibility-audit.md`. The host owns
one source composition and forwards interaction to existing cores; the facade
owns toolkit identity/publication, not domain algorithms. SurfacePointSelection
and PresetSession remain oversized existing owners: this slice adds explicit
source facts and composition/routing only, without a family switch or copied
geometry. Runtime semantic, physical stale/nested/cancel/rebind, normal/minimum
DPR1/2 and before/after image gates remain open. No input parity completion is
claimed by the artifact's static peer review.

The cross-owner review corrects the initial locally-prepared-notice assumption:
SourceLayerRefresh.bindingPrepared can certify E2's product, so E3 must always
awaitPrepared for a nonstructural same-source notice. This O(1) readiness fence
retains structural indices, pending raw and captured semantic edits. Existing
preparedGap supports their next movement; fresh press/view admission waits for
E3 Decoration. A middle view pin may cancel on a foreign source refresh. No
producer identity/epoch protocol is added. Source review:
`e3-input-candidate/native-integration/source-admission-review.md`.

Initial native gates pass: three input cases / 375,001 assertions; the existing
Envelope/surface default-fact suite passes 16 / 601,459; shared selection/drag/
creation/erase/lifetime passes 34 / 7,535,976. No skips or assertion diagnostics;
source/binary/reference windows are stable. Strengthened rejected-Amp completion
passes 242,039 assertions and proves exactly one real E3 grid preparation/copy
at deferred end for each RT mode. These untimed model runs overlap only disjoint
C1/QuickTest compilation. Debug Qt/model/Quick/C1 builds have completed; the
native presentation exclusion check passes. Initial compile errors (private
state access and a missing direct test include) are corrected and retained in
native-debug-build*.log.

Actual Main click/inspector/release passes normal and minimum at DPR1 with
unchanged preparation/copy/history counts. The first physical oracle incorrectly
counted one logical vertex as one painted point; the original eight linked
selected frames are the correct paint product. Another initial lifecycle oracle
held a live QML QRectF property reference; logs prove its supposed baseline moved
with the property. Detach comparison rectangles and diagnostic maps, retain the
failed cohorts, and rerun fresh processes per function/DPR. A mixed-function run
also received an unexplained out-of-sequence pointer; it is not accepted as a
middle result. Isolated middle passes both sizes at DPR1. Complete physical,
cross-owner replay, Release and lint acceptance remain open; no slice completion
or full frontend parity is claimed by these intermediate results.

The repeated unexpected desktop positions expose a literal toolkit dispatch gap:
AuthoredPointInputItem forwards every MouseMove while captured, including events
with NoButton. Original C1's mouseDrag route requires a held button. Preserve that
translation: captured movement requires a nonempty button set, exactly as
MouseInputSourceImpl::isDragging; unrelated movement must neither navigate/edit
nor clear a newer capture. Add a real QQuickWindow NoButton movement before the two valid
middle movements, retaining strict pointer/zoom/capture assertions and ordinary
original parity. This is a bounded shared input transport correction, not a
coordinate filter or production fallback. The attempted offscreen platform lacks
required native RGBA32F sampling and its warning correctly rejects that probe;
no scalar colour fallback or relaxed warning policy is accepted.


## Native Volume input verification checkpoint

The bounded input slice is verified. The combined model regression passes 51
cases / 8,137,560 assertions; after the readability-only all_of cache-predicate
rewrite, the 17 Envelope/surface cases pass 601,584. The cross-owner case passes
121 assertions, using a real existing-point click to establish a nonempty Redo
pin after removal truthfully clears selection. No forced selection/readiness or
replacement numeric provider is used. Rejected-Amp end prepares/copies exactly
one actual full E3 grid in both RT modes.

Actual Main at normal/minimum, DPR1/2, passes 22 reported checks and writes 132
captures. This includes ordinary click/inspector, exact two-move middle zoom,
quiet cancellation, primary retirement, nested successor begin-return, and a
buttonless-window-move regression. It fails on the old shared input dispatcher
and passes with the exact original any-button drag predicate. Existing Waveform/
Spectrum two-held-move, release elsewhere and Undo/Redo pass six reported checks
with 16 captures through the shared Loader composition. The lifetime test asserts
quiet held B movement; an enabled-state transition may deliver a fresh hover
after release, which is counted separately. Normal middle retains strict
through-release hit-search parity.

Debug Qt/model/Quick/C1 and Release Qt/C1 builds complete. Both native-exclusion
checks pass. Eight production LLVM units initially report one new readability
finding; only the changed numeric unit is rerun after correction, and the newly
changed shared input unit is checked separately. The final nine-unit coverage has
zero new warnings and stable exact input closures. Tests are untimed semantic/
visual proof; overlaps with disjoint compilation/lint do not establish latency.
Normal and minimum/DPR2 original-resolution images are reviewed. Font rendering
retains the documented native exception; no new visual blocker is found.

Refactor/style review: host345cpp/112h owns exact original source facts, one
borrowed index/storage and existing selection composition. Facade460cpp/126h owns
Qt identity/completion/publication and delegates interaction. The original model
loses its facts/overlay owner; no second sampler, cube map or capture state machine
is introduced. SurfacePointSelection938cpp/184h and PresetSession1578cpp remain
historically oversized: this change supplies explicit preparation facts and
literal lifecycle/publication routing only. Existing geometry/frames/history
owners retain policy. No new family switch or scalar math hot loop is added;
the sole std::isfinite candidate is the unchanged three-value command guard.
Detailed ordered review, receipts, failures and limitations are indexed by
`e3-input-candidate/native-integration/verification.json`.

Audio Settings is verified separately. Continue remaining authoring, compact/text
closure and matched repaint performance. Neither this checkpoint nor successful
native Volume input marks the whole migration implemented.

## Admitted Volume Guide gain — final verification

The real SimpleBass Volume/Red Amp Guide workflow is implemented through the
existing shared gain owner. Original and native RT0/RT1 numeric gates and the
actual normal/minimum Main knob pass. Debug/Release, native-boundary, six-unit
LLVM and visual closure pass and are recorded under
`e3-input-candidate/admitted-next/guide-gain-integration/verification.json`.
This completes an admitted gain workflow, not E3 coordinate editing, Envelope
topology, other groups or the full frontend.

### Authority, original reference and history

VertexGuideEditing owns gain arithmetic, first-owner aliases and original
Down/Value/End effects. VertexGuideEdits owns native admission and pending work;
EnvelopeSurfaceAuthoring calls existing raw/local owners. The original reference
uses the actual Knob listener on a real selected SimpleBass point and existing
Guide. The suppressed-load fixture needs the same public catalog refresh used
by FileManager post-load. Actual assignment/Undo/Redo/re-click remains a separate
prefix; it creates no mesh and repairs no selection or input cache.

The peerless C1 fixture omits only VertexPropertiesPanel's pending Main keyboard
focus callback, with an explicit trace qualification. All assignment, gain,
inspector domain focus, history and DSP callbacks remain real. RT0's thirty
complete phases repeat exactly after relabelling only five typed process-local
addresses by first appearance, preserving nulls, aliases, reuse and replacement.
The RT1 reference uses an explicit public setting transition before the gesture.
The clean pair passes 7,123 assertions in two cases without diagnostics.

Both real gain writes preserve C1's no-new-gain-Undo policy. The original capsule
reports raw durable JUCE history; SessionHistory deliberately denies command
replay during a held lease. Native tests retain prior descriptions/entry counts
while checking this already documented admission distinction. Actual Main proves
native physical focus and teardown separately; the scoped C1 reference does not
prove a matched physical Main keyboard-focus sequence.

### Owning preparation and completion

A generic bindingPrepared flag cannot certify another view's prepared product.
The actual RT1 RED first exposed duplicate grid preparation at Value/UI. Losing
Value's preparation fact at queued canonical completion was one cause; consuming
its private owning columns in an earlier authored round was another. The initial
boolean-only reuse shortcut then failed the existing actual E2 replay negative
(fresh E3 capture token3 versus0, followed by the failing callback's abort).
Those attempts remain preserved and are not acceptance evidence.

The final boundary carries an optional opaque owning product receipt through
Preparation, Guide Change/Pending and existing session publication. E3 raw
preparation returns its actual immutable Columns owner. Other producers default
to null; no receiver casts or dereferences the erased owner. One numeric
hasPreparedInput predicate checks the original prepared flag, nonstructural and
current target, exact private owner identity and full width/axis/morph/detail
recipe. Decoration delegates that predicate. A foreign, stale or unprepared
notice revokes private input ownership and requests real E3 preparation.

The direct input owner survives matching authored/canonical rounds; an already
installed identical owner's heights are reused. New input replaces it; failed
preparation, recipe mismatch, source invalidation, storage/provider retirement
and destruction revoke it. A queued old receipt retains numeric memory without
retaining a mesh/provider/session or reviving admission. Fresh input remains
withheld until its numeric owner is installed. Older pending structural, morph
or unprepared work stays dirty; this adds no scheduler or completion round.

Pending replaces the latest bool and receipt together, including false/null.
End uses its own actual new result. The local overlay schedules publication of
an already prepared product without marking its geometry dirty. Shared gain,
rasterization, paths and selection algorithms remain unchanged.

### Complexity and evidence

Down/End boundary work remains O(1); Value work scales with selected first-owner
aliases plus the required local product. Native two-value gain uses one pin,
two stored writes, three direct raw grid captures and three local slices/path
preparations, with no mesh copy, serialization, structural-index rebuild or Guide
bake. Original local slicing is three in RT0 and five in RT1 (two direct Values
plus its canonical local updates); its per-paint path building is a separate
count. Native reuse preserves exact original products and canonical stage deltas
without claiming C1 itself performs only three RT1 slices.

Strict final focused tests pass 157,243 assertions in four cases: both realtime
contexts, latest preparation/receipt replacement, warm-cache foreign completion
and the unchanged actual E2 replay boundary. The broader Envelope/surface/Guide
regression passes 579,696 assertions in 25 cases without skips or diagnostics,
with explicit original Envelope and Guide inputs. Actual Main gain passes five
reported QtTest checks and 48 captures at each DPR1/2, covering normal, minimum
and realtime normal windows, two held movements, stored float/display feedback,
source readiness, native focus, no-new-history and actual three-preparation cost.
Full E3 physical regression passes fourteen reported checks at DPR1; the
independent original surface regression passes 209,966 assertions in six cases.
Debug Qt/model/QuickTest and Release Qt build with stable inputs; native runtime
exclusion passes both profiles. LLVM18 reports zero new findings across six
production units (ten exact-HEAD-qualified old sites). Sixteen representative
final original-size images are accepted across both scales. Captures are untimed; compilation/lint overlap is not
performance evidence. SimpleBass's unchanged flat E3 pixels do not establish
curved-coordinate editing, morph latency or FPS parity.

The refactor changes existing ownership boundaries only: the numeric model owns
recipe/certificate policy, the Guide editor owns latest pending intent, the
session/publication layers forward the optional owner, and the overlay owns
publication dirtiness. No family enum, producer registry, adapter, domain-state
branch, copied algorithm or deletion target is introduced. Production changes
are small across thirteen paths; the larger existing PresetSession gains only
literal argument forwarding in its existing route. Detailed baseline/after sizes,
policy sites and final source review are recorded with the evidence. Cycle V2
production changes are outside this slice and remain untouched.


## Verified Volume Curve scalar gate

The real SimpleBass Volume/Red Curve inspector uses the existing shared
VertexPropertyEditing arithmetic and original marker synchronization. The clean
original reference passes 5,616 assertions across two actual public point
selections and 22 phases each. Non-marker cube 2 / vertex 16 retains both requested
values; sustain cube 1 / vertex 8 restores max sharpness after each accepted write.
The callback-end state is authoritative: a hardware watchpoint proves the latter
write is restored by EnvelopeMarkerEditing, not collision rejection. Both scoped
C1 sequences have no scalar inverse/new Undo and leave raw EditWatcher clean.
Evidence is under `e3-input-candidate/admitted-next/curve-input-integration`.

The first native test omitted the real companion EnvelopePointSelectionModel,
which normally adopts the E2 prepared publication in Main. Composing that actual
facade and ordinary settlement makes sustain restoration and retained non-marker
mesh/inspector/grid products match C1 exactly before the existing dirty-policy
assertion. No production synchronization fix is needed. The initial and corrected
fixture failures are retained in `native-first` and `native-companion`. Never
repair a cache or fabricate current/selected vertices to make this comparison.

The test now names only the established dirty-policy distinction: native accepted
scalar writes mark unsaved state, while C1's callback omits that marking. Original
false remains explicitly checked and recorded; native is required clean before
the first accepted write and dirty afterward. Sustain's restored net-zero state
retains the separately open policy in ui-bugs.md; no history is cleared or policy
changed. Full mesh/selection/frame, inspector, grid Float32/columns/strokes,
canonical stage, preparation/copy/Guide and history assertions remain strict.
The complete qualified native sequence passes 189,202 assertions in two cases,
with stable source/reference inputs and no diagnostics. The wider Envelope input
regression passes 721,272 assertions in eight cases without skips/diagnostics.
Actual Main normal/minimum non-marker and normal sustain contexts each complete
a real two-move held Curve gesture at DPR1/2: five reported Qt checks and 48 PNGs
per scale. Actual selected owner/vertex facts, stored floats, implicit restoration,
one lease, focus, values and no-new-history are checked. RT0 performs zero numeric/
local/canonical preparation while held and exactly one numeric/local preparation
on release. Six representative original-size captures are accepted; SimpleBass's
flat E3 pixels do not establish curved-coordinate editing or performance parity.

This slice changes three existing tests and documentation only; the real composed
application already uses the correct shared scalar/implicit owners. No production
callback, arithmetic, preparation, dirty/history policy or input core changes.
Original and native guarded builds, the complete reference sequences and actual
Main route are recorded in `curve-input-integration/verification.json`. The early
fixture failures remain preserved. This is inspector scalar input, not an accepted
coordinate drag or a new scalar Undo implementation. Continue admitted coordinate
input, other groups, Envelope topology and the migration's remaining criteria.

## Verified non-marker coordinate gate

The clean original SimpleBass Volume/Red non-marker sequence passes 2,070
assertions in one case and 15 phases. Actual cube 2 / vertex 16 moves Phase from
0.320537418 through 0.327159911 to 0.333782464 before record paint; real release
creates Transform Vertices and public Undo/Redo restores/reapplies the exact mesh.
Original VertexTransformUndo takes O(V) before/commit snapshots, while native
retains its existing sparse affected-coordinate inverse. No collision, link,
snap, marker, selection or preset mutation is used as setup repair.

The first strict native comparison passes 21,697 assertions before move1-return
finds the public grid still equal to baseline (45,849 of 63,104 values differ
from the new C1 grid). Mesh, frames and stored Phase already match. Direct native
raw/local preparation runs, but its coordinate edited notice carries only a
prepared bool. Numeric rejects the missing owner and clears private Columns; the
overlay likewise retires prepared admission. This is an owning handoff defect,
not approximate scalar math. Exact diff and source route are under
`coordinate-drag-candidate/native-first-diagnosis`.

The smallest design changes only the concrete E3 host callback and Session
forwarding: pin prepared ? actual m_rawProduct : null before the foreign call,
then pass it through the existing owning notice. Generic SurfacePointSelection/
SurfaceEditEffects and Wave/Spectrum APIs stay unchanged; numeric remains the
sole owner/target/recipe certificate. No eager public Numeric install, new
coordinator or second preparation path is introduced. PrivateRead test support
checks exact current raw grid at Return, retained completed public ownership,
and exact public UI products with no repeated raw/local work after normal settle.
The existing live-gesture modified flag is a separate named observation from
C1's durable dirty flag; no history policy or numeric expectation is changed.

The four-file package 398990c4… was applied and led to the release-detail
boundary below. Existing input cases retain their default public-grid behavior;
the final gate below completes the bounded coordinate sequence without weakening
numeric or history assertions.

### Resumed release-detail handoff design

The preserved candidate is now executed again against the current model binary:
39,487/39,488 assertions pass, failing only Up-return's exact grid size. Both
movement-return private grids and completed UI grids match all original Float32
bytes, with the same owning product installed and no repeated numeric/local work.
The original prepaint observation already passes 2,070 assertions in one case:
positive pending restore, increment 6 and 82×128 samples are present before record
paint, byte-identical to its ordinary Up-return product. The full reference stays
frozen. Evidence is `coordinate-drag-integration/native-owner-first` and
`curve-input-integration/original-coordinate-up-prepaint` below the admitted-next
artifact directory. This is a real source-detail handoff difference.

Authority is AsyncUIUpdateIntent's existing positive pending restore, read by
C1 AsyncUIUpdater::isDetailReduced. Add one named predicate on that shared owner
and delegate the C1 getter unchanged. SurfaceEditEffects exposes only that quiet
derived fact. SurfacePointSelection owns the exact same effects object used by
its drag/topology services; its existing checked raw wrapper reads the predicate
at invocation and passes it through InputPreparation to the concrete E3 raw
producer. Snapshot after validating/reacquiring the weak lifetime, before any
foreign raw callback; do not access the effects owner after it returns. Wave and
Spectrum input adapters ignore this additional fact. Direct topology preparation
passes false. Shared effects Source.raw and unrelated flat sources stay unchanged.
E3 scalar gain retains its own existing intent and passes that owner's predicate.
There is no early Source.detail callback, second coarse pass, new queue or copied
interaction/scheduling algorithm. Remove E3 input's read of the lagging host
intent; both toolkits retain the same release ordering and O(1) fact translation.

Numeric continues to reject coarse input as a full-detail certificate and retain
completed public paint. Observe the actual owning raw product at its producer
return through the existing test-only PrivateRead/ScopedValueSetter pattern,
calling the original exactly once and returning it unchanged. This allows strict
coarse return bytes even after normal recipe validation clears the private cache.
Do not widen certification, add a production getter or publish coarse paint eagerly.
Movement owner reuse, exact full UI products, replay/history, canonical counters,
retirement and unrelated-work bounds remain strict. Real-window editing and both
profiles are completion gates; no future GREEN is assumed.

Responsibility review: EnvelopeSurfaceAuthoring is the concrete E3 composition
(364 cpp / 114 header lines before this follow-up); SurfaceEditEffects owns captured
refresh/detail intent (292 cpp / 127 header); SurfacePointSelection owns original
selection/gesture orchestration (938 cpp / 184 header). The latter receives only
checked fact forwarding, with no new selection, topology or scheduling policy.
PresetSession remains a 1,582-line orchestration owner; this slice adds only the
previously reviewed literal prepared-owner forwarding. Its existing decomposition
wish in refactors.md remains applicable; do not add another domain workflow there.
No Cycle V2 production source is changed.

### Observed release canonical coalescing

The current original opt-in FX-post witness passes 2,090 assertions/one case.
Its two actual Up completions each carry Time/Env/FFT/FX delta `{0,1,1,1}`,
identical source context and byte-identical selected canonical Time/frequency
products, including full column metadata. It adds no update or dispatch and
leaves the first reference intact. Evidence:
`coordinate-drag-integration/original-canonical-first/canonical/`.

The native full-sequence diagnostic executes all 15 phases: 62,429/62,444
assertions pass, with all 15 failures at the original stage-count equality only.
Exact movement/release/full-settlement grid, mesh, selection, inspector, history
and Undo/Redo data pass. Native initial history registration acknowledges an
already applied sparse action; its existing effects intent merges the two
release/history reasons. Do not add a redundant canonical pass. Translate only
the measured duplicate vector after the recorded Up-UI boundary, retaining zero
Time work and literal earlier counts. Validate the original proof's exact pair,
source context, positive vector and original hook progression before using it;
keep direct native canonical byte/metadata comparisons at Up-UI and Redo-UI.
This is a scoped count observation correction, not a numeric tolerance or a
blanket per-release offset. The subsequent strict model/window gates remain open.

### Final bounded coordinate verification

The final strict native case passes 84,281 assertions in one case, including
all 15 original phases, exact coarse raw release, completed full grid/paint facts,
mesh/selection/inspector/history and sparse Undo/Redo. Direct native owning and
engine Time/frequency output matches the original canonical completion byte for
byte at Up-UI and Redo-UI. Each movement installs its exact raw owner once at
normal completion, without repeated raw/local preparation. One sparse inverse
is committed; no Vertex/mesh/document serialization copies or unrelated Guide
work are introduced. Private raw observation calls its original producer once
and returns the same owner; public completed paint remains retained until the
normal Source/Decoration publication. The strict full-detail certificate is
unchanged and rejects coarse release input.

Independent decoding reconstructs both original canonical identity hashes and
full Float32/metadata equality. The original ordinary 15-phase trace repeats the
first reference exactly under the existing typed ASLR-address qualification;
only the separate prepaint observation is added. The final count translation
uses its measured duplicate `{0,1,1,1}` vector after Up-UI only. Earlier counts,
Time's zero work and every numeric assertion remain literal. The earlier native
count-RED and its nonfatal full-sequence diagnostic remain preserved.

Actual Main QtTest events pass two held moves, release and public Undo/Redo at
normal/minimum sizes: four reported checks in each Debug DPR1/2 run, four in the
focused Release run. The full existing Envelope Release window suite passes
19 reported checks with no warning or skip. This is actual-window input and
shortcut coverage, not native OS XTest, latency or continuous-frame measurement.
Normal/minimum release and normal Debug Main/crop images are reviewed at their
original sizes; the renderer/material is unchanged. Debug model/app/QuickTest,
original C1 tests and Release app/QuickTest builds pass with stable inputs.

The qualified related model run passes 31 cases/3,280,476 assertions with no
skip, including the new exact case. It excludes one separately recorded reload
context assertion in Wave/Spectrum. The initial broader run and isolated case
fail there; a historical executable passes, with cause still open. Do not report
the entire unfiltered regression green. ui-bugs.md retains the storage/adopt
ordering hypothesis and next witness. Native app boundary checks pass in both
profiles. Debug's document-test boundary also passes; an accidentally selected,
unbuilt Release document-test binary produces an input error retained separately.
Five production LLVM18 units have two unchanged HEAD findings and zero new ones.

Production review is 29 insertions/16 deletions across nine paths. There are no
new domain branches, loops, queues, numeric algorithms or resource owners.
E3 host is 363 cpp/114 header, selection 943 cpp/184 header, Session 1,582 cpp.
Only literal owning/fact forwarding enters the large orchestrators; their existing
responsibility/extraction notes above remain. Hot-loop and whitespace checks are
clean. Test-only original and native observers preserve source/product contracts.
Evidence: `admitted-next/coordinate-drag-integration/verification.json` below
`build/qt-envelope-surface-integrated/e3-input-candidate`.

The separately observed Wave/Spectrum reload assertion is now closed by checking
fresh context at the first existing selection press; passive inspector context
is legitimately nullable. No shipping preparation is added. The full related
selection passes 32 cases/3,280,774 assertions with no exclusions or skips; see
`build/qt-surface-reload-context-integration/verification.json`. Continue remaining
admitted Envelope routes/topology, compact-state and text work from the migration
TDD. The full frontend stays open.

## Implemented Volume sustain-coordinate route

The real SimpleBass Volume/Red sustain-point route, cube1/vertex8, passes hover,
one down, two one-pixel upward moves, release and public Undo/Redo. The two moves
change stored Phase before paint. Original C1 markers remain loop[]/sustain[1]
through all15 phases; public E2 current vertex/cube remain null while the shared
Volume selection contains vertex8. The shared implicit-direction helper reports
sustain synchronization from that selection. No E2 pointer repair is added.

C1 EnvelopeInter3D delegates mesh ownership to E2 but keeps Volume as its logical
selection group. Its pointer extraDrag/extraUp hooks are empty and normalized
limits remain[0,1]. E2 alone adds its own marker constraints/repair. Scalar
completion and E2 pointer repair are separate entry paths; do not graft either
onto this E3 gesture. Existing shared 3D selection, collision, linked frames,
sparse inverse and owning completion remain authoritative.

One original observer is parameterized for the target, preserving the old Volume
body by exact default projection. Both original runs pass: non-marker2090 and
sustain2181 assertions. Independent analysis matches the ordinary15-phase trace
to its first reference under the existing typed-address qualification. Sustain
has its own two canonical completions: positive{0,1,1,1} stage vectors, identical
source context and full Time/frequency bytes plus metadata. Literal sealed copies
of this successful input and canonical witness supply the native gate; the
non-marker completion proof is never borrowed for the marker route.

The native test reuses its complete coordinate sequence. Non-marker passes84281
assertions; sustain passes84683, including all15 phases, exact raw/coarse/completed
grids, marker membership, E2 public facts, stored mesh/selection/inspector/history,
canonical numeric bytes and sparse Undo/Redo. Only the route's own observed
identical release vector qualifies coalesced work after Up-UI. Earlier counts,
Time's zero work, numeric equality and zero mesh/document-serialization copies
remain strict. A first artifact's incorrect Mesh/library fixture calls were fixed
in a separate preserved test-only correction before compilation; no production
API or behavior was added to satisfy the test.

The existing Main gesture helper now accepts a target choice instead of copying
its body. Default projection reconstructs the old QML exactly. Sustain normal and
minimum pass four reported checks at each DPR1/2 with one held press, two actual
moves, up and public Undo/Redo; public E2 context/marker indices remain stable.
Actual window mesh and work-count guards remain intact. Marker-set equality is
proved by the strict native gate, since the existing window mesh export has no
marker-set fields. Actual-size normal/minimum crops retain the original material
and authored points; the renderer is unchanged. These are Qt window events, not
native OS XTest, physical latency or continuous-frame/flicker measurements.

Guarded Debug model/app/rendering/QuickTest and Release Qt/original-Cycle/QuickTest
builds pass. The complete Release Envelope window suite passes21 reported checks,
without warning or skip, including both coordinate routes. Both native app
presentation exclusions pass. This slice adds test coverage and extends the
admitted documented route; no shipping code change is needed. Refactor, style
and whitespace checks are complete. Evidence and preserved rejected launch/setup
attempts: `build/qt-envelope-sustain-coordinate-integration/verification.json`.

Continue normal Pitch/Red authoring. C1 E3 retains logical Volume selection while
actual storage follows E2 Pitch; the shared selection path must preserve both
facts. Do not merely remove the Volume-only guards or relabel Pitch storage as
Volume. Scratch/WavePitch and structural Envelope topology remain separate gates;
preview is display-only. The full frontend is still incomplete.

## Implemented Pitch 3D authoring

Normal SimpleBass Pitch/Red now delivers the original hover, down, two stored
Phase moves, release and public Undo/Redo. Actual Pitch storage remains distinct
from C1 E3's fixed logical Volume selection. The real Pitch button establishes
the group without enabling Pitch props: E2 remains inactive/unselected/current
null while E3 remains active and Volume holds actual Pitch vertex8. Cube1 owns
the two moves, .5→.506622493267059→.513244986534119; markers remain loop[] and
sustain[2]. No E2 pointer repair, forced preparation or enable toggle is added.

The original probe passes1940 assertions and both Volume repeats pass2090/2181.
Independent full-capsule/canonical comparison preserves both old protocols under
the existing typed-address qualification. Pitch has its own positive identical
{0,1,1,1} canonical pair, source context and decoded Time/frequency Float32 bytes
plus metadata. Its literal sealed input/canonical copies supply the native gate;
no Volume count offset or numeric tolerance is borrowed.

MeshSurfaceOverlay supplies its existing resolved selectedGroup fact. The point
selection and frame owners now pass that fact for their8/3 selected-list accesses.
SelectionGesture adds one defaulted logical owner and uses it for6 list accesses;
actual group still certifies current(binding) and boxTarget. An idle logical-owner
change uses the existing box/view reset; adoption/retirement and the borrowed-frame
callback fence include the logical owner. Storage views, checked targets,
VertexScalarContext, movement/collision/projection math and coordinators remain
unchanged. One concrete host predicate admits Volume/Pitch only. Scratch,
WavePitch/preview and structural Envelope topology remain separately guarded.

The initial native regression fails at the old Pitch admission (76/77 assertions).
After fact plumbing, the strict full15-phase case passes81837: exact raw/coarse/
completed grids, mesh/selection/inspector/markers, canonical bytes and sparse
replay. A real two-update marquee lifetime case independently protects actual
storage retirement versus logical-list ownership. Actual Main normal/minimum
held movement/replay passes four reported checks at each DPR1/2. Existing middle
capture retirement adds real Pitch→Volume rows; all seven checks pass at each
scale, preserving old cancel/primary/nested rows and rejecting late old input.
These are QtTest window events, not physical latency or continuous-frame claims.

### Destructive replacement cleanup

Review found a reachable chooser gap before commit: replacement cleared Pitch's
own list, then deleted vertices still borrowed by the logical Volume list. The
focused public preview/cancel→Copy/Paste regression reproduces it at its first
pointer-only postreturn assertion (57/58). No explicit stale-data read precedes
that check. Pitch layer removal is hidden/rejected (Scratch-only membership),
so it was excluded from this bounded fix.

C1's exact per-list pointer-membership filter is extracted beside
Mesh2DSelection::retireFrames and used by both C1 and native E3. The original
Interactor filter is deleted. E3 prunes only its resolved logical list at explicit
detach, before the actual-overlay target guard, so stale display bindings do not
hide live borrowed aliases. A library target check rejects obsolete generation/
slot packets while allowing live noncurrent history. The chooser Before delegates
to EnvelopeSurfaceAuthoring for actual durable outgoing mesh, same-incoming and
lifetime/current-target fences, before existing borrow retirement. PresetSession
contains only that literal collaborator call.

The completed regression passes110 assertions: preview/cancel and same-incoming
preserve selection, actual replacement removes old aliases before return, fresh
input binds the new mesh, and a real Volume selection survives unrelated Pitch
Paste. It never assigns selected vectors or retains deleted storage. Cleanup is
O(retired vertices + the affected logical selection/local render product), once
at destruction; no all-group scan, ordinary-retire clear, movement copies or
new preparation/history policy is introduced.

### Final verification and responsibility review

The final related native selection passes40 cases/3447661 assertions without
skip; an earlier optional WavePitch display skip is preserved and was separately
resolved using the existing reference (2993 assertions). Shared/default selection
passes371 assertions/three cases; actual original Envelope membership and surface
erase/replay pass176925/four. Final Debug model/library/C1/app/QuickTest and
Release Qt/original-Cycle/QuickTest builds have stable inputs. The final full
Release Envelope window suite passes25 checks without warning/skip, including
both Volume routes, Pitch and held-group retirement. Both native app exclusions
pass. Seven final LLVM18 units have zero new findings; nine existing Interactor
advisories are reproduced exactly on pinned HEAD, without suppression.

Production is13 paths (89+/37−). Selection remains947cpp/185h, orchestrating
capture, context and completion through MeshSurfaceOverlay, storage views,
SurfaceSelectionFrames, VertexCoordinateEdits and SurfaceEditEffects. This slice
adds only fact plumbing, deleting17 conflated list-access sites. The one fallback
belongs to SelectionGesture::Surface; the overlay owns explicit source facts,
and MeshLibrary owns actual target currentness. PresetSession1583 gains only a
replacement delegate; lifecycle eligibility stays in the394-line E3 collaborator.
C1 Interactor1663 loses its duplicate filter and adds no policy. These existing
large owners retain their prior decomposition wishes; no new domain workflow is
placed in them. Refactor/style/size/hot-loop and whitespace checks are complete.
No V2 production source is changed.

Evidence: `build/qt-envelope-pitch-coordinate-integration/verification.json`,
including both REDs, exact references, immutable candidate/correction packets,
current final receipts and actual-size normal/minimum acceptance. Continue
Waveshaper text and the normal Scratch original gate. Before admitting Scratch
3D, audit its reachable layer-removal path for the same explicit pre-detach
contract. Structural Envelope topology and remaining frontend criteria stay open.

## Implemented normal Scratch coordinate input and layer retirement

The actual original SimpleBass Scratch/Red route passes its own public-input
probe. E3 source 9, E2 source 11 and the visible Scratch selector remain distinct.
E3 is interactive while properties/E2 are inactive. Storage is Scratch, while
selected pointers belong to logical Volume. The owned sustain point is cube 1 /
vertex 8 at (3,3). Two downward movements change stored Phase from 0.9990000129 to
0.9923775196 and0.9857549667 before record paint. E2 current remains null, so marker
membership does not invent its separate synchronization hook. Public release,
Undo and Redo restore exact mesh content. Both original canonical completions
have identical source context, Time/frequency bytes and stage vector [0,1,1,1].
The earlier upward target lacked headroom and remains a rejected probe.

Native input adds Scratch to the existing E3 group fact. Shared selection,
coordinate editing, sparse inverse history, local/raw preparation and owning
publication remain authoritative. The strict five-case coordinate/lifetime gate
passes 330,128 assertions, including the existing Volume, sustain and Pitch routes.
The final related suite passes 42 cases / 3,526,958 assertions without skips. All 15
phases, raw/coarse products, canonical bytes, marker/context/history and measured
work remain strict; no approximate numeric comparison or count offset is added.

The initial native release incorrectly routed a Scratch storage target through
SourceScratch dependency work, adding a Time stage. Original SourceEnvelope3D
instead reaches EnvelopeDelegate directly, then Envelope/FFT/FX at the enabled
view stage. E3 now supplies that explicit completion route through its existing
source and inspector preparation facts. Time Global and Spectrum Target callers
remain unchanged. Qt translates it to the shared Request origin; same-target
mixed requests retain both origins and one consolidated downstream chain.
GraphicRefreshPlan owns the original PostEnvelopes gate for C1 graph edges and
shared planning/execution. No oscillator shortcut, opaque-product origin guess,
second coordinator or copied preparation algorithm is introduced.

The shared routing suite passes 14 ordinary cases; its older optional original
frame case then passes 1,982 assertions against the saved width 493 reference.
The new case covers pure delegate, default dependency and both mixed orders with
two Scratch changes, exact Time/frequency bytes and stage/query/copy/Guide counts.
Original Scratch and membership regressions pass 2,484 assertions in three cases.
The complete original Scratch ordinary/canonical capsules remain byte-equivalent
under the established typed address relabel after the shared predicate extraction.
Earlier Volume/Pitch original repeats also match their complete frozen capsules.

Scratch remove/reset-last destroys storage before normal membership notifications.
EnvelopeEditorState therefore owns a default-empty removal-only pre-delete hook,
with captured durable identity and checks before and after the quiet callback.
The native model supplies one literal E3 delegate. Replacement/removal reuse one
checked destruction operation and the existing per-list pointer filter. Only
borrowed pointers to the outgoing mesh are pruned; add/select/preview/cancel and
unrelated live Volume selections are preserved. Actual erase and reset reproduce
RED at the first pointer-only postreturn fence, then pass after the fix. The
completed test also proves fresh successor input, empty reset-last geometry and
rejected stale targets without selection/context/work changes. Original C1's
empty-hook body, removal policy, dirty/no-Undo and successor preparation remain.

Cleanup is O(outgoing vertices + the affected logical selection/local frames),
once at destruction. Origin facts preserve O(queued targets) coalescing. Movement
adds no mesh/document snapshots, serialization, global scans or extra preparation.
Twelve production paths remain cohesive, largest cpp 693/header 259. The session
orchestrator does not grow. Refactor/style/hot-loop/size and whitespace review are
complete; no V2 production code is changed. Seven current LLVM checks have no new
findings; five old sites reproduce against exact 8f24358a without suppression.

Actual normal/minimum held movement/replay windows pass four reported checks at
each DPR. Original-size captures retain authored points/rails, original material
and inspector focus. Both application profiles and native presentation exclusions
pass; the complete Release Envelope window result is recorded in the final
verification manifest. Evidence:
`build/qt-envelope-scratch-coordinate-integration/verification.json`.

This completes the normal Scratch coordinate route and safe public layer removal.
WavePitch/preview remain display-only. Structural Envelope topology, other marker
routes, compact states and remaining frontend criteria stay open. Continue with
the original Volume/Red non-marker public Erase gate before enabling topology.

## Implemented Volume surface Erase and replay

SimpleBass Volume/Red cube2 / vertex16 accepts actual hover, click/release and
focused public Delete. The original probe records 32 vertices / four cubes
becoming 24 / three at command return. Public Undo restores exact membership and
six-coordinate values; Redo removes them again. Two responsive actions retain
Line deletion history. Loops stay empty and sustain stays cube1. The 23 phases
and 17 structural phases retain zero measured vertex/owner/deep-mesh/JSON/XML
copies and Guide preparation. Each completed command adds only Envelope/FFT/FX,
with no Time stage; all owning canonical products are recorded independently.

Qt supplies one Volume-only Erase fact and forwards physical Delete through the
existing key handler. Inspector/Edit commands reuse the registered weak E3 source.
SurfaceTopology/MeshPointMembership retain the mature sparse removal, inverse and
role algorithms. Create stays closed. E3 self mutation preserves its binding,
retires checked borrows and rebuilds its structural index once after storage.
External topology still revokes that binding. The matching E2 companion retires
its old borrow regardless of readiness, retaining its cache/target/collider until
actual detach. Different/absent bindings are no-ops and active E2 input rejects the
external write. EnvelopeSelectionState now owns that boundary and E2's existing
local preparation; the duplicated EnvelopeTopology block is deleted. Session
supplies three literal lifetime-checked delegates. Base E3 validation/locating is
preserved without importing E2 marker pruning, evaluation or late-loop policy.

The strict product gate exposed an original C1 defect: Undo restored cube2 and
all eight intercepts but its old retirement mask omitted the restored rail.
A direct original regression first fails only restored-cube admission while all
three raw borrow arrays are empty. One private constant-time Interactor predicate
now shares mask lifetime between record replacement and admission. Auxiliary
preparation must finish; old nonempty raw geometry keeps its protection. Prepared
empty intercepts/curves/color points need no mask despite unchanged identity.
The original Volume sequence and three mature held-snapshot/surface Erase controls
pass 178,692 assertions. The old reference is immutable; the corrected capture is
separate. Its exact changes are restored baseline smoothing/rail commands and
admission, plus typed addresses and two explicitly recorded console-timer opacity
observations. Mesh, markers, raw/grid, history, canonical bytes and work match.

The full native sequence passes 114,146 assertions, covering exact restored paint,
sparse inverse storage, canonical bytes, marker/context/readout/history and work,
quiet old commands and fresh successor selection. Native Undo returns clean at
its loaded history origin, preserving the already accepted SessionHistory policy;
C1's untracked Erase dirty latch remains explicit in its reference. All 56 unique
related cases pass across the main run and five resolved frozen-reference cases.
No saved reference is regenerated to remove a skip. Actual normal/minimum windows
pass physical Delete and public keyboard Undo/Redo at DPR1/2, four checks and 20
captures each. The full Release Envelope suite passes 29 checks without skips.
Debug/Release applications build and native presentation exclusions pass.

Production is 15 paths, adding boundary facts and removing duplicate lifetime
choices. Existing large owners remain orchestration: Session1594 only wires three
collaborators; shared selection948 adds Erase-only admission. E3 host481 owns
concrete binding/storage lifecycle; state551 owns companion retirement. E2
facade190 loses its local block. Interactor1669 replaces two checks with one
private predicate. No scalar math or preparation loop is added. Refactor, style,
hot-loop, size and whitespace review are complete. Eight Qt LLVM18 units are clean;
the shared Interactor unit has nine existing advisories reproduced exactly against
pinned dcea2485, with no new findings or suppressions. No V2 production code changes.

Evidence: `build/qt-envelope-volume-erase-integration/verification.json`.
The minimum-window bottom utility row already has partial clipping before Erase;
compact-state closure remains open. Pitch/Scratch structural admission needs its
own source-inferred storage/logical target gate. Continue original Volume Create
before opening that capability; its own raw snapshot, actual no-opposite/is3D
facts, real insertion, two held moves and public replay must be observed first.
Connect/Extrude, implicit marker routes and remaining frontend criteria stay open.

## Implemented Volume surface Create and original continuation

The actual SimpleBass Volume/Red right press at (256,96) inserts cube4 and eight
corners at Phase0.384106 and Amp0.5. Source9 uses its own empty sampler, zero
outer/helper intercepts and construction is3D=false because E3 has no opposite
view. Actual public release, two Undo transactions and two Redo transactions
restore exact baseline/released membership and all six coordinates.

The original retains old cube2 / vertex16 as current after insertion. Adoption
sets the new current and clears DidMeshChange; outer mouseDown then refreshes
without rebuilding the old pair list and locates against those retained pairs.
Both held updates move the old rail, while the created cube stays fixed. This
source-defined continuation is preserved without a select-new repair. The probe's
`workingCreateGestureObserved=false` remains explicit for missing new-cube movement;
accepted insertion and old-rail movement are separately proven, not called a no-op.
Existing SurfacePointSelection/MeshPointDrag already express that continuation.

The adapter adds nine production paths, 68 insertions/11 deletions. Candidate
carries a default-true construction flag, replacing captureCreation's hardcoded
value while preserving all existing Waveform/Spectrum clients and physical3D drag.
One per-adopt Volume membership fact now supplies both Create and Erase admission;
Pitch/Scratch remain closed. The shared source quietly reads its actual immutable
rasterizer snapshot under existing exclusions. The numeric owner supplies a thin
QPointer callback certifying its prepared columns/target; E3 fences captured binding
and lifetime before/after the callback and supplies literal own count/is3D facts.
The atomic snapshot read copies no arrays and performs no preparation. No E2
sampler, synthetic empty view, mesh cache, epoch framework or paint-product borrow
is introduced. Mature construction, insertion, collision, normalization, sparse
inverse, source roles and initial Erase lifetime collaborators remain unchanged.

The own original Up observer records exactly two [0,1,1,1] completions. Independently
decoded Time397,592 and frequency140,314 Float32 samples plus metadata and complete
Volume/Red/RT0/PostFX/493/full-detail context are equal. Only that demonstrated
release folds into the existing native canonical request. Old Volume/Scratch
ordinary/canonical producers compare exactly after typed address relabel, passing
3,709 assertions; the first/new Create capsules differ only in a recorded console
fade value. Original observer runs pass3,953 and3,968 assertions respectively.

The complete native case passes140,106 assertions. It checks exact storage at
all operations; raw/private products, canonical bytes and stage counts; six full
successor UI products; current/frames/marker/readout/history; sparse inverse and
quiet copies/Guide/scalar work. Press explicitly publishes synchronously prepared
local paints. Session replay retains its old immutable paint cohort until source
publication, while its private raw is prepared; C1's intermediate mutable-borrow
mask is not that owning cohort. Successor paints compare exactly after settlement.
Earlier wrong observation assertions remain in the evidence, not product patches.

Release produces two actual full E3 products in this route, within the measured
original two-Update bound. Their complete grids/context and literal copied-sample
sum are checked. The first authored round follows raw End; deferred input flush
then emits the restore/canonical notice and queues the second authored round.
No full direct-input certificate survives that notice, so the existing source
prepares again. Canonical DSP still coalesces to one exact chain. Tests allow fewer
full preparations within the original bound, rather than require redundant work
or invent a generic count offset/certified cache.

All64 unique semantic cases pass:56 related Envelope/selection, seven shared
Create/lifetime and the focused native case. Physical normal/minimum right-held
input and both keyboard replay transactions pass four checks at each DPR, with
matched captures. Full Release Envelope passes31 checks. Pixel review verifies
hover/UndoCreate and Down/RedoCreate equality at all four size/scale contexts;
cleared selection explains the narrow moved-rail replay difference. Titles and
inspector/FX captions remain readable; the minimum utility-row clipping predates
this slice. Debug/Release applications, current original tests and both native
presentation exclusions build/pass. Four current LLVM18 units are clean.

Refactor/style/size/hot-loop/whitespace review is complete. Largest cpp949 is the
existing shared selection owner, growing one line; E3 host505 and numeric315
remain concrete orchestration around stable shared cores. No algorithms are
copied and no V2 production code changes. Evidence:
`build/qt-envelope-volume-create-integration/verification.json`.

Alternate E3 structural targets remain separate: source review shows ordinary
Pitch/Scratch Delete rejects the logical-Volume membership target before planning;
no runtime no-op capsule is claimed. The C1 owning-target adapter now receives
E2's actual storage group while retaining E3's own lifetime/epoch and logical
Volume selection. Its prewrite guard prevents discovering a mismatch after a cut.
The existing coordinate fixture gains only admission assertions; it does not prove
structural behavior. Keep native membership Volume-only until the prepared public
Pitch/Scratch Create→Undo/Redo→created-point Erase→Undo/Redo witnesses establish
positive outcomes. Each uses one actual fixture and fixed Create point, without
retrying geometry or creating a synthetic mesh.

Native planning and mutation preparation currently read selection from the
storage target group. They must consume the source's separate logical selection
fact and retain the existing before-hook's displayed-versus-hidden distinction;
an admitted old history target must not clear the current source's Volume list.
Reuse the shared removal planner/inverse and current retirement/preparation roles.
Design and prepared witness are in
`build/qt-envelope-alternate-structure-witness/gate-and-selection-design.md` and
its neighboring README. No native gate is opened by those source-only notes.
Continue
the finite minimum Unison Single/value-legibility evidence pass and remaining
compact/text/authoring criteria. Connect/Extrude's observed no-op routes and general
sample/plugin exclusions retain their existing qualifications; the frontend goal
remains in progress.

## Alternate structural source gate

The independent public SimpleBass/Red Pitch and Scratch Create-click, Undo/Redo,
selected created-point Erase and Undo/Redo witnesses pass 4,391 and 3,386 assertions.
Inputs and SDK remain stable; both runs finish without diagnostics. E3 retains
logical Volume selection while its durable target follows actual E2 storage.
The complete capsules are under
build/qt-envelope-alternate-structure-witness/checkpoint-run-pitch/ and
checkpoint-run-scratch/; receipts are
build/envelope-pitch-structure-original/receipt.json and
build/envelope-scratch-structure-original/receipt.json. The earlier four-case
capture timed out and is not passing evidence.

Native structural gates are still Volume-only. The reviewed, unapplied next
translation carries the literal logical selection group and the current source's
accepted/clearSelection preparation outcome, preserving unrelated Volume
selection when replaying a hidden old Pitch/Scratch target. Original positive
witnesses satisfy the source gate, not native acceptance or held creation proof.
Marked cuts and marked Erase require their affected-entry ownership inverse.

The minimum utility-row clipping is inherited: actual supported C1 captures
already give Mesh/Options9px; the native smaller minimum yields 7px using the same
unchanged shared band recipe. No Qt-specific placement fix is established.
See build/qt-compact-utility-row-audit/review.md and proof.json. Keep this compact
usability limitation explicit; a later responsive change must update the shared
layout owner and account for the budget taken from other panels.
