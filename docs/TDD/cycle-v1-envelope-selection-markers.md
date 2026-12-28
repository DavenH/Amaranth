# Envelope authored selection and Loop/Sustain

Status: verified for authored selection, scalar inspector focus and Loop/Sustain.
The bounded shared/native/Qt slice is complete; full Envelope authoring and the
overall frontend replacement remain in progress.

## Session composition before another authored child

Baseline PresetSession is 1,215 cpp / 232 header lines. It owns composition and
command routing, target/load retirement, history, subscriptions, mutation batching
and projection delivery. Extract only the complete publication responsibility
into concrete PresetSessionPublication; this is not an event framework or a
partial-class helpers file. The authoritative implementation is the current
PresetSession subscription/Mutation/Delivery/flush machinery. Reuse its exact
delivery order, nested suppression and callback-destruction semantics. The boundary
accepts flags, owning SourceLayerRefresh facts and listener lifetime; it never
consults engine, history, resource or authoring policy.

The publication owner keeps subscription slots, shared detached delivery state,
mutation depth, loading suppression, queued typed refreshes, latest error text
and immediate Guide input retirement notifications. Original drain exchanges
flags/refreshes, snapshots weak listeners and reads current error at drain time;
each observer receives flags, ordered refreshes, then error. Reentrant work drains
in a later batch. Check owner retirement after every callout. Guide input
retirement remains immediate and does not change delivering suppression.
Beginning a load clears only typed refreshes and suppresses delivery; ending a
load does not itself flush. No coalescing of individual refreshes is added.

Keep the private Impl identity token separately as the checked domain-callback
target; it contains only Impl*, without delivery state. Destructor nulls that
identity and retires publication before engine observers/history detach. Declare
publication before history/services. History scope factory captures only detached
publication state, deleting the current raw-this scope callback. The publisher
owns no Impl, engine, DSP, Qt object or semantic command callback.

Deletion targets: parent Mutation/Delivery classes, subscribe/flush algorithms,
listener/pending/error/loading/depth fields, listener teardown loop and immediate
retirement observer loop. Domain preparation, dirty state and command admission
stay in their existing owners; parent changed() translates only waveform intent.
Expected remaining parent ~1,080 lines and publisher ~180–220cpp/70–90h. This
reduces actual responsibilities; it does not complete the parent's broader
composition work. Envelope authoring belongs in its own cohesive child.

Complexity stays O(1) for queueing flags and amortized refresh append,
O(subscribers × (refreshes + 1)) for each original drain batch, with no engine/model/sample
copies or serialization. Verify existing engine/session, complete parameter
history/reentrancy/destruction and Guide chooser lifetime sequences, plus native
audio and no-legacy link boundaries. Add focused observable sequence coverage only
for an uncovered delivery contract; do not test trivial publisher getters.

The extraction is implemented: parent 1,215→1,101cpp / 233h;
PresetSessionPublication 181cpp / 53h. Subscriptions, loading/mutation suppression,
drain order, error storage and immediate input notifications each have one decision
site in the publisher. Parent identity remains only a checked domain callback
target; no parent drain/subscriber/queue/depth/error implementation remains.
History scopes still use make_shared's single allocation and retain only detached
state. The remaining parent owns composition, domain command routing and external
lifecycle; further Envelope growth is limited to narrow child delegation.

Ubuntu Standalone Debug builds CycleQt and native document/model/Qt suites with
parallel6. Existing session/history/lifetime/audio checks pass 37 cases / 12,776
assertions. Membership, Guide level, authored binding and Envelope control routing
pass 21 / 25,046. Document boundary plus the focused batched delivery sequence pass
4 / 61; the sequence covers ordered refreshes, error-at-drain, reentrant next-batch
delivery, unsubscribe and late subscription. Actual-device Main/keyboard/preset
Qt verification passes all 3 phases with no skips, and both no-legacy link checks
pass. Logs contain no JUCE assertions/leaks or Qt runtime errors. Diff/style/hot-loop
review and architecture audit pass; clang-tidy is unavailable. Evidence:
`build/qt-session-publication-integrated/manifest.json`. This is supporting
composition work; Envelope authoring and full frontend parity remain incomplete.

