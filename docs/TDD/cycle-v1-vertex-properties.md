# Cycle v1 Vertex Properties scalar controls in Qt Quick

Status: implemented bounded scalar slice. This restores the six original scalar rows for
focused Time and Guide selections in the currently empty `propsBounds` leaf.
Guide assignment and gain controls remain the following visible panel slice;
this document does not mark the complete Vertex Properties panel implemented.
The complete Vertex Properties panel remains in progress; guide selectors and
gains are the next visible slice.

## Authority and focus

The authority is `cycle/src/UI/Panels/VertexPropertiesPanel.{h,cpp}` (811 cpp/127
header lines), especially `focusGained`, `setSelectedAndCaller`,
`updateSliderProperties`, `updateSliderValues`, `sliderValueChanged` and slider
drag callbacks. `MainPanel::mouseDown` also establishes the active interactor.
The panel follows the last focused authoring canvas, not a permanently selected
Time vertex. Preserve that semantic focus when a real Time or Guide press changes
the authoring context; clicking an inspector slider must retain that context.

Guide inherits `EffectPanel` applicability: Phase is named `x`, Amp is `y`, Curve
remains Curve; Time/Red/Blue scalar rows are inapplicable. Guide assignment, gains
and component-curve assignment are all inapplicable to Guide's own points. Time
retains all six scalar dimensions and its existing full [0,1.9999] Phase model
limits even though the inspector control itself ranges from zero to one.
Capture shared owning dimension names/applicability/limits from these original
facts; do not repeat `Interactor::VertexProps` and `EffectPanel` policy in QML.

The existing native `PresetViewModel::amplitude` / `AmplitudeEdits` path is not the
original inspector contract. It changes one remembered Time vertex absolutely.
The inspector instead summarizes logical selection and edits expanded, potentially
aliased selected frames relatively. Its new owner must support Guide as well as
Time; do not leave the user-requested Guide panel tied to a Time-only inspector.

## Existing shared numerical owner

`lib/src/Inter/VertexPropertyEditing.{h,cpp}` (109 cpp/71 header lines) already
extracts the mature scalar summary, relative offsets, clamping, collision check,
rollback, selected-cube feedback and accepted ordered `VertexValueBatch` packet.
Reuse it unchanged rather than writing another scalar edit algorithm.

`summarize` averages logical selected values using the original float accumulation.
Wrapped Phase values above one subtract one for display. Empty selection displays
zero without resetting the relative baselines. `setValue` computes the offset as
double requested minus the retained float baseline; each ordered expanded target
uses the existing widened offset addition, stored-float rounding and contextual
limits. Preserve duplicates and their sequential effects. Collision or invalid
value rejection restores the whole packet and leaves the accepted baseline intact.

Importantly, `summarize` changes those baselines. Call it at original focus and
selection boundaries, not automatically on every outgoing slider publication.
Within a gesture an accepted update advances the baseline to the narrowed requested
control value; re-summarizing a clamped or aliased selection can change the next
delta. This is an observable original behavior, not disposable view bookkeeping.

Shared `Mesh2DSelection::prepareSelectedFrames` / existing selected-frame products
own closest-owner expansion and alias order. Reuse existing prepared point-index
maps and `MeshLibrary::resolveVertexTarget` for checked O(1) point identities.
Retain the existing `CollisionDetector` with the actual caller's configuration;
neither Time drag refinement nor single-point absolute edits substitute for the
property core's complete accept-or-rollback rule.

## Native ownership and lifecycle

Add one cohesive scalar-property owner below the toolkit projection. Its active
context supplies captured layer/mesh identity, logical selection, expanded frames,
names/applicability/limits, collision owner and the existing domain preparation
boundary. It owns `VertexPropertyEditing`'s baselines and one checked control
gesture; toolkit code receives owning scalar/display facts and submits intent.
Do not introduce hidden Interactors or a source-family switchboard in an adapter.

Prepare checked affected identities with the required focus/selection product;
slider-down pins that product and its current target in O(1). Selection, source
replacement, preview, membership or load retirement cannot retarget held updates
or release. Validate every affected target before writes, and publish only after
the quiet core result is accepted. Retain accepted values on ordinary finish;
retired storage receives no inverse, preparation or successor-context writes.

Original scalar callbacks create no `VertexTransformUndo` action. Preserve that
no-undo workflow for this first visible slice and preserve unrelated history.
The native owner must mark persisted actual writes dirty before foreign callbacks;
this is an explicit correction to the original inspector's missing dirty update.
Do not silently route through the diagnostic amplitude action or clear history.
History exclusion and no-undo completion should reuse the existing stable session
gesture boundary, without turning this UI slice into a new history framework.

