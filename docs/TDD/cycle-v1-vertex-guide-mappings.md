# Cycle v1 Vertex Properties guide assignments and gains

Status: implemented bounded Time/Guide inspector slice. The preceding scalar
slice is committed as `3fbdc52a`.
The independent original assignment/gain baseline passes three cases / 5,211
assertions; executable, sources, 70 numeric payloads and five PNGs are frozen at
`build/qt-vertex-guides-integrated/original-baseline.json`. Shared extraction and
C1 delegation, native ownership and routed UI are implemented for focused Time
and Guide contexts. Full frontend parity remains incomplete.

Before expanding Session composition, introduce `VertexInspector` to own the
scalar and guide services and their four source-observer callbacks. It performs
one live closest-owner inspection through the scalar summary and supplies that
owning result to the guide summary, inside one existing history operation scope.
This deletes `PresetSession::connectScalarContexts` and keeps Session as service
composition/routing. The coordinator owns no mutation, rendering, selection or
history algorithm; each command service remains cohesive. Contexts retain owning
gain-owner pointers and checked owner indices, so begin pins the immutable product
in O(1) and prepared re-admission cannot lose targets or reset gain baselines.

## Visible scope and authority

Complete the five guide selector/gain pairs beside Red, Blue, Phase, Amp and Curve,
plus the bottom component-curve pair. Use the already shared
`VertexPropertiesPresentation::Layout::{guideRects,gainRects}`; Time in these arrays
means the component row, not the top scalar Time row. Keep the six scalar rows and
all original slots unchanged. Time mesh selections support these controls. Focused
Guide points retain their real role: all six assignment/gain pairs are inapplicable
under `VertexPropertySpec::pointList()`, including the component pair.

Authorities are `VertexPropertiesPanel::comboBoxChanged`, `gainChanged`,
`updateComboBoxes`, `updateSliderValues`, `refreshValueBoxesFromSelected`,
`updateSliderProperties` and `getSourceDestDimensionIds`, together with
`GuideCurveAssignment::{performDelegate,undoDelegate,doPostUpdateCheck}` in
`lib/src/Inter/UndoableActions.cpp`. `VertCube::guideCurveAt`,
`guideCurveGainAt`, `guideCurveAbsGain` and `Vertex::setMaxSharpness` remain the
storage/DSP authorities. Do not copy their transfer or interpolation math.

## Exact original facts

- Selector ID 1 is the blank/null row, storing channel -1. Existing Guide channels
  are listed in library order with labels `1..count` and IDs `2..count+1`.
  All existing channels are listed; the original menu does not filter by activation
  or provider readiness. Empty selection refuses assignment and restores null.
- Pair applicability comes from the shared spec. Gain widgets are enabled by
  applicability even when no guide is assigned; the mutation/refresh gate additionally
  requires that pair's displayed selector ID to be nonnull. Guide point contexts
  disable both kinds of widget. The component UI uses `ampVsPhaseApplicable`.
- Displayed mappings come from the first selected point's **first owner** through
  the existing `VertexPropertySpec::inspectSelection`. Conflicting later selected
  owners are not a mixed-value display. Gain baselines instead come from the closest
  owner of the first selected point, the same original owner used for cube feedback.
  These reads intentionally have different policies.
- Empty selection displays gain .5 without changing the retained previousGain
  baselines. Only a nonempty selection clears gain baselines to zero, then samples
  the one closest cube if present. A nonempty unowned Guide
  selection can consequently show zero in its disabled knobs. Do not synthesize a
  mean of all selected owners or silently normalize the disabled display.
- Knobs have continuous [0,1] range, constructor/middle-reset .5, gray .4, no value
  text, original `KnobPresentation::dragSensitivity`, and original StringFunction
  display `(2*v-1)*30 dB`. Existing cube component gain defaults belong to VertCube;
  they must not be replaced by the knob's reset value.
- Hint axis pairs are component Amp-versus-Phase, Red/Blue Phase-versus-that-axis,
  and the other three source dimensions versus Time. Put this small row fact beside
  the existing shared presentation/spec, not in QML.

Assignment gathers **all owners of every logical selected point**, in selected and
owner-array order, retaining duplicate cube aliases and each original mapping.
Perform writes that channel. For the component row only, if every corner Curve is
at most .01, perform sets all eight corners to maximum sharpness. Null assignment
uses the same component check. Do not deduplicate owners or restrict assignment to
the current selected corner.

Gain changes visit each logical selected point's **first owner only**, retaining
aliases. Each visit adds the requested double control value minus the retained
float previousGain to that cube's current float gain, then applies the original
float [0,1] clamp. Multiple selected points sharing one first owner therefore apply
the offset repeatedly. previousGain is updated from every control value, even when
assignment/applicability prevents mutation. Preserve narrowing and update order;
do not recompute a mean or baseline after each numeric prepare.

