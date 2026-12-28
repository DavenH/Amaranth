# Cycle v1 Envelope Curve reshape in Qt Quick

Status: implemented and verified for the bounded Curve-reshape slice. Original
characterization is sealed; native semantic, lifecycle, visible routed input and
regression verification pass. Envelope selection/markers/scalars,
middle navigation and depth rails are already committed. The actual C1 baseline
passes and repeats exactly with source/executable provenance in
`build/qt-envelope-reshape-integrated/manifest.json`. This slice covers Volume,
Pitch and Scratch Curve input; WavePitch reshape is rejected because its required
sample-period regeneration hook remains outside this slice.

## Authority and event order

`Interactor::mouseDown`, `setMouseDownStateSelectorTool`, `mouseDrag` and `mouseUp`
own the mature input order. Existing `PointListInteraction::selectorAction`
classifies left near-curve/non-point or Command entry after box/handle precedence.
`MeshSelectionGeometry::curveProximity` owns the seven-pixel test, independently
of the existing point-hit test. `EnvelopeSelectionView` already delegates that
hover query, selector classification, VResize feedback and retained box policy.
Keep the actual Envelope outline width change from one to two on near hover.

Down converts world coordinates, prepares the existing moving/selected frames,
classifies from cached hover facts, publishes focus, then performs one trailing
locate. Capture the resulting checked vertex, cube and intercept for reshape.
The later pointer does not retarget that written corner by another hit search.
Keep the normal prepared identity maps and source lifetime qualification.

`Interactor2D::doReshapeCurve` is already a shared-core delegate:

1. Resolve the fixed current vertex and read the live prepared snapshot. Existing
   `CurveReshapeStrategy::frame` chooses current-intercept plus padding, falling
   back to nearest Phase only when the current intercept is absent. Re-read its
   control Y and Curve scale on each movement.
2. On a valid frame set LoweredRes, replace logical selection with the current
   vertex, rebuild selection frames and clear the final cached box.
3. Expand targets through existing `getVerticesToMove` / shared `linkedTargets`.
   Preserve their order and aliases. Compute the independently queried live
   scale corner with `CurveReshapeStrategy::movementScale`.
4. Apply existing `sharpnessDelta` and ordered `applyDelta`, then notify selection
   and record actual changed-Curve intent. No point-motion collision, Phase
   constraints, wrapping, normalization or undo capture belongs in this path.

Envelope dimensions are visible Phase/Amp and hidden Red/Blue. Its adjusted
interaction morph forces Time to zero and does not apply Scratch distortion.
Raw owner morph remains authoritative for hidden-axis compensation. The scale
query ignores visible Amp, as the mature closest-corner query does; do not force
a different live corner merely to demonstrate the distinction. All three link
settings still determine written corner expansion; only the declared hidden
Red/Blue axes contribute scale factors.

## Envelope completion is distinct from Time

After `doReshapeCurve`, `EnvelopeInter2D::doExtraMouseDrag` calls
`syncEnvPointsImplicit` before movement effects, coordinates and refresh. The
shared `EnvelopeMarkerEditing::implicitDirection` retains first-owner selection
and precedence; `synchronize` copies source marker Amp to the other marker cube
and can force Curve to one on either cube when its component guide is absent.
These writes can involve corners outside the Curve target list. They do not add
their own DidMeshChange intent in C1.

This hook also runs when `doReshapeCurve` returns because a numeric frame or
current vertex is missing. Do not reuse Time's accepted missing-frame return in
a way that skips Envelope completion. A horizontal no-op can lower detail on a
valid frame; marker synchronization can still write independently. Capture the
observed values, intent and source work rather than assuming every accepted
gesture changes Curve or every persistent write requests preparation.

Physical release first runs the existing Envelope `doExtraMouseUp`: RT-off
calculates intercepts/evaluates indices, then both modes inspect/repair selected
marker state. Only afterward does the generic release process changed-intent
detail restoration and refresh. Keep this ordering, including the prepared-read
handoff and any resulting empty/raw waveform boundary. The existing
`EnvelopeGraphicSource::prepareBoundEdit` performs the required selected-role
Update without rebinding/reseeding; canonical scheduling remains with the single
existing products coordinator and original active/realtime eligibility.