## Original preparation phases

`sliderDragStarted` queues Reduce only with UpdateGfxRealtime. Accepted
`sliderValueChanged` queues Refresh only with that setting; `sliderDragEnded`
always queues Restore. Preserve SDK callback ordering, including discrete input,
and distinguish queued requests, actual role flags and actual preparation.
`AsyncUIUpdater::triggerReduceUpdate` alone does not request an Update, while
Restore does. Do not borrow movement flags from a different point gesture.
These callbacks have no current-layer active gate: the inherited
`Interactor::doGlobalUIUpdate` dispatches its update source directly. The
point-drag `doesMeshChangeWarrantGlobalUpdate` policy does not apply here.

Reuse `TimeGraphicSource::prepareBoundEdit` / Prepared publication for the selected
Time role and the existing Guide graphic/runtime edited-table owner for Guide.
The certified original two-update trace establishes the exact dispatch phases:

- Time realtime off: no raw or canonical preparation at down/value updates; the
  drained release queues one raw Update, one Time-stage Update and one Restore.
- Time realtime on: down queues Reduce without Update; each drained accepted value
  queues one raw/Time-stage Update, and release adds one Update/Restore. The raw
  Time flag is true between down and release; canonical processor flags retain
  their separately recorded original behavior.
- Guide realtime off: down/value updates prepare nothing; release refreshes raw FX
  once. Realtime on adds Reduce at down and one raw FX refresh per value, then one
  refresh/Restore at release. In both modes provider Single/fill/bake counts remain
  unchanged and the table fails its independent current-mesh oracle after writes,
  including after release. Graphic-source authored counters also remain unchanged
  because this path dispatches the FX role directly through the original updater.

This is a recorded C1 provider-table bug, not proof that no raw FX work happened.
Do not repair C1's backend in this scalar UI slice or add a bulk preparation. Any
native table-freshness behavior must be stated explicitly rather than described
as the legacy Single lifecycle. Evidence is
`build/vertex-scalars-original-baseline.log` and the frozen package
`build/qt-vertex-scalars-integrated/original-baseline.json`. Canonical preparation
remains the existing `GraphicProductsSource` pipeline.

Time/Red/Blue accepted values also request original selected-cube feedback. Project
that into the existing Morph feedback product; do not invent another cube query
or replace the selection while updating a scalar display.

## Shared presentation and visible scope

Extract `VertexPropertiesPanel::resized` and the relevant original paint/label
recipe into a small `VertexPropertiesPresentation`. C1 delegates the original
geometry and deletes its replaced calculations. Native uses the same original
HSlider presentation/input, background and title at actual production size.

Original row order is Time, Red, Blue, Phase, Amp, Curve. Row height is
`(height - 32) / 7`, with two-pixel gaps. Preserve the original right-side reserve
`2 * rowHeight + 4` and scalar positions so the later real guide/gain controls fit
their original slots. All six sliders use [0,1] continuous controls. The panel
background is gray 0.16 and the title is `vertex params`; dimension captions follow
the active context. Disabled Guide-only scalar rows communicate real inapplicability.

`CycleLayout::Leaf::propsBounds` and workspace outline membership already exist.
`CycleLayoutItem` currently has no bounds accessor for it; add a literal projection
of this leaf, not a second layout calculation. Render the six working scalar rows
there. Omit unimplemented guide/gain widgets instead of displaying fake choices,
and keep the overall panel's completion status explicitly partial.

The following slice retains five row-aligned guide assignment/gain pairs and the
seventh `component curve` pair. Their current UI-owned policy includes
`GuideCurveAssignment`, per-owner cube mappings, gain changes and dependency
notifications. Do not fold those mutations into the scalar owner or approximate
them as vertex values; their authoritative extraction needs its own design/proof.

Planned exact shared files/APIs:

- `lib/src/Inter/VertexPropertySpec.{h,cpp}` owns the original `dimensionNames`,
  scalar/guide applicability arrays and component/envelope flags. Preserve their
  existing public field shapes, with `Interactor::VertexProps` as an alias so
  actual C1-hosted V2 clients retain their interface. Its default constructor keeps
  the mesh defaults; `componentMesh()` supplies the existing Time component-curve
  fact and `pointList()` supplies EffectPanel's x/y/Curve context. C1 delegates
  those initialization bodies; no toolkit or source-family branch enters the spec.