## Visible completion and limits

Show the original authored intercept/free-point overlay and real hover/current,
click and Shift selection on the existing Envelope canvas. Connect the original
Loop and Sustain buttons to that selected vertex, including applicability and
highlight. Preserve original marker-colored curve regions and save/load output.
Do not introduce drag/create, handles, Pencil, sample import, or an Envelope
chooser prerequisite. Reject unsupported gestures before a partial write; a
selection accepted on down remains selection when later motion is unsupported.
Volume/Pitch/Scratch are typed EnvelopeMesh owners. WavePitch is an ordinary FX
mesh and only exists when a current sample exists; it must not acquire fictitious
Loop/Sustain commands or an EnvelopeMesh cast. Keep its current availability gate.

## Existing authorities

- Interactor2D::locateClosestElement and Mesh2DSelection::locate own hidden-mesh
  nearest intercept/free choice, corner lookup, raw changed-index facts and
  optional admitted storage checks. Preserve cached hit BEFORE click and the
  trailing locate AFTER original down/selection work; no fresh-hit-first shortcut.
- PointListInteraction::selectorAction, selection and applySelection already own
  button mapping, Shift toggle and point eligibility. Default Shift-left toggles;
  with SelectWithRight enabled, Shift-left is a box request, not a point toggle.
  Preserve cached box/corner precedence and reject unsupported box/handle intents.
- Mesh2DSelection::prepareSelectedFrames owns closest-owner/envelope linked
  expansion and ordered aliases. Envelope's isEnvelope=true cannot become Time's
  false flag; preserve raw owner morph and actual Link settings. Use the existing
  logical-selection/inspector publication boundary rather than a second picker.
- EnvelopeGraphicSource owns dimensions, binding, guide admission and prepared
  snapshots. Existing PointOverlayPresentation owns numeric point gathering,
  marker sizes/colors/pass order and moving-selection precedence; Qt only paints.
- EnvelopeInter2D::toggleEnvelopePoint, removeCurrentEnvLine,
  synchronizeEnvPoints and the marker part of doExtraMouseUp remain unextracted
  command/selection policy. EnvRasterizer delegates effective index evaluation to
  Rasterization::EnvelopeMarkerPolicy; do not reproduce its sustain fallback or
  minimum loop spacing in a native service or QML.

## Axes, morph and presentation

Envelope uses Phase/Amp with hidden Red/Blue; ignoresTime=true, scratchesTime=false.
Reuse shared interactionMorph and the original current/target semantics, not a
manual smoothing reset. EnvelopeGraphicSource's graphical preparation explicitly
updates morph to target, resets Time and disables one-sample-per-cycle mode.
Keep those different owner/prepared roles separate. Capture vertex/cube indices
only alongside required local geometry publication, then check identities O(1).

The original viewport is EnvelopeCurvePresentation::viewport: padding 3/3/2,
initial xMaximum=sqrt2, right anchoring disabled. Pointer projection stays in
normalized Phase/Amp with existing rounded local coordinates. Duration is an axis
label multiplier, not a new hit coordinate. Logarithmic mode supplies the existing
horizontal grid; never apply a second logarithm or inverse mapping to point Y.
Prepared intercept/sample Y, free-vertex Y and bipolar curve styling retain their
existing provider/presentation conventions. Keep duration/grid/background and
loop/sustain curve-color recipes unchanged.

Real hover feedback also needs EnvelopeInter2D::showCoordinates extraction into
a source-specific EnvelopePointerInteraction recipe. Reuse the existing sampler's
isSampleableAt/sampleAt, NumberUtils pitch conversions and Util dB formatter;
Qt must not sample its display polyline. Preserve original release-region text
and Volume/Pitch/Scratch/WavePitch readouts. The original console tempo length
is beats*effectiveScale, while duration axis labels use beats/effectiveScale;
non-tempo console uses voice length directly. Do not unify these distinct mature
formulas while porting. Pass owned duration/key/sample-rate facts, not GUI panels.

