# Cycle v1 Time Pencil in Qt Quick

Status: Edit and Create implemented and verified; full frontend parity remains incomplete.
 Active branch: `integration/cycle-v1-qt-quick`.

## Visible scope and authority

Restore the original Pencil strokes on the authored Time waveform. Deliver Edit
first, followed by fitted Create range replacement as a separate complete slice.
Do not accept Create input until its original replacement behavior is available.

The authority is `Interactor::mouseDown/doDragPaintTool/doMouseUpPencil` and
`Interactor2D::commitPath`, with the actual Waveform interactor's overrides.
`PencilInteraction` already owns button precedence, bounded path smoothing and
raw endpoint append. `Panel::drawPencilPath` and `PencilPathPresentation` own the
path preview. Numeric hidden Edit must move from its original body into a shared
core used by C1 and Qt; no second interpolation or corner/link algorithm.

Hidden Edit considers the final two path positions, swaps reversed endpoints,
visits prepared intercepts in order, includes both segment ends and uses the
original `Resampling::lerp`. Repeated X retains that helper's defined behavior;
the sibling free-point Pencil's repeated-X early return is not Time policy.
Each intercept subtracts its prepared Y, then adds/clips that difference to the
original closest corner's linked targets in their original order, including
aliases. It performs no collision check. A touched cube requests preparation
even if clipping leaves equal values. Selection and final-box policy must come
from independent original event sequences, not assumptions from Guide editing.

## Ownership and boundary

C1 retains toolkit events, existing source locks, update routing and original
history roles. A concrete native Time Pencil child owns its captured stroke,
path publication and coordinate inverse. TimePointEditor coordinates admission,
tokens and preparation; it must not absorb the numeric loop or stroke mechanics.
Qt model/item code translates pointers and immutable paint products only.

The shared numeric Edit product is ordered scalar writes. Existing
`VertexValueBatch` and a child-owned `VertexCoordinateEdits` supply checked application,
adoption, rollback and one gesture inverse. Reuse their target binding and
retirement rules. Do not introduce whole-Mesh snapshots or a new history owner.
Capture loss retains accepted Edit values as the existing input contract does;
source replacement retires access before old ownership is destroyed. Callbacks
remain outside numeric mutation locks, with operation/source checks afterward.

The shared `PencilInteraction::hiddenEdit` boundary borrows intercepts, path,
dimensions, adjusted morph, raw pointer, viewport and Y limits. C1 supplies its
existing virtual linked-target expansion; native supplies the same shared
`MeshSelectionGeometry::linkedTargets`. It returns touched intent separately
from an already-applied ordered packet and visit counts. Batch interpolation
uses the existing exact `Resampling::lerp` Buffer overload; only sequential
alias-dependent target writes remain scalar. Failed packet capture restores all
earlier writes before returning failure. The parent never sees interpolation or
corner-selection policy. The hidden numeric contract lives in the separate
`HiddenPencilEdit` unit, keeping the widely included path/button helper free of
mesh-selection dependencies.

## Cost and proof

Original press starts coordinate history; the native press may capture an empty
batch and lazily include touched points. Each movement smooths a path of at most
2048 points and scans the prepared intercepts plus affected linked corners. It
must not copy mesh/graph state, serialize, fit, collide, scan unrelated layers or
prepare durable resources. Normal release appends the last drag's raw endpoint
(the original ignores release-event coordinates), applies its segment
and records one inverse. Immutable local path publication may copy the bounded
path, as the original preview visits that path. Preparation retains original
active/realtime/first-movement and release intent.

Freeze original source, executable and ordered event capsules before extracting
production behavior. Cover at least two movements, release, undo/redo, reverse
and repeated-X segments, linked targets, clipping/equal values and both realtime
modes. Native tests compare original numeric and prepared facts, actual phase
work and operation counts. Routed Qt sequences and a production-size app capture
must demonstrate the visible tool/stroke. Existing creation/deletion/Guide
contracts remain relevant regressions; established widget proof matrices do not.