- `VertexPropertySpec::SelectionFacts inspectSelection(selected, hidden,
  closestCubeCount)` returns original first-owner `guideChannels[6]` and
  `curveUsesGuideGain`. C1 `refreshValueBoxesFromSelected` delegates the read, and
  the nonempty scalar summary uses the same fact for the exact `curve` /
  `Dfrm gain` caption. The original `common[]` scan is unused by any displayed
  value; remove that dead work only after the baseline proves first-owner behavior.
  Preserve initial/focus `Curve` naming and empty-summary caption retention.
  The exact caption predicate is separately shared as
  `curveUsesGuideGain(closestCubeCount,componentGuideIsNull)`: C1 supplies the
  actual ComboBox selected-ID null fact, while native inspection supplies its
  stored-channel null fact. The frozen C1 scalar fixture has unpopulated combo
  menus, so JUCE returns ID 0 even after a requested null ID 1; the original
  `selectedId != 1` predicate consequently displays `Dfrm gain`. Preserve those
  frozen pixels without treating ID 0 as proof of an assigned Guide channel.
- `lib/src/UI/Presentation/VertexPropertiesPresentation.{h,cpp}` provides
  dimension-keyed scalar/guide/gain rectangles, area extents and component outline
  from `layout(width,height)`, plus owning label/baseline/brightness facts from
  `labels(layout,componentText,measureWidth)`. The Time guide/gain key denotes the
  bottom component-curve row, never a Time-row combo. Shared row specs preserve
  original initial names, help strings and continuous [0,1] controls without
  introducing an effect-style reset gesture. C1 `resized`/`paint` delete the
  replaced geometry/text calculations; native submits the same scalar facts.

Applicable rows remain enabled with an empty selection in the original, displaying
zero. Keep context applicability distinct from command admission; do not silently
derive appearance from selection validity. Shared presentation is expected to stay
roughly 100–140 cpp/60 header lines, facts roughly 30 cpp/35 header lines, while
the original panel loses its duplicated geometry/paint and inspection decisions.

## Cost and proof

Let s be logical selected points, k expanded ordered targets, and c the current
mesh's collision-comparison work. Focus/selection summary is O(6s), plus original
selected-frame/owner work and required presentation publication. Original slider
down only queues detail, so native down must remain O(1), retaining the already
prepared context rather than resolving/copying k targets or cloning a Mesh.
Each scalar update is O(k + c) through the original collision owner plus any
explicitly required local render. Duplicate target writes retain original order.
Release performs bounded completion and the original queued Restore/refresh.
No phase scans unrelated guides, history or resources, or copies a complete Mesh.

Extend the existing C1 `TestVertexPropertyEdits` and shared scalar tests rather
than creating a new proof framework. First record real Time and Guide focus,
single/multi/aliased selection, two value changes and release, collision rollback,
wrapped Phase display, float-baseline continuation, actual detail/preparation
phases, no new undo row and preserved prior Delay action. Compare Guide FX and
Single tables separately. Native sequence tests must prove exact values, retirement,
dirty state, focus/context stability and unchanged unrelated work. Routed Qt tests
and matched panel captures must show original geometry and functional controls.

Scalar completion requires shared presentation/C1 deletions, focused Time+Guide
commands, truthful no-undo/dirty behavior, exact sequence and operation-count proof,
refactor/style review and a coherent visible commit. It does not complete the
remaining guide assignment/gain columns or the entire frontend migration.

## Native scalar transport and view contract

The independent original baseline is now certified: two cases / 1,810 assertions,
with the original 219x211 panel captures and numeric payload manifest under
`build/qt-vertex-scalars-integrated/original-baseline.json`. Implementation may
proceed against those frozen facts.

`VertexPropertiesModel` is a thin QObject projection of the session-owned
`VertexPropertiesEditor`. Its dimension-indexed `values[6]` and `specs[6]` expose
the domain's current captions and applicability together with shared row range and
help facts. Display order comes from `VertexPropertiesPresentation::displayOrder`,
not the enum's storage order. The model delegates `beginEditToken(dimension)`,
`updateValue(token,value)`, `commitEdit(token)`, `cancelEdit(token)`,
`setDiscreteValue(dimension,value,wheel)` and `describe(dimension,value)`, and
publishes `editing` / `gestureToken`. A token identifies the captured focus,
selection and target context; a stale facade cannot edit or close a successor.
Cancellation retains accepted writes and adds no undo entry, matching C1.
`Product.pending` schedules one QObject-bound queued `flushPending()` call. The
facade consumes its queued flag before entering the owner and guards publication
with QPointer; this preserves original coalesced Reduce/Refresh/Restore work.
Destroying the sole facade cancels only its own token and flushes its admitted
pending completion before the scheduler disappears. Domain storage retirement
clears pending work instead of preparing a successor target.