EnvelopeControlsPresentation already reserves loopSelector (51px expanded) and
its outline, but native EnvelopeControlsItem/QML paints no buttons there. Add
Loop/Sustain action specs (atlas 4,3 / 5,3) and icon rectangles derived from the
existing CalloutPresentation expanded icon geometry. Reuse IconButtonItem and
the current focus/captured-target button transport. Original hints and highlit
states come from shared facts. Do not invent a new control cluster or marker art.

## Required shared extraction

Introduce lib/Inter/EnvelopeMarkerEditing.{h,cpp}, used by C1 and native, with a
small quiet API (final signatures follow the independent original trace):

    enum class Marker { Loop, Sustain };
    Toggle toggleMembership(EnvelopeMesh*, intercepts, selected, Marker, drawWave);
    Sync synchronize(intercepts, effectiveIndices, bool fromLoop);
    Selection inspectAndRepairSelection(EnvelopeMesh&, intercepts, selected,
                                        effectiveIndices, minimumSpacing);

Toggle separates rejection, button highlight, actual membership change and legacy
refresh intent. Sync reports actual scalar writes separately from legacy changed
intent. Selection returns loopApplicable/loopSelected/sustainSelected and optional
reevaluation/repaint intent after the original implicit repair. These are quiet
synchronous no-undo operations: no inverse packet, callback or snapshot is needed.
No rasterizer, GUI Button, history or sample owner belongs in this core.
The nullable mesh input preserves the original single-selection check before
the missing typed-mesh rejection, with that admission decision in one core.

Each host delegates membership toggle, invokes its existing evaluator exactly
once, reads the effective indices, then delegates synchronize(...,true). The
shared core never evaluates marker policy or adds a second O(intercepts) pass.
The two obvious phase delegations may remain at both hosts; no domain decision
is copied. Release preserves RT-off calcIntercepts/evaluate and only reevaluates
after repair when requested. Repair returns the original forced loopIdx=-1
highlight even if its erase removed nothing. Reuse synchronize from the existing
implicit-drag caller without porting drag. Actual-write reporting does not silently
change the original dirty/refresh policy; characterize any discrepancy first.

Preserve these non-obvious original facts exactly before considering corrections:
toggle requires exactly one logical selected vertex; its cube search scans all
intercepts but examines only the vertex's FIRST owner (the inner unconditional
break is real), retaining the last matching intercept. It removes existing
markers only on cubes present in the current prepared intercepts, preserving
other morph slices, then toggles the chosen marker. BOTH Loop and Sustain button
paths call synchronizeEnvPoints(...,true): copy loop Amp to sustain and set actual
Vertex::setMaxSharpness on unguided component cubes, in original eight-corner
order. The no-loop sustain branch tests guideCurveAt(Time), not component guide.
The passed vertex and numLoopPoints local do not affect that synchronization.
Retain the legacy semantic changed flag separately from actual scalar writes;
do not silently fix an original untracked Curve write before evidence/decision.

Selection release is also policy: RT-off calls calcIntercepts then evaluates
indices; RT-on consumes existing indices. One selected vertex is matched by
isOwnedBy over intercept order; Loop applicability uses loopMinSizeIcpts (actual
constant 1, despite an older hint saying "2 behind sustain"). It can erase a loop
too close to sustain and reevaluate without entering a marker button command.
Extract this state/repair recipe once; do not approximate it with selected X.

## Native ownership, phases and deletion targets

Add one EnvelopePointSelection domain owner composed by Session, not branches in
TimePointEditor. It holds checked layer/effective mesh identity, prepared numeric
view, current hit, selected-frame publication and a bounded index product. Reuse
shared hit/selection/overlay cores directly; do not copy TimePointSelection's
drag/group/history machinery. EnvelopeCurveModel hands over one existing prepared
view after its current preparation, then hover performs no binding/rasterization.
Same-binding numeric refresh retains checked cached hit until original locate;
group/layer/preview/load retirement clears pointers and held input before mutation.