Original proof at `bbe5e132`: two cases pass 2168 assertions, including both
realtime modes, full-linked and reverse-unlinked two-move strokes, release,
one action's undo/redo and a vertical segment missing all intercepts. All 37
owning capsules repeat byte-for-byte in the independent frozen executable
(2279 assertions with comparison enabled), without assertions or resource leaks.
Source, executable and capsule hashes:
`build/qt-time-pencil-edit-integrated/original-provenance.json`; logs:
`build/time-pencil-edit-original-baseline.log` and
`build/time-pencil-edit-original-repeat.log`. Integrated verification passes; see the scoped results below.

Responsibility review: TimePencil owns only captured path, quiet coordinate
history adoption and immutable path publication. TimePointEditor retains source
admission, event routing and preparation/notification orchestration; it receives
movement/completion receipts rather than numeric details. PresetSession settles
the active Time input before its existing Guide tool-selection route changes the
global tool. Model/QML code projects separate button-availability facts so the
unimplemented Create action is never advertised. Shared path capture also
replaces GuidePencil's identical coordinate-copy loop. No second renderer,
interpolator, topology plan, history service or publication coordinator is added.

Size review: Interactor2D shrinks 364→328 lines. TimePointEditor grows 993→1100;
its new lines route Pencil receipts alongside existing gestures, with numeric
mechanics in the 105-line shared unit and 144-line native child. PresetSession
grows 1186→1205, crossing the review threshold. Its added method is deliberately
cohesive session orchestration: finish the Time owner, check the existing
operation lifetime, then delegate tool choice to the existing Guide/tool owner.
It adds no eligibility, preparation or transaction algorithm. The existing
TimeAuthoringState extraction owns metadata/resolution (the earlier refactor wish
in `refactors.md`); do not move it back into this method. Further domain workflows
continue behind their source editors. The oversized session's existing
save/source-membership/observer orchestration needs a separate focused composition
review before adding policy to those bodies, rather than using this tool handoff
as justification for a larger adapter.

## Separate Create contract and deletion targets

Create uses AutoModeller once at completion, then removes cubes with overlapping
cross-sections in the half-open fitted phase range. It removes only corners
which originally had one owner, a different policy from keyboard erase. Recipes
borrow the same original prepared intercept snapshot while removed cubes remain
alive; normalize the evolving live mesh after each append. Appended fitted cubes
retain original order and bypass sorted insertion and collision testing.

Before implementing Create, design one atomic owning replacement inverse using
the existing removal/insertion/value storage, including conflict rollback and
the original equal-count preparation role. Do not ship a vector of independent
actions or restore the old whole-Mesh history capture. Delete the replaced C1
hidden Edit and Create bodies when each shared core is integrated. Keep the
free-point/Guide branch unchanged unless a concrete shared boundary requires a
small behavior-preserving adaptation.

### Create extraction contract

Before production changes, freeze seeded real C1 Create events and fitted output,
including forward/reverse input, two held moves, different release coordinates,
both realtime settings, the two original preparation roles and repeated undo/redo.
An isolated opt-in probe will confirm the suspected single-cube/one-intercept
construction failure. Do not mix an original crash into the successful oracle or
substitute a guessed cube recipe.

`MeshCubeRemovalPlan::range` will own the original half-open overlap and
originally-sole-owner corner policy. Existing `MeshCubeRemoval` supplies storage
and shared owner-edge ownership. A concrete `MeshCubeReplacement` retains the
optional removal plus ordered insertion deltas, including each insertion's
already-applied normalization. Undo runs insertions backward then restores
removal; redo runs forward. Failed replay restores its completed prefix before
any publication. No temporary Mesh clone or per-point history action.

Keep C1's small fitted-point loop, virtual `addNewCube` dispatch and existing
history roles. Both callers already share point construction, per-append
normalization and insertion storage; their short loops orchestrate those cores
rather than duplicate numeric policy. C1's raw range-detach method consumes both
cube and originally-sole-owner point IDs from the shared planner, deleting its
old eligibility body while retaining existing storage/callback ordering. Do not
scan the full vertex list when the plan removes no points; that would increase
C1's no-op cost. Native compaction has a vertex pass only when required.