## History, refresh and original omissions to characterize

Assignment is **undoable**, unlike the scalar controls and gain controls.
`EditWatcher::addAction(...,true)` creates a transaction. The action's asynchronous
phase calls the captured source Update, then `MeshLibrary::layerChanged(Guide,-1)`;
the latter rebuilds the existing dependency index once. Undo/redo repeats that
phase. It does not prepare a new Guide table: the source's mapping changed, not the
Guide resource. Keep one canonical source request and one dependency rebuild, with
no fabricated Guide-content edit that would prepare the current Guide again.

Two source-identified omissions require an actual-C1 baseline before extraction:

1. `NamedUndoableAction::perform` assumes its first mutation was already applied and
   calls only performExtra. `comboBoxChanged` does not apply GuideCurveAssignment
   before recording it. Initial choice therefore schedules refresh/history without
   writing mappings; the first redo is the first delegate application.
2. The existing inverse restores mappings only. It does not restore component Curve
   values changed by maximum-sharpness initialization.

The authorized native command applies the shared assignment packet before history
adoption and includes its actual corner Curve changes in the inverse. These are
bounded functional corrections, not preserved original behavior. C1 retains its
initial missing application and mapping-only inverse, delegated to the same core's
mapping capture/restore primitives; its panel/action must not retain duplicate
mutation loops. Do not alter NamedUndoableAction or other clients to make that
legacy wrapper behave like the corrected native owner. No mesh snapshot is needed.

Gain is **no-undo** and currently omits dirty marking. Preserve no-undo and retain
unrelated history; mark actual persistent gain writes dirty before callbacks in
the native owner, as with scalar controls. Its phases differ from scalar phases:

- Enabled down always queues Reduce, independently of realtime or mesh activation.
- Each enabled value event invokes `postUpdateMessage`: synchronous authored raw
  update and local repaint, then canonical refresh only when the original current
  mesh active/realtime/extra-condition gate allows it. It does this even for an
  accepted equal/no-selection value event while the displayed mapping is nonnull.
- Enabled end queues Restore and canonical Update unconditionally through the
  existing AsyncUIUpdater. Summed wheel down/end must retain original coalescing.
  Disabled/null events update the retained previous control but request no work.

The actual original fixture establishes an additional scheduling bug:
AsyncUIUpdater::handleAsyncUpdate never clears doRefresh. After the first release,
the second gesture's drained Down consequently performs both raw/canonical Update
at realtime off and on, despite that event only requesting Reduce. The first Down
is Reduce-only. This stale latch is not an extra gain mutation or a source DSP
policy. Leave C1's updater unchanged and record its observed work separately.

Native consumes each pending refresh once, matching the committed scalar owner.
The shared gain core emits only the current event's Reduce/raw/Restore requests;
the native owner exchanges its existing small pending state before dispatch.
Second Down therefore remains detail-only rather than repeating the stale prior
canonical request. This intentional scheduling correction needs no general phase
framework, source DSP change or new coordinator. Compare all meaningful event
phases and exact output, while explicitly recording that omitted second-Down
original work. Finish independent wheel/key/reset characterization before wiring.
Do not make Guide table fills or bulk preparation part of gain editing.

## Shared boundary and ownership

Introduce a narrow `lib/src/Inter/VertexGuideEditing.{h,cpp}` using logical selected
points, spec applicability, closest-owner facts and checked cube identities. It
owns summary/baseline and exact gain writes plus a quiet ordered assignment packet.
The packet owns only affected cube mapping values and affected corner
Curve deltas; reuse `VertexValueBatch` for those ordered vertex writes. Apply/inverse
preflight every captured identity before the first write. Neither packet retains a
mesh owner, UI component, Session, codec or entire mesh snapshot.

C1's existing action becomes the thin history/async adapter around that packet;
the original panel delegates owner collection, mapping/gain arithmetic, baseline
summary and row eligibility. Native uses the same quiet core behind a cohesive
`VertexGuideEdits` owner beside the scalar owner, not inside QML or an expanded
scalar switchboard. The owner captures the focused layer/expected mesh and checked
affected points/cubes; source facets retain local preparation, detail and canonical
eligibility. Extend the existing immutable scalar-context/publication boundary only
with the required owning guide facts/quiet facets, without copying selection policy.

Capture source LayerTarget plus expected cube/index identities. A destination menu
choice captures that Guide slot's generation/stamp, or explicit null, so a held menu
cannot retarget after Guide removal/reindex/load. Validate under audio then model
gates. Current selection is required for new input; mapping history replays its
durable original source without requiring that source to remain selected. Retire
held controls before topology/preview/load boundaries, retaining accepted no-undo
gain values. Never stamp the whole mesh for a field edit.