Marker command captures selected durable target at press, validates under the
existing source/audio exclusion, applies the shared quiet mutation, marks actual
persisted writes dirty before publication and prepares only the selected local
Envelope product. Original marker buttons create NO undo action; preserve that
policy and unrelated history. Source/global eligibility remains the original
Interactor refresh/update-source policy, supplied by one shared owner; do not
assume Time/Guide RT counts. Publish a prepared-read intent so EnvelopeCurveModel
uses preparedCurrent instead of preparing the same cross-section again.
Session coordinates retirement/dirty/typed refresh only; no marker or hit loops.
Its typed input scope batches public notifications until source exclusions are
released. EnvelopeEditorState retains all command admission; an optional quiet
beforeBindingChange hook retires borrowed native input after admission and before
group/layer/storage mutation. That hook neither calls out nor mutates storage.
The native panel delegates command locking and publication to the Session; C1's
empty hook retains its existing toolkit reset timing. This is the stable boundary,
not a second command policy in QML or a generic mutation callback framework.

Publication.target carries the actual generation/slot/group/layer receipt. Shared
metadata refresh cannot relabel an older same-index snapshot after replacement.
The Qt curve model borrows the existing graphics coordinator's settlement, queues
qualified prepared reads and keeps stronger/newer preparation intents. Metadata
retains snapshot identity and consumes no new point geometry or selection frames.
The selection-only Qt input translates events and owns just a pending release;
it reuses PointInputAdapter, PointHoverHandler and viewport wheel transport. It
does not acquire Time/Guide drag/Pencil/middle-zoom responsibilities. Target/model/
viewport destruction and successor receipts are checked around Qt callouts.

The scalar inspector may reuse its existing isEnvelope spec/contexts once focus
is real, with no new six-slider algorithm or gain/guide policy in this owner.
Prefer a VertexPropertySpec::envelope() literal factory used by C1 and native:
Phase caption Time, Time scalar unavailable, isEnvelope=true and the original
ampVsPhase fact. Its existing context/observer route can focus the inspector from
real Envelope selection; source preparation stays an Envelope facet. Do not
retain the previous Time/Guide selection as if it were the Envelope focus.
Inactive Envelope selection/marker mutation is still permitted: the original
button has no active-mesh admission gate; activity affects downstream refresh.

Delete C1 toggle/remove/synchronize numeric bodies into the new core, replace
doExtraMouseUp's marker state/repair loop with a shared call, and leave its
WavePitch sample-save branch at the host boundary. Keep existing native source,
curve colors, controls layout and EnvelopeEditorState commands. Expected core
~150–220cpp/50–70h, native selection owner ~200–300cpp; review actual volume and
avoid adding this machinery to already-large source/Session editors.

## Phase costs and proof before extraction

Hover costs original O(intercepts+viewable) hit search and fixed-corner work,
plus shared curveProximity's two sample binary searches and local projected
window scratch copy/inspection O(log(samples)+window). Reuse that exact recipe
for unsupported-reshape admission; do not copy it or rescan the full wave. No
owning source-publication copy, mesh clone, canonical update or Guide preparation.
Click costs selection/frame work O(k+expanded aliases), plus the original
Envelope sliding-line scan where invoked. Release RT-off includes the required
local calcIntercepts O(selected mesh); marker inspection itself scans intercepts.
Toggle costs local intercept scans, set membership and at most eight-corner
synchronization, followed by required local/canonical preparation; unrelated
layers/history must not increase its work. No per-hover whole-vertex index build.

First freeze an actual C1 fixture: real Cello Volume/Pitch/Scratch, fixed layout,
links/morph/seed; cached A→press B, Shift add/remove, release RT0/1; marker toggle
on/off and another-morph marker retained; Loop eligibility at/beyond sustain;
all six vertex values, marker cube identities/order, indices, controls, prepared
samples, dirty/history and callback/preparation counts. Pin the first-owner and
both-buttons-fromLoop rules using actual saved geometry, not fake corner data.
Cover empty/multi-selection and loaded WavePitch only when genuinely available.
Compare original/after numeric capsules and owning overlay products, then routed
Qt selection→Loop/Sustain→save/reload, stale button after switch/load, and live
note release/loop behavior through the existing audio source. No new audio or
envelope-loop simulation project is required.