The native owning composite is a new numeric storage utility, independent of
source admission and history. C1 pointer-vector history ownership remains an
explicit backend deficiency, not a prerequisite to the visible Qt workflow.
Moving it to a scoped recorder would also require changing genuine V2 Envelope
insertion/refresh and held legacy rendering lifetimes; that broader migration is
outside this slice. Preserve base `adjustAddedLine` and custom `addNewCube` hooks
unchanged. C1 WavePitch's recursive creation is an existing unsupported seam, not
a working Time recipe. AutoModellerInteractor continues to use the same range
planner through its original method; its zero-hidden IR clients retain their
point-list path. The deletion target here is duplicated numeric eligibility,
not all legacy history or custom editor storage.

The native TimePencil child owns Create path capture and one fitter invocation.
TimePointMembership records the concrete composite through its existing action
host; completion reports topology change to the parent's existing route.
Capture the prepared SnapshotView by value before foreign retirement callbacks
and retain it through every append. Close the old Create reservation/path before
that callback so the source owner can retire selection; guard the captured input
token afterward so a reentrant successor is not cleared. Revalidate the captured
source before every later storage access. Capture loss discards an uncommitted
Create path without fitting.

Storage differences need explicit evidence: legacy range erase leaves removed
owners on surviving shared points until later `Mesh::validate`, whereas the
owning removal delta retires affected edges immediately. Keep exact coordinate,
ordering and prepared-data comparisons; record any earlier owner cleanup as a
bounded ownership correction instead of weakening the oracle or retaining
dangling edges. Original pointer-vector history can also leak absent resources;
confirm and record actual diagnostics before claiming either defect.

Create baseline at `cc5c3056` is frozen: normal2 cases/8715 assertions and
37 payloads, repeated exactly twice (8826 assertions with byte comparison).
Forward strokes fit7 points; the original reversed stroke fits1024, which the
port must preserve. C1 teardown reports15 leaked VertCube objects; its legacy
history ownership remains deferred and is recorded in `ui-bugs.md`.

The corrected real single-cube probe selects the appended empty Time layer,
creates its first cube, verifies one prepared intercept and then replaces its
range. It asserts at MeshCubeConstruction.cpp179 but returns normally: the
removed cube remains in the vector's backing slot despite size0, so the invalid
front read happens to recover the old retained object. Both resulting payloads
repeat exactly. The shared constructor now returns a success flag and uses that
exact prepared cube for this ordinary 2D case, retaining live-front precedence
for subsequent appends. Missing sources and the distinct 3D outer/helper-view
case reject before access; no unrelated view is guessed. Native removal owns
the retained source through construction. This bounded correction must preserve
the two original numeric payloads while removing the invalid access. Provenance:
`build/qt-time-pencil-create-integrated/original-provenance.json`; probe logs:
`build/time-pencil-create-original-single-fixed.log` and
`build/time-pencil-create-original-single-repeat.log`.

Strict seeded Create parity uses the concrete TimePencil + real
TimePointMembership/storage + local SessionHistory over a real repository,
followed by the actual raw/canonical preparation cores. PrivateRead seeds the
owned fitter with713 and reads that same fitter's result/RNG; no second fit or
PIMPL/test-only production API is introduced. Unseeded native-model and routed
Qt sequences separately prove real event admission, source publication, history,
save/load and retirement. These are complementary proof boundaries; concrete
numeric proof alone does not establish the integrated UI.

## Verified Edit slice

The final Ubuntu Standalone Debug build passes with GCC11, Qt6.5.3 and explicit
`--parallel 6`. The C1 delegation preserves all37 frozen payloads exactly
(2 cases/2279 assertions). Native4 cases/1,065,456 assertions compare34 applicable
event records and verify exact geometry/order/owners, raw/canonical values,
morph/seeds/detail, owning path, dirty/history and retained raw pointer. Live sync
checks compare geometry; prepared/canonical values are checked after settlement.
The source's synchronous `performUpdate` bypasses update listeners, so listener
counts are not misreported as actual numeric preparation counts.