`ParameterSlider` gains one generic `captureEdit(owner,index)` hook returning a
lease `{owner,valid(),update(value),commit(),cancel()}`. Its default wraps the
existing parameter-model protocol unchanged. The inspector supplies a lease that
closes over its immutable accepted token. One local serial fences reentrant begin
and retirement; completion consumes the lease before pointer cancellation or any
model callback, so old input cannot clear a newly captured successor. No control
contains a Time/Guide branch or a second slider lifecycle. The domain publishes
the accepted token before synchronous observer delivery so facade destruction
during begin can retire its own accepted input.

Idle wheel submission delegates the original down/value/up phases; idle keyboard
submission delegates only the value phase. `CycleSlider` gains an optional
`keyboardStep` while preserving existing defaults; the shared inspector row facts
supply the SDK continuous-slider step of 1% of [0,1]. The inspector enables middle
absolute positioning and original wheel input, and disables reset. Scalar ranges
remain continuous; keyboard step does not quantize pointer values.

`VertexPropertiesItem` paints the shared .16 background and original scalar title,
and exposes the six shared scalar rectangles and original HSlider colour.
`VertexPropertiesPanel.qml` places the six existing `ParameterSlider` controls in
those rectangles. A literal `CycleLayoutItem::propsBounds` projection binds the
whole original leaf in Main. The shared layout keeps its right-hand guide/gain
reserve; this scalar slice draws no unsupported guide/gain controls. Applicable
empty-selection sliders remain visually enabled, with command admission owned by
the domain. Pointer, keyboard and wheel changes reuse native HSlider paint/input;
the former unbound/empty leaf gains no alternate diagnostic editing path.

## Native scalar integration contract

VertexScalarContext owns a checked source target, logical selection, original
ordered expanded frames, spec/limits and stable engine-source detail/preparation
facets. One neutral publisher separates preparation-only context adoption from
semantic focus/selection summaries. Numeric outgoing paint never resets retained
float baselines or the active gesture's captured target list. The original C1
selected-frame cache also survives ordinary numeric updates; native scalar
contexts retain that distinction while the existing overlay may rebuild its own
paint frames. Guide handles and scalars share one selected-ID owner in
GuidePointSelection; the old group-transform cache is removed. A quiet pre-write
Time selection-add seam preserves the original inspector summary timing.

VertexPropertiesEditor owns the shared scalar core, original-configured collision
detector, one no-undo history lease and coalesced Reduce/Refresh/Restore intents.
Begin pins a prepared context in O(1); updates preflight affected identities under
the existing audio gate. Accepted scalar packets mark actual persistent changes
dirty before foreign callbacks. Finish/cancel retain accepted values and commit
no history action. A token is claimed before publication; stale tokens cannot end
or update a successor gesture.

Preparation is deliberately deferred. Down may queue Reduce only; accepted value
queues Refresh only with realtime enabled; release always queues Restore and
Refresh. A queued facade flush exchanges pending state before invoking source
facets. Reduction levels sum as in AsyncUIUpdater: a complete wheel event before
flush has net zero detail and one update, without a Reduce/Restore callback.
An idle key edit executes only the value phase. The sole facade flushes
admitted pending completion when destroyed, since its queued QObject callback will
be removed. Storage retirement discards pending preparation and restores detail
only while the original source remains admitted.

The original Guide inspector never refills its provider Single table, even after
release; independent actual FX output changes while the table stays stale. Native
scalar preparation makes one bounded correction through the existing
GuideCurveGraphicSource::prepareEditedTable at the same original realtime/release
phases. C1 remains unchanged, the discrepancy is recorded in ui-bugs, and native
table tests must compare the existing Single oracle rather than bless stale data.
An unchanged Guide selection uses the existing authored-only refreshBound path;
it does not refill Single or invalidate dependents. This also preserves loaded
empty Guide Bulk-minus-half fallback across no-op controls, rather than silently
switching to the different Single-plus-half fallback. The source facet reports
authored readiness and downstream intent; the neutral owner has no source-family
branch. No bulk bake or new coordinator is introduced.

AuthoringSelection extracts the existing native selected-cube numeric projection
from TimeAuthoringState so focused Time/Guide and the legacy remembered-Time view
share one closest-owner/feedback decision. PresetSession routes focused properties
through that owning product and shares one typed vertex-refresh delivery helper
with existing point editors. It remains orchestration; no scalar math or source
preparation algorithm enters the session.

Accepted scalar values also perform the original quiet selection-box resize,
including realtime-off updates and accepted no-ops. The existing Time/Guide box
helpers and owning selection paint are reused without numeric preparation or a
new summary. Contexts hold a weak publisher-owned callback that expires on source
retirement/destruction, preserving stable engine preparation facets independently
from the short-lived source UI feedback.