The independent original run passes 2 cases / 444 assertions; repeat passes
2 / 458 with all 56 numeric capsules byte-exact (42 selection, 14 marker).
Selection uses restored Cello Volume/Pitch/Scratch RT0/1. Valid marker commands
use the actual owner Red setter at0.9, prepared normally, with first-owner-present
pointer targets and real saved unseen-Sustain preservation. Five failed restored-
morph marker capsules remain a separate reproduction of the original first-owner
assertion documented in ui-bugs.md; they are not successful marker parity proof.
Original source snapshots, hashes and logs are sealed in
`build/qt-envelope-selection-integrated/manifest.json`. Updateable hook totals
are descriptive: direct calcIntercepts/evaluateIndices and performUpdate calls
bypass them, so unchanged totals never imply zero local preparation.

Prepared publication is an event boundary: EnvelopeCurveModel must remain
unavailable to input while preparation or synchronous publishLayers callbacks
are in progress. A completed marker refresh carries its target and bindingPrepared
intent; an older prepared read cannot erase a newer load/morph/binding invalidation.
Same-binding refresh retains checked current-hit state; destructive retirement
clears borrowed targets before mutation. The model's queued flag alone is not
settlement, because it is cleared before preparing/publishing the replacement.


## Shared prepared selection cache responsibility review

The first native Envelope body repeated TimePointSelection's storage/index,
prepared-hit and owning-publication responsibilities. Before accepting that
implementation, extract PreparedMeshSelection and make BOTH Time and Envelope
consume it. Its stable collaborators are MeshLibrary (storage receipt),
Mesh2DSelection/MeshSelectionGeometry (all hit/free-point/linked-frame math) and
PointOverlayPresentation (numeric paint products). It owns one target/mesh cache,
vertex/cube index product, sticky Current, raw depth ranges/viewable points,
semantic selected-frame cache and owning geometry/selection publications. It has
no source facade, callbacks, history, gesture, token or source-family switch.

TimePointSelection drops 320→223cpp and 113→91h: independent indexStorage,
clear/interaction clearing, geometry/selected copying, publication, locate/
fallback and comparison bodies/fields are deleted and delegated. Original counts
are accumulated at the same shared operations; coordinate-target lookup counts
remain Time-owned. Clear keeps numeric current intercept/free/curve indices and
only clears the borrowed vertex/cube; topologyChanging keeps the target receipt
and prepared view until the required topology publication, exactly as before.
Source-specific morph acquisition, scalar/preparation callbacks, group/drag/history
bindings and pointer/view lifecycle remain Time's responsibilities.

PreparedMeshSelection is 158cpp/85h. Time supplies Phase/Amp with hidden
Time/Red/Blue, envelope=false, cyclicLine=true, raw owner morph and its original
adjusted interaction morph. Envelope supplies hidden Red/Blue, envelope=true,
cyclicLine=false and ignore-Time/non-Scratch interaction facts. Both delegate
linked-frame alias/order and original paint precedence unchanged. Time requests
its required additional logical-world product; Envelope does not copy unused
logical coordinates. No per-hover index rebuild or new preparation is introduced.

EnvelopePointSelection is 805cpp/102h after the inspector completion facet, so it
crosses the 800-line responsibility review trigger and exceeds the early
200–300 estimate. Its remaining cohesive roles are
certified-source admission, checked input/marker receipts and reentry, original
release/marker phase orchestration, source-specific scalar/coordinate feedback
facets and immutable product projection. It owns no movement/history state
machine and copies no mature selection/marker/render math. Repeated inspector
prepare/notify/revalidation framing is centralized. Same-binding numeric refresh
retains semantic frame origins and checked current; explicit source retirement
clears them before mutation. Ordinary metadata refresh does not invalidate a
held press. Completed callbacks run after audio exclusions, with no object access
after a callback can destroy the owner; internal accepted callbacks run under the
Session's publication scope before source preparation.