C1 reshape starts no transform action and does not mark dirty just for Curve or
implicit-sync writes. Native should retain the established Time/Guide policy:
accepted persistent no-undo writes mark the document modified, preserve unrelated
history, and do not create an invented Curve undo row. Record that bounded dirty
correction separately from exact numeric parity. Escape clears selection/box but
retains C1 current/action so the next valid reshape can reselect and continue.
Native capture loss finishes accepted values; retired targets cannot prepare or
write through a successor binding.

## Native composition and deletion boundaries

Reuse `CurveReshapeGesture` unchanged for checked no-undo ownership, previous/
start Y and accumulated intent. Reuse `CurveReshapeStrategy`, linked target
expansion and `EnvelopeMarkerEditing`; no new numeric extraction is necessary.
Hosts supply checked fixed targets, live prepared frame/scale facts and the
Envelope source completion phase. Do not copy Time/Guide's gesture state machine
or add source-family switches to the neutral child.

Current measured collaborators are EnvelopePointSelection approximately 836 cpp,
EnvelopeSelectionView 100 cpp and CurveReshapeGesture 91 cpp. The parent already
crosses the 800-line review trigger. Keep new source-specific reshape coordination
cohesive below it; remove duplicated implicit-sync/preparation decision sites
instead of adding another large callback bundle. The selection view owns cached
box/hover/pointer facts; the existing neutral child owns Curve lifetime; the
source owns raw/canonical preparation; the facade/input item owns Qt capture.
Record actual after sizes and removed responsibilities before acceptance.

The stable end state removes Envelope's rejection of the existing Reshape
selector action and routes it to these shared owners. C1 keeps its virtual
Envelope/WavePitch hooks; no mature numeric bodies are copied or deleted merely
to manufacture an extraction. Full point drag, groups, Create/Delete and Pencil
remain later Envelope slices.

## Original proof before production

Extend `cycle/src/App/tests/TestEnvelopePointSelection.cpp` and its real fixture,
using `[original-envelope-reshape]`, `reshape-*` names and dedicated
`CYCLE_ENVELOPE_RESHAPE_ORIGINAL_DIR` / `CYCLE_ENVELOPE_RESHAPE_EVIDENCE_DIR`.
Those names must never fall back to sealed selection/scalar/middle directories.
Keep V1 mesh, six-value/owner, current/selected frame, marker/control, raw samples,
morph and history captures unchanged. Add a small recipe sidecar with actual
pointer pixels, fixed versus live queried corner/target IDs, live frame control/
scale and available detail flags. EnvRasterizer exposes no detail-state getter;
its inherited performUpdate only acts on Update, so the sidecar records raw
detail as unavailable (-1), retains actual canonical stage flags and relies on
the owning waveform/frame products for observable raw results. This does not
invent a native raw-detail field. The sidecar records authority outputs; it is not a
copy of the Curve or marker algorithm.

Use two cohesive cases: ordinary real Cello near/Command entry with linked and
unlinked axes, realtime off/on, two movements plus release, a horizontal no-op,
and a real prior Delay action; then real SimpleBass Loop versus Sustain reshapes
using the already-proved conditional marker buttons and actual first-owner hits.
Observe marker clamping/synchronization honestly rather than require a fabricated
Curve delta. Assert unchanged non-Curve fields only for ordinary non-marker
targets. Preserve the original source/async phases before strict pinning of any
newly observed counts. Do not copy a retired loop into the test oracle.

Updateable pre-hooks omit direct calcIntercepts and performUpdate. Capture actual
raw products and flags alongside those descriptive counters; unchanged hooks
cannot prove zero local preparation. Native proof compares supported V1 products
and the recipe facts, qualifies C1-only state, and counts actual native source
requests. No separate canonical DSP baseline project is required by this input
slice; do not claim all-cell downstream parity from hook counters alone.

Down retains original hit/frame/focus work. Movement costs O(intercepts + affected
targets/owners + fixed corner/hidden-axis work), including the original Envelope
sliding-frame query, plus required local rendering. Release adds the original
intercept/marker pass and changed-intent preparation. No phase may scan unrelated
resources/history or clone a mesh/document. Verify unchanged movement lookup/
copy work with unrelated data held outside the required source product.