## Final responsibility and size review

The scalar owner is 465 cpp / 82 header lines. It owns the relative scalar core,
checked captured context, no-undo history reservation, pending original detail
phases and source-facet dispatch. Its stable collaborators are
VertexPropertyEditing, VertexScalarContext, SessionHistory, MeshLibrary and
AuthoringSelection. Arithmetic/collision/rollback remain in the existing shared
scalar core; source preparation and downstream eligibility remain in source
facets. The Qt projection is 161 cpp / 68 header lines and the painted item is
74 / 40; neither contains domain interaction policy. Shared presentation is
99 / 58 and shared property facts are 56 / 30. The C1 panel decreases from
811 to 706 cpp lines by deleting its layout/paint and inspection policy.

The existing source parents cross the style review threshold: TimePointEditor
750 to 827 cpp lines, GuidePointEditor 807 to 854, PresetSession 1167 to 1192.
They retain their existing semantic gesture composition. Their added responsibility
is literal immutable-context/observer delivery and quiet accepted-value paint
feedback; they do not gain a second scalar algorithm or history state machine.
Time reuses its existing prepared frame/index cache, while GuidePointSelection
now owns selected point IDs for both scalar contexts and group transforms; the
former GuideSelectionTransform ID owner is deleted. Common cube inspection is
extracted from TimeAuthoringState into AuthoringSelection. Session adds one scalar
owner and shared typed vertex-refresh routing; it does not apply scalar math or
prepare curves. These stable source/Session seams remain cohesive here; moving
them into partial-class helpers solely to reduce line counts would not remove a
policy responsibility. The following guide assignment/gain slice must use its
separate domain owner rather than grow these parents into another switchboard.

Review found no new sample/bin/pixel scalar math loops or model snapshots. The
only scalar standard-math check in the new owner validates one finite normalized
control value. The original malformed/unpopulated ComboBox caption state is
translated as a toolkit null fact into the shared predicate, not inferred from
stored channel validity or represented as an assigned Guide resource.

## Verified scalar checkpoint

Ubuntu standalone Debug / GCC 11 / Qt 6.5.3, explicit six-way build. Independent
original C1 and extracted C1 each pass 2 cases / 1,810 assertions; all 36 numeric
capsules and eight inspector PNGs are byte-identical. Native focused controls pass
5 / 13,361, comparing exact stored vertices, logical/expanded order, controls,
authored wave and detail phases against those original capsules. Existing shared
scalar/presentation contracts pass 11 / 45,473; related Time/Guide authoring passes
32 / 32,036. Guide Single freshness is the documented native correction, verified
against the existing Single oracle; no stale C1-table equality is claimed.

Real Qt controls pass six new phases for Time/Guide focus, two movements, retained
baselines, wheel/key scheduling and captured-input retirement/load. Retirement
inside synchronous begin exposed a writable Slider pressed-state gap: the lease
was closed before Qt acquired its grab, but disabled release left pressed true.
The generic cancellation path now consumes the lease and clears native pressed;
the unchanged successor-press assertion passes without a delay. Related source,
Guide level and focused IR slider routes pass 9/7/4 phases. The IR close fixture
now resolves the existing actual Discard guard before asserting window closure;
its cancellation, history and next discrete-input assertions remain strict.

Actual Cello starts, captures and exits cleanly at 1920x1016. Time and Guide panel
crops were reviewed at production size: shared row positions/height, RGB41
background, title and HSlider geometry match the original recipe. Native leaf is
220x208 against the frozen C1 219x211 fixture; the one-pixel width difference
changes scalar width by one pixel, and existing font hinting changes glyph footprint
by one pixel. No compensating transform is introduced. Right-side guide/gain slots
remain reserved for real controls, so whole-panel completion is not claimed.
Numeric fixtures explicitly bypass EQ in both hosts; actual app retains saved EQ.

Evidence: `build/qt-vertex-scalars-integrated/manifest.json`. Native app's no-legacy
presentation boundary passes. Production review and whitespace/hot-loop checks
pass; the architecture audit reports existing V2 size reviews and no new violation.
Clang-tidy is unavailable. Next implementation is described in
`docs/TDD/cycle-v1-vertex-guide-mappings.md`; continue without a scheduling prompt.

Additional original scheduling qualification: the following guide-control trace
proved C1 AsyncUIUpdater retains doRefresh after dispatch, so a later Reduce-only
down can perform an unrelated extra Update. Native scalar/gain owners consume each
pending request once. This bounded scheduling correction is recorded in ui-bugs;
the original first-gesture scalar numeric/phase proof above remains unchanged.