The additional scalar completion facet is Envelope-specific orchestration: it
checks the captured context/current storage, delegates the first-owner direction
and marker writes to EnvelopeMarkerEditing, and refreshes selected paint only
when synchronization writes values. Accepted and collision results both enter
this quiet facet at the original panel phase. It retains the pre-sync selection
box and adds no evaluator, preparation, dirty, refresh or history policy. Keeping
it beside the existing source-specific scalar facets preserves one admission
and lifetime boundary; extracting a second callback/lifecycle owner would repeat
those decisions. The shared cache extraction above remains the material removal
of common responsibilities, and further behavior requires another responsibility
review rather than treating this size as permission to grow the owner.

Same-target publication metadata with the same owning SnapshotView intercept
container takes an O(1) refresh path: no geometry/selected/frame/context copies
and no receipt serial invalidation. A genuinely new snapshot still rebuilds the
point product when its raw waveform is empty (notably RT-off selection release).
Shared cache link comparison requests one semantic frame/inspector refresh without
DSP; raw depth-range comparison requests only the required local viewable/point
product from retained prepared data, with no source/index preparation. Facts
arriving while source preparation is pending defer to the certified handoff,
avoiding a temporary old-intercept/new-morph product and a duplicate local copy.

Canonical Guide dependency completion also hands the selected Envelope's already
prepared snapshot to the curve/point products. GraphicRefreshPlan and
GraphicProductsSource remain the sole dependency/preparation authority. The
source records a fixed three-group Guide-origin completion revision only in the
existing includeGuide Scratch/current-Envelope branches, after their raw
preparation succeeds. The products model exposes that causal fact in O(1); its
existing Scratch preparation accessor retains its original independent meaning.
At settled canonical completion, the curve checks a changed selected-group revision, Ready
canonical status, current target and actual source binding before an O(1)
preparedCurrent probe. A changed owning snapshot enters the existing checked
Prepared handoff; an unchanged product does not copy samples or rebuild indexes.
Prepare/Fit intents retain precedence. No Guide dependency lookup or second
Envelope preparation is introduced in Qt. A generic Envelope-work revision was
rejected after the existing routed no-copy test proved it also copied samples
during ordinary Time navigation and enable/configuration metadata. Only the
Guide-origin revision drives this handoff. Its gating also keeps
an unavailable publication from being replaced by stale raw samples during an
unrelated canonical settlement. The owning numeric regression uses a real
inspector Guide assignment and coalesced Time-All plus Guide-level edits, with
pure Time/enable/effects and unavailable canonical-settlement cases. An explicit
Guide merged with All performs one authoritative dependency lookup so its causal
receipt is retained; All without Guide still performs zero Guide lookups. The
original numerical stages, Envelope work and owning-copy contracts are unchanged.

This subsection records design/implementation only, not verification completion.
The existing original Time drag/group/Pencil/deletion/creation capsules and fixed
operation counts must remain unchanged after this extraction, alongside the 56
sealed Envelope semantic capsules and new routed input proofs. No broader cache,
renderer or gesture framework is authorized by this responsibility extraction.

## Inspector completion and live Scratch refresh

Integrated review found two existing C1 phase contracts required by the visible
slice. VertexPropertiesPanel calls syncEnvPointsImplicit after either an accepted
scalar value or a collision rollback, excluding invalid/not-applicable values.
Extract its first-owner selected-marker direction into EnvelopeMarkerEditing;
C1 retains its assertion, and both hosts use the existing synchronization core
without evaluating or preparing early. A trailing quiet valueCompleted facet in
VertexScalarContext supplies this source behavior to VertexPropertiesEditor after
its accepted feedback under the existing audio gate. It is distinct from the
accepted-only feedback and does not change collision dirty/refresh/history policy.
Its cost remains O(selected first owners) plus the original bounded marker sync.
Extend actual original panel traces before comparing native scalar sequences.

ScratchUpdate::performUpdate(Update) also queues SynthAudioSource's existing
setPendingGlobalRaster action after graphic preparation. Native graphics planning
already identifies this exact scratchUpdate phase, but omitted the audio action.
Restore that one call at GraphicProductsSource::rasterizeEnvelopes; do not add a
per-voice invalidation service or alter Volume/Pitch held caches, which the C1
graphical refresh also leaves alone. Prove the existing next-audio-block Scratch
rerasterization through real AudioHub processing, held-note identity, changed
public Scratch samples, original notification semantics and note release.