Completion requires sealed original/repeat evidence, native shared-owner reuse,
exact semantic and preparation proof, complete routed two-move input, visible
near-hover feedback, Escape/retirement/capture tests, refactor/style review and a
coherent commit. This design alone does not mark reshape implemented.

## Initial original characterization

The first actual run passes both cases / 8,275 assertions; its independent repeat
passes 2 / 8,779 and preserves all 72 V1 captures and 72 recipe sidecars. All four
SimpleBass Loop/Sustain configurations have valid numeric frames: Loop Curve
index 1 and Sustain index 2, with controlY 1 and scaleY 0. Both movements set original
DidIncrementalMeshChange and LoweredRes. Their final meshes are identical because
the post-write marker synchronization restores Curve to one, not because the
reshape frame was absent or its delta was ignored. Skipping synchronization would
leave the changed Curve values and fail those exact primary captures. The fixture
now asserts valid frame, changed event intent and restored final values directly;
this adds no captured words or modeled intermediate-value oracle. The completion
log labels this fact netChanged to avoid conflating net equality with no work.

## Concrete native ownership plan

Use the existing CurveReshapeGesture directly; do not introduce an Envelope
version of its state machine. EnvelopePointSelection receives the existing
SessionHistory by reference. Its public transport adds editing in Product,
reshapeWrites in Counts, drag(context,token) and finishInput(). Existing opaque
press/accepted-callback/release/cancel receipts remain the one physical input
family. Root owns the facade/input transport and Session constructor wiring;
the domain implementation owns the following composition refactor.

Extract a concrete EnvelopeEditSource borrowing PreparedMeshSelection and
EnvelopeSelectionView, with the existing engine source collaborators. It owns:

- The certified current publication/readiness and checked source binding facts.
- Scalar context/facet assembly and its weak source-epoch lifetime, including the
  existing collider and qualified queued preparation callbacks.
- Local prepareValue, shared implicit marker completion, marker indices/control
  facts, physical release inspection, and the existing marker-toggle source phase.
- Their actual local-preparation, marker-evaluation/write and checked-lookup
  counts. Parent counters merge these with prepared-selection and Curve writes.

The narrow interface exposes bind/prepared/invalidated/retired source events,
bound/admitted/publication facts, prepared scalar context plus observer delivery,
completeValue(), finishMarkers() and toggle(marker). Completion returns literal
valid/prepared/globalRefresh/persisted/selection facts; it contains no Qt state,
physical receipt or SourceFamily dispatch. Retain the current completed/accepted
Session callback pair and one strictly quiet coordinate-publication callback;
do not introduce a general host interface or arbitrary phase callback bundle.
The quiet callback only advances the existing owning selected-coordinate
publication. Existing shared cores retain every marker/numeric decision.

Move the current methods and policy sites rather than copy them: scalar context
assembly, prepareValue, completeScalarValue, readIndices, finishMarkers, and the
source portion of toggleMarker. The parent retains checked physical receipts,
selection/focus sequencing, required frame publication and the Curve target
capture; the view retains pointer/box/hover mechanics. This removes approximately
250 lines of an existing complete source-completion responsibility before adding
reshape routing, with an estimated parent result around700–780 cpp. Record actual
after sizes and deleted decision sites after implementation; passing tests alone
does not establish this extraction.

On Reshape down, preserve universal frame/focus preparation and the trailing hit
before beginning the neutral child with checked fixed vertex/cube/intercept and
gesture-start Y. Revalidate the source and physical receipt after accepted/focus
callbacks. During drag, use shared linkedTargets and movementScale with current
world/interaction/raw facts, resolve each affected target through the existing
prepared index map, and call the unchanged neutral child. A valid frame replaces
selection/rebuilds frames and clears the box. Envelope completeValue runs after
that attempted movement even when the neutral result reports frameMissing; only
the original changed-Curve intent drives movement preparation/effects.

Physical release runs finishMarkers before neutral Curve finish and changed-only
restore/preparation, consolidating its prepared receipt into one existing Session
publication. finishInput/cancel during capture loss retains accepted Curve writes
and finishes their existing changed-intent effects, without inventing the extra
physical RT-off marker calculation. Retirement abandons the child before source
epoch teardown; load/source replacement cannot write or prepare detached storage.
Escape clears selection/box while retaining an active Curve lease/current target,
so a later valid movement can reselect and continue. No unrelated history row is
removed or acquired, and down creates no new undo action.