The native sequences include two movement updates, release, undo/redo, both
realtime settings, reverse/unlinked input, a repeated-X no-op, saved right-button
mapping, focus/capture loss, preview/load retirement and global tool switching.
Growing unrelated Guides0→12 while retaining prior Delay history leaves numeric,
path and coordinate work unchanged. No Mesh/serialization/Guide preparation is
introduced. Four shared cases/1900 assertions retain ordered aliases, clipping,
touched/no-op intent, inverse replay, rollback and existing path/lerp contracts.
The copied scalar oracle was removed; independent C1 captures are the full
numeric/link authority.

The related native60 cases/45,655 assertions pass. Routed Time checks cover
realtime-off/on strokes plus focus/load retirement (5 phases including setup and
cleanup); the affected Guide Pencil/tool routes also pass5 phases. Existing
input capture and scene-graph path submission are reused. Production-size images
show the blue raw-pointer tail and orange smoothed path over the real authored
Time curve; the1920x1016 main app exits0 without runtime assertions. Both native
no-legacy binary checks pass. Evidence and hashes:
`build/qt-time-pencil-edit-integrated/manifest.json`. Architecture audit passes;
modified hot loops contain no scalar std math; `git diff --check` passes.
`clang-tidy` is unavailable on this host.

Final refactor/style review confirms that only the native child and shared
numeric unit own new stroke mechanics. The parent reuses its existing bound
source check before release, and original History effects remain the sole
history-publication policy. The session's small tool handoff owns cross-editor
settlement, while tool/button precedence stays in AuthoringToolState and
PencilInteraction. Fitted Create and all other unimplemented workflows remain
explicitly outside this verified Edit slice.

## Verified Create slice

The final Ubuntu Standalone Debug build uses GCC11/Qt6.5.3 and explicit
`--parallel 6`. All37 original normal Create payloads and2 sole-cube payloads
remain byte-identical after shared extraction/correction. The C1 normal run
passes2 cases/8826 assertions; the sole-cube run passes1 case/31 assertions with
the invalid-front assertion removed. C1 still reports its separately documented
15+1 legacy leaked cubes. Those runs establish numeric parity, not a claim that
legacy history ownership is repaired.

Native6 cases/1,538,002 assertions cover31 applicable seeded event records at the
concrete fitter/storage boundary and actual unseeded model sequences. They prove
original fitter order/Curve/RNG, quiet movement, one inverse with two undo/redo
cycles, exact raw/canonical/morph data, no fitting during replay, zero-span and
capture-loss rejection, sole-cube recovery, saving/loading and a real preset
replacement which starts a successor during retirement. Unrelated Guides0→12
leave range/normalization/creation counts unchanged. No Mesh/serialization/Guide
preparation is added to the stroke. Source publication uses the existing
coordinator; the numeric proof invokes the existing preparation cores directly.

A late no-undo Phase edit reproduced loss of older Delay history because JUCE
clears its manager on a false action result. The shared membership host now
consumes only an unchanged, inapplicable row after preflight or atomic rollback,
following existing Guide-assignment policy. The real-slider regression fails
before the correction and passes56 assertions afterward: data/order,
raw/canonical/bound preparation stay unchanged across ignored undo/redo, dirty
state remains, and the older Delay undo still works. No history framework changed.

Related native64 cases/1,111,113 assertions, shared12 cases/3215 assertions and
sealed Envelope5 cases/3978 assertions pass. Routed Qt checks pass11 phases,
including both realtime settings, Create/Edit, focus/load retirement, ordinary
creation and delete-all recovery. The two no-legacy binary checks pass. The
production1920x1016 app exits0 and production-size images show actual path and
fitted authored/processed curves. Evidence manifest:
`build/qt-time-pencil-create-integrated/manifest.json`.