The inspector completion, live Scratch notification and causal Guide handoff
are verified by the original/native sequences below.

The scalar reference records raw JUCE UndoManager stack availability. Native
SessionHistory already denies command replay during its active no-undo scalar
lease; these are different facts. Compare availability exactly outside the lease,
require native replay denial while held, and retain the same prior history entry
through every value phase. Actual Delay undo after commit must preserve the edited
Envelope. This qualification changes neither production history policy nor any
mesh, marker, slider or prepared-sample comparison.


## Verified checkpoint

Ubuntu Standalone Debug, GCC11, Qt6.5.3, parallel6 builds CycleQt and all affected
shared/native/document/rendering/QuickTest targets. Shared C1 passes four cases /
2,320 assertions against 56 sealed selection/marker capsules and 90 scalar primary
capsules plus 90 inspector sidecars. All 236 original files repeat byte-for-byte
and match the extracted caller. Scalar references use the archived original
EnvelopeInter2D cpp/header and actual VertexPropertiesPanel callbacks. Real Cello
provides collision rollbacks; real SimpleBass provides both accepted live values
in each Loop-to-Sustain and Sustain-to-Loop direction, RT-off and RT-on.

The combined native run passes 97 cases / 10,895,459 assertions, including owning
geometry, exact original scalar/marker/source data, history retention, retirement,
metadata-held release, real Scratch audio, and related Time/Guide/inspector/session
regressions. A strengthened actual coalesced Time-All plus Guide case passes
852 assertions separately: primary Red makes the Time change request All, while
Envelope still ignores Time. It proves one prepared read/copy and no second
Envelope or Guide preparation, with pure Time/enable/effect copies remaining zero.
Retained Time drag and reshape checks pass 3 / 2,022,754 and 2 / 1,959,405.

Shared graphics pass all 96 cases / 307,762 assertions with both independent
selected-stage Time and width493 C1 spectrogram reference directories supplied;
there are no reference skips. Original Envelope control painting/geometry passes
6 / 588. The routed Envelope sequence passes selection, Shift add/remove, actual
Loop/Sustain buttons, real Save As/reopen, and stale held-button retirement. The
retained Time, Guide, Envelope, scalar and Guide-assignment QuickTest files pass
78 checks total (including setup/cleanup), with no failures/skips. Actual Main
captures Cello at 1920x1016, starts the real audio source and exits cleanly; both
no-legacy presentation boundaries pass. Verified logs contain no JUCE assertions/
leaks or Qt runtime warnings/errors.

Refactor/style review deletes the C1 marker/implicit/readout algorithms in favor
of shared cores and replaces the duplicate native storage/hit/frame cache in
both Time and Envelope. C1 EnvelopeInter2D is 1,104→882cpp; TimePointSelection
320→223cpp, with PreparedMeshSelection 158cpp. PresetSession is 1,146cpp after the
prior 1,215→1,101 publication extraction and this child composition. The 805cpp
Envelope owner has the explicit responsibility review above; the next navigation
slice extracts its coherent retained pointer/box view before new gesture growth.
Production diff, touched-file wc, whitespace, scalar-math hot-loop review and
architecture audit pass; clang-tidy is unavailable. The audit's existing V2 size
reports belong to unrelated work. Evidence: build/qt-envelope-selection-integrated/
manifest.json. Full authored drag/reshape/group/create/delete/Pencil/chooser and
middle navigation remain separate, incomplete visible workflows.

Finished Cycle Qt housekeeping reclaimed 4.005 GiB from 164 superseded compiled
files, 50 empty temporary directories and 2 runtime-cache subtrees. Source/scripts,
independent capsules/images, original oracle binaries, the active build and its
Qt SDK remain. All 3,106 retained hashes matched. Exact removals are recorded in
build/cycle-qt-cleanup-20261102/receipt.json; housekeeping adds no UI coverage.