## Prepared domain implementation and review

EnvelopePointSelection now composes the unchanged CurveReshapeGesture. The
source-completion responsibility is removed from its old body and owned by
EnvelopeEditSource: checked binding/readiness, scalar weak-epoch facets, original
marker completion, local preparation and their counters. Completion returns
literal facts to the parent; the source owns no Session publication callback or
physical input receipt. Its single host callback only refreshes owning selected
coordinates quietly. Marker and scalar preparation retain their old not-ready
until handoff behavior; active Curve preparation certifies its actual completed
raw publication immediately.

A movement reads any newer already-prepared bound source snapshot in O(1) and
adopts it once before using the frame. This covers own or external typed-read
gaps without a second DSP pass. An actual Prepare invalidation abandons the
Curve child and source readiness; the facade must preserve only the same active
checked token across the completed-read handoff. Physical release performs marker
completion before Curve finish/effects. Quiet finish retains accepted changes and
performs their completion effects without inventing the physical RT0 calculation.
Missing-frame movements still run shared implicit completion.

Review also restored the missing Envelope cursor projection: the retained view
supplies literal handle/modifier/near/Pencil facts to the existing shared cursor
resolver. This adds no cursor algorithm. The new editing() facet reads the
neutral child's active state directly, allowing tool routing to finish the lease
without constructing a Product. Unsupported WavePitch reshape is rejected before
creating a receipt; selection/display behavior is retained. Dead parent counters
and the old source-policy fields are removed.

Current production sizes: parent836→796cpp, source440cpp/125h, view113cpp/53h.
The parent remains input/receipt/focus/selection routing rather than a scalar/
marker/source-policy owner. Shared numeric, linked-target and lifecycle cores
are unchanged. Scoped whitespace checks pass; no scalar std math hot loop or
mesh/document/history copy is added. The facade is 274 cpp / 105 header lines and the input
item 355 cpp / 64 header lines. PresetSession remains a preexisting size-review trigger; its six
new tool-routing lines only finish the existing actor and recheck the operation.
Independent frontend review found no required ownership or lifecycle correction.

## Integrated verification checkpoint

Strict native reshape proof passes 3 cases / 168,234 assertions against the sealed
original directory. Broader Envelope/inspector/history/audio model checks pass 65 /
519,598; engine/session passes 9 / 532; native document passes 15 / 31,063; shared
graphics preparation/publication regressions pass 96 / 307,762. Both no-legacy
boundaries pass. Logs and source hashes are recorded in
`build/qt-envelope-reshape-integrated/manifest.json`.

Real Qt near and Ctrl input each performs two observable Curve writes, changes
the mapped authored-curve pixels and preserves a prior Delay undo/redo action.
The routed lifecycle case passes Escape continuation, quiet focus loss, actual
5-key tool change and accepted-load retirement, including inert old move/up.
The complete Envelope input suite passes 10 checks, including actual Loop and
Sustain writes/synchronization and downstream refresh. Envelope controls pass 9;
focused Guide regressions pass 5 and Time tool regressions pass 9, all without
failures/skips. SimpleBass retains the prior UI morph when opened, so the marker
route explicitly restores original Red zero before choosing sealed corners 0/8.
Its coincident point/curve selection is admitted by a real vertex hit, preserving
the original precedence. No production algorithm or parity tolerance changed to
make the routed fixture pass.

The mapped actual-app captures show the authored Envelope, points and rails;
the ordinary changed-curve crop and complete native window were inspected.
The previous colored-outline GL proof remains applicable; this slice changes
input/source integration, not the shared paint products or renderer. Whitespace
and scalar-math hot-loop checks pass. The architecture audit reports 22 existing
Cycle V2 size triggers and no Cycle V2 source is changed by this slice.
clang-tidy is unavailable in this environment.

The shared source extraction is complete: the old parent scalar/marker/source
policy bodies are removed, and the unchanged neutral Curve gesture owns the
no-undo lease. WavePitch and later Envelope point/group/create/delete/Pencil/
chooser workflows remain explicitly unfinished. The next visible slice is
ordinary Envelope point dragging; this completed slice is not full frontend
parity.