The behavior-working refactor/style review keeps policy below orchestration:
range eligibility lives once in MeshCubeRemovalPlan; C1 still requires successful
cube detach before consuming the plan's point IDs in original corner order.
MeshCubeReplacement114cpp/47h owns only ordered storage stages. TimePencil grows
144→203cpp (107h) with related Create/Edit capture and fitting; Membership grows
264→386cpp with source admission/history and small calls into the shared recipe
cores. TimePointEditor grows1100→1123cpp, adding only receipt/callback/token/lock
orchestration. No domain math entered its parent or toolkit projections.
MeshCubeConstruction grows206→214cpp for the bounded success/source guard.
Interactor1749→1751cpp remains oversized but adds only that shared result check;
its input/selection/render policies and collaborators are unchanged. No new
algorithm or responsibility is placed there. Further behavioral growth still
requires the existing focused decomposition review.

Modified hot loops add no scalar std math. Architecture audit and diff/style
checks pass; clang-tidy is unavailable. All duplicated range eligibility and
Edit-only native input restrictions are removed. Legacy pointer-history cleanup
and sample/WavePitch behavior remain explicitly outside this bounded frontend
slice; neither is approximated by Qt controls.

## Focused Time authoring-tool keys

Status: implemented and verified. Original `KeyboardInputHandler` binds plain
4 to Selector and 5 to Pencil through `AuthoringToolState`. Guide already routes
these commands; Time's focused Qt item does not. Reuse
`PresetSession::selectAuthoringTool` unchanged: it settles Time input through its
existing capture-loss policy, then Guide through its existing completion policy,
and changes the shared tool owner. Same-tool requests remain no-ops. Create
capture loss discards its path; accepted Edit/point movement retains its inverse.

The adapter translates only Qt key/modifier facts. `PointInputAdapter` shares
that mapping between Time and Guide; Time model projects the selected tool
from its domain product and delegate the command to the session. No new command
coordinator, numeric recipe, or history owner is needed. A key callback can
synchronously replace the source/model or begin successor input; Qt may release
only the unchanged binding/capture identity it held before dispatch. Text fields
keep their input because the canvas handles keys only with active focus.

Cost: idle and same-tool keys perform O(1) metadata work with no topology scans,
mesh/sample copies, DSP preparation or history entry. Active settlement uses the
existing gesture owner's cost, independent of unrelated source data. Tests
exercise both tool directions, same-tool held input, accepted Edit/point history,
quiet Create abandonment, stale release, callback successor/rebinding, text focus
and operation counters. The duplicate Guide key mapping is replaced by the
shared Qt mapping; no C1 behavior body is replaced in this transport-only slice.


Verified evidence: three native cases / 244 assertions cover shared metadata,
quiet idle commands, same-tool capture, two-move point/Edit settlement, existing
Delay undo, facade destruction, Create abandonment and successor input. The 24
related Time cases pass 2,606,218 assertions using the captured Pencil baselines.
Time's 10 routed Qt phases cover both realtime settings, complete held gestures,
successor capture, modifiers and actual Save filename digits. Guide's 5 phases
cover its existing Pencil/history/filename contracts and a new middle successor.
That new regression fails on the old binary: null edit model/token could not
identify a new middle capture, so outer key cleanup cancelled it. The existing
middle serial now fences that cleanup; the same sequence retains its capture,
changes the viewport on movement and releases without document history.

Refactor/style review: tool selection remains in PresetSession/AuthoringToolState;
the shared adapter only maps Qt keys and modifiers. TimePointEditor grows
1123→1124 cpp lines solely to publish that selected-tool fact; its existing
large composition boundary gains no policy or algorithm. Time model grows
356→370 cpp lines (114 header), delegating to the same session collaborator as
Guide; input items are 340/343 cpp lines and the shared adapter 110. No new
math or hot loops are introduced. Architecture audit and diff checks pass;
clang-tidy is unavailable. Ubuntu Standalone Debug builds the app/model/Qt tests,
the current app's no-legacy boundary passes, and the 1920×1016 real Cello app
captures/exits without runtime diagnostics. Production-size toolbar states were
visually reviewed. Evidence: `build/qt-time-tool-keys-integrated/manifest.json`.