The existing dependency rebuild is authoritative. A narrow typed routing cause
analogous to ScratchRoute may be needed to distinguish changed assignments from
Guide resource content: it must call that same rebuild once and carry the edited
source for canonical routing. Both frontends delegate it; do not add a second
dependency algorithm or coordinator. Reacquire live facts after notifications and
drop postwork on retired document identity.

## Costs, deletion targets and proof

Original focus/selection summary reads logical points plus one closest owner and
six gain fields. Mapping capture is O(a), where a counts all selected owner entries;
original apply/inverse additionally performs one mesh cube membership search per
entry, O(a*c). The dependency rebuild at discrete assignment/undo/redo scans existing
source cubes by the mature library contract. It is not pointer-movement work.

Gain down/end are O(1) in selected/domain size. A value event is O(k) first-owner
visits, including aliases, plus its required local raw render; canonical DSP only
follows the original eligibility/queued phase. No pointer update rebuilds dependency
indexes, scans unrelated meshes, copies a Mesh, serializes, or fills Guide tables.
Checked index maps may be built alongside the existing required selected geometry
publication; do not add a complete mesh scan to down. Persistent history is O(a)
mapping writes plus at most eight Curve points per affected component cube.

Delete replaced collection/arithmetic from `comboBoxChanged`, `gainChanged`, the
gain portion of `updateSliderValues`, menu ID/row facts in `updateComboBoxes` and
`getSourceDestDimensionIds`, and the mutation bodies of GuideCurveAssignment.
Reuse existing shared layout/palette/Knob renderer/indexed ComboBox rendering;
toolkit code submits facts and captures targets. Current panel is 706 cpp lines;
this slice should remove its domain mutation responsibilities rather than grow it.

Before switching C1, record actual Time row + component assignment/clear/undo/redo,
aliased first-owner gain two-update/down/end traces at realtime off/on, exact cube
mappings/gains/all corner values, raw output/dependency counts/history/dirty state,
and focused Guide inapplicability. Native/shared proof must cover the same order,
two inverse replays, destination/source retirement, no-undo gain preserving Delay
history, and counts unchanged when unrelated Guide/history/mesh content grows.
Routed Qt proof must choose real channels, turn a real gain twice, show the original
component pair and disabled Guide context, then save/reopen the actual changes.

## Shared implementation checkpoint

`VertexGuideEditing` is 207 cpp / 85 header lines. `gainEvent(Phase,dimension,
control,GainContext)` owns the original ordered first-owner offset/clamp and
baseline advance on Value/Down/End, returning only current-event Reduce/raw/Restore
facts. Empty summary returns display .5 without changing those float baselines;
nonempty summary uses the existing single closest-owner gain product. Its channel
array is optional: empty selection requests a null-channel display, hidden mesh
selection requests first-owner channels, and a nonempty point-list summary requests
no channel update, matching C1's early hidden-dimension return. Source
detail/preparation and canonical eligibility remain host facets. The core owns no
toolkit, history, library dependency rebuild or resource preparation.

`assign(mesh,orderedMappings,channel,dimension)` returns an already-applied ordered
packet. Each step records its actual before/after mapping and captures actual
`Vertex::setMaxSharpness` changes into the existing VertexValueBatch. Shared-corner
and repeated-cube effects therefore occur in the original live order. Forward and
inverse replay roll back an applied prefix on an expected-value conflict. Native
hosts preflight all captured cube/corner identities before calling it. C1's
GuideCurveAssignment retains its legacy initial omission and mapping-only inverse
through the same core's capture/restore primitives; NamedUndoableAction is unchanged.

The panel delegates owner collection, gain mutation, gain summaries, choice IDs,
axis hints and knob facts. Per-widget previousGain and its setter are deleted;
the original C1 panel decreases from 706 to 636 cpp lines. UndoableActions decreases
from 382 to 346 cpp lines. Shared presentation is now 146 cpp / 92 header lines,
with the existing layout unchanged and literal original indexed/compact choice,
gray .4 knob, .5 reset and StringFunction dB facts added. Domain mutation is not
moved into that presentation. The new core and action retain only affected-field
data; they perform no Mesh copy or serialization.

The new 244-line shared test file has three cohesive cases: two gain updates with
first-owner aliases, exact retained float/empty baselines and current-event cost;
ordered component assignment with shared corners, two inverse replays, atomic
conflict rollback and legacy mapping-only restoration; original menu/hint/formatter
facts. The shared guide/property suite now passes six cases / 419 assertions. Root owns
configuration/build and frozen C1 comparison. The only new scalar standard-math
call validates one control value; no sample/bin/pixel math loop is introduced.

## Native integration responsibility review

VertexInspector is now 65 cpp / 32 header lines and owns both command services,
source-observer composition, one-summary ordering and save/retirement completion.
It uses the existing SessionHistory operation scope for atomic semantic delivery.
PresetSession deletes connectScalarContexts and decreases 1192 to 1186 cpp lines;
it retains typed refresh routing and service lifetime, with no guide mutation.
VertexGuideEdits is 710 cpp / 97 header lines: captured menu/gesture admission,
quiet core invocation, affected-field history and explicit raw/canonical dispatch.
Weak action targets retire only their own history row when the service or referenced
resource is gone, preserving unrelated Delay entries. Live field conflicts still
reject atomic packet replay without writes. The native adapter consumes that
unreplayable row: JUCE would otherwise clear every unrelated entry on a false
action result. This also preserves later no-undo scalar Curve edits; the next
Delay undo remains available, with no new history framework. The shared
assignment is held once by the adopted action and immediate publication, rather than copying a Mesh or durable DSP state.

Time context assembly builds a cube-index map alongside its existing vertex map
only when binding changes. It captures ordered checked owner/corner facts and a
literal gain-owner pointer product. Gain begin pins that immutable context in O(1);
movement checks/writes only first-owner aliases. Prepared-only re-admission adopts
new targets without resetting baselines. Link-only frame expansion also preserves
the inspector's original baselines. Source facets reuse prepareBoundEdit and the
original active/realtime eligibility; assignment quietly invokes the existing
library dependency rebuild once and publishes an explicit source refresh. No Guide
content notification, Single refill, bulk bake or new notification cause is needed.


## Verified visible checkpoint

All six original guide selector/gain pairs now occupy their shared slots, including
the bottom component pair. Actual Time choices mutate all original owner aliases;
component choices adopt the complete shared inverse. Gain writes retain first-owner
alias order, double request/float baseline narrowing, no undo and native dirty
marking. Focused Guide points show the real disabled pairs and retain original
nonempty display state; empty selection clears channels and displays .5 without
resetting baselines. Scalars retain their original semantic summary timing.

Guide membership publishes channel-list changes at its prepared boundary, after
recording the outer refresh and before raw listeners. It refreshes only selector
facts, completes accepted gain work, and retires captured input without rebasing
its floats. Completion retains its original down intent even if removal makes the
new selector null. A fresh null-channel gesture updates only view/baseline in O(1),
with no cube/vertex preflight, writes, DSP or history. This avoids stale channel
text, dropped deferred accepted work and unintended null-channel mutation. No new
Guide table fill or dependency algorithm is added.

One ParameterEditScope replaces the old slider's lease/serial body and also serves
managed gain knobs. Scope consumes a lease before callbacks, clears toolkit pointer
state and checks immutable tokens; default effect controls preserve their transport.
Real original wheel units reuse HSliderInput; idle key/reset are value-only and
equal endpoint keys emit no callback. Popup rows use the shared original ellipse
tick and opaque black stripes. Indexed text now uses shared SDK base font height
at small sizes, while retaining explicit font overrides and compact's original
12px cap. C1 delegates those numeric facts; no QML compensation is introduced.

Ubuntu standalone Debug / GCC 11 / Qt 6.5.3, explicit --parallel 6: independent and
extracted C1 each pass 3 cases / 5,211 assertions. All 70 numeric payloads, 70 phase
reports and five inspector PNGs are byte-identical. Shared guide/property contracts
pass 6 / 419; focused native guide + membership contracts pass 13 / 40,921, including
exact original two-gesture gain payloads and corrected full assignment inverses.
Related scalar/Time/Guide authoring passes 36 / 45,330. Rendering passes 6 / 614,
including actual C1 small-height font metrics. Native original-table freshness and
operation-count proof remain separate from UI observer counts.

The real Qt guide route passes five phases: pointer and keyboard choices,
assignment/clear/undo/redo, two gain movements, wheel/key/reset, full preset Save
and reopen, disabled display retention, open menu across unrelated updates, and
held menu/knob rejection after resource removal or document replacement. Scalar
regression passes six phases; source/Guide-level/IR/Delay routes pass 9/7/4/7.
Actual Cello captures/exits cleanly at 1920x1016; default, edited, disabled and open
black striped popup crops were reviewed at production size. Native app's no-legacy
presentation boundary passes. Native font AA remains the explicit exception; no
whole-window pixel identity is claimed. Numeric references bypass EQ in both hosts;
the actual app retains saved EQ.

Evidence: `build/qt-vertex-guides-integrated/manifest.json`. Whitespace, production
diff/size and hot-loop checks pass. Architecture audit records existing V2 size
reviews; clang-tidy is unavailable. Next visible slice is Time cumulative marquee,
selection box/grip and five working handles, per
`docs/TDD/cycle-v1-time-selection-transform.md`; its independent C1 fixture is saved
but has not yet been built or characterized. Continue the implementation train.
