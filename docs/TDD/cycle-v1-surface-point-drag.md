# Original 3D held point dragging

Status: verified bounded frontend slice; full v1 parity remains incomplete.
Actual Main input, independent C1 semantic/raw products, lifecycle/history,
operation counts and original GL primitive rendering pass. The four cold C1
cases and 249 files remain sealed; a second 249-file settled-source variant
preserves every cold semantic snapshot and supplies equivalent fresh spectral
raw inputs. All reference-context, live-history and replay-timing qualifications
are recorded below, without numeric tolerances. Final model/editor proof is
42 /3,976,661; Main passes 19 at each DPR with zero skips. Detailed source,
fixture and executable receipts and failed exploratory logs are in
build/qt-surface-point-drag-integrated/manifest.json. Marquee and handles remain
the next separate visible slice.

## Visible scope

Enable actual Selector point dragging on Waveform3D and Magnitude/Phase
Spectrum3D, with two held updates, physical completion, one inverse history
action and correct downstream display. Cover Time and Red primary dimensions.
Preserve cached selection bounds, current-hit behavior, inspector focus and
opposite-panel products exactly as the original phases require.

Point dragging precedes five-handle transforms and marquee selection. Connected
selection, creation, Pencil, Axe, extrusion and other topology operations remain
separate slices. Do not dispatch a point drag for an original handle, Reshape or
other action merely because that action is not implemented. Sample spectral
workflows remain unsupported.

## Original authority

- `lib/src/Inter/Interactor.cpp`: `mouseDown`, `mouseDrag`, `doDragVertex`,
  `moveSelectedVerts`, `mouseUp`, `refresh`, `postUpdateMessage` and
  `shouldDoDimensionCheck` own event ordering and preparation intent.
- `Interactor3D` does not override `doDragVertex` or `moveSelectedVerts`. The
  inherited implementation supplies `is3DInteractor() == true` to the shared
  movement core. Its extra drag hook is empty for this workflow.
- `PointListInteraction::{drag,motion,snap,effects}` owns axis priority, grid
  snapping, clamping proposals and phase effects.
- `Mesh2DSelection::prepareMovingFrames`, `MeshSelectionGeometry::linkedTargets`
  and `closestOwner` own ordered frame expansion and owner selection. A plain
  point drag uses the single-current frame lists, not the whole logical
  selection's `selectedFrame` list. Original 3D sliding lines are empty.
- `MeshVertexMovement::apply` already owns both 2D and 3D translation,
  collision/refinement, rollback, alias ordering, last-valid updates and Phase
  normalization. Reuse it unchanged for geometry and numerical decisions.
- `VertexTransformUndo::{start,commitIfPending}` and captured
  `VertexTransformReplay` establish original first-move capture, completion and
  replay effects. Native history remains `VertexCoordinateEdits` and
  `SessionHistory`; it must not reproduce the original full-vertex snapshots.
- `WaveformInter3D` and `SpectrumInter3D` supply limits and unconditional
  physical-release audio enablement. `AsyncUIUpdater` and the existing Updater
  graph own coalesced ReduceDetail, RestoreDetail and global refresh.

## Cached frames and trailing current

Pointer-down prepares frames from the cached hit, performs click selection and
its frame notifications, focuses the inspector, then locates at the physical
down position. The trailing current can therefore differ from the vertex used
to prepare the down frames.

On movement the selection button changes the action to DraggingVertex. Only
when the trailing current is absent from logical selection does C1 add it and
rebuild frames before the movement notification. If that current is already
selected, the original down frames survive. For example, cached A may prepare
the frames while trailing B is current and already selected. Rebuilding from B
at the first movement changes the operation.

Preserve this distinction between frame basis and current vertex. A native
gesture must retain/adopt the exact down-prepared XY, horizontal and all-frame
lists, including ordered aliases and origin/last-valid coordinates. Capture
only those affected facts once at a boundary. Do not reconstruct them from
logical selection or from the trailing hit at every update.

The existing Time point workflow begins frame capture before its trailing
locate and later calls `setCurrent`. A surface implementation must also respect
the click slice's receipt, inspector and history ownership. Characterize whether
frame capture and history activation should be split: C1 starts transform undo
on the first held movement, whereas `MeshPointDrag::begin` currently opens an
empty coordinate batch. Starting a fresh gesture only on movement is insufficient
unless it can adopt the retained down frames.

## Constraints and movement facts

The visible dimensions are primary morph X and Phase Y. X uses the original
primary limits `[0,1]`. Waveform's Phase limit is `[0,1.9999]`; Spectrum uses
`[-FreqMargin,1+FreqMargin]`. Wrapping comes from the actual selected raw source.
The 3D hidden-dimension check is enabled by `dims.numHidden() > 0`.

The shared movement core's 3D branch keeps a moved primary pole at least 0.001
from its opposing pole. Preserve its operation order, including the correction
after the initial proposal; do not add another clamp. Collision refinement can
update and restore both visible coordinates in 3D. The 2D-only follow-up Y
translation must not execute for these surfaces.

Command introduced after a normal down locks X; Shift locks Y, with Command
priority when both are held. Command at down instead selects inherited Reshape,
which is a different original route. Snapping applies to one logically selected
point and uses the matching retained XY origin and actual minor-grid counts.
Capture the original global-modifier versus event-modifier seam used by snapping;
do not replace it with a new input interpretation.

`doDragVertex` and `moveSelectedVerts` do not refresh `finalSelection` or
`selectionCorners`. A dragging release also skips the click/box/corner bounds
block. Record and retain those cached bounds instead of making the handles
follow moving points as an uncharacterized improvement.

## Phase costs and source completion

Before down, hover costs the existing pair lookup and corner query. Settled
owning paths are already prepared. Down retains the established click cost:
selection/owner frame work, the required opposite local display update and the
final pair locate, without canonical DSP or a mesh snapshot.

The first held movement may add current and rebuild affected frames. C1 then
starts `VertexTransformUndo`, copying every mesh Vertex and its owner entries.
Later movements do not repeat that snapshot. Each movement performs the existing
affected-frame work and collision work, with at most the core's eight refinement
iterations. Wrapping normalization visits the current mesh's cubes; this is an
explicit original O(cubes) pass, not a claim that the whole update is O(changed
points). Retain operation counters for each category.

Every `doDragVertex` call emits selectionChanged after the movement, including
zero-motion, clamped and unsuccessful attempts. Preparation intent comes from
the shared candidate result and can differ from net inverse writes. Preserve
first-touch notification before writes when movement adds current to selection.

Changed movement performs the original selected raw update and 3D pair refresh
even with realtime graphics off. Active realtime operation also requests the
existing coalesced global graph and first-move detail reduction. Inactive sources
use their local/opposite path. Capture actual sync/UI stage counts before fixing
the precise native completion callbacks; the 3D inspector's callbacks alone do
not establish the point-drag policy. No second preparation coordinator is allowed.

After DraggingVertex, mouse-up skips click-style selected-frame rebuilding,
focus notification and bounds refresh. It commits the transform, calls the
unconditional 3D audio-enablement hook, then performs the original detail/global
completion. It does not adopt a new geometry position from release coordinates.
C1 commit copies the full vertex collection again; native commits one composed
coordinate inverse. Net-zero history and accumulated refresh intent remain
separate facts. Quiet capture loss retains accepted edits and completes their
required source effects without inventing the physical audio-enablement event.
That quiet behavior is the native lifecycle contract from the earlier authored
editors; qualify it separately from the recorded physical C1 up oracle.

## Native reuse and stable ownership

`MeshPointDrag` is the existing shared native gesture for Time and Envelope. It
cannot be reused unchanged: its motion and movement context hardcode Y limits
`[0,1]`, and its movement context hardcodes `is3D=false`. Replace those constants
with explicit source facts, preserving all existing callers' defaults. Reuse its
preflight, packet adoption and semantic inverse. Add only the narrow retained
initial-frame contract required by the original down/trailing-current sequence.
Do not create a second 3D movement algorithm.

`SurfacePointSelection` owns selection and inspector identity;
`SurfaceSelectionFrames` owns the original frame/box facts; `SurfaceAuthoring`
owns composition/linkage. Keep movement receipt/effect orchestration in a small
collaborator around `MeshPointDrag` if adding it would mix gesture ownership into
the existing click owner. Source facts and refresh callbacks belong with the
existing Time/Spectrum source services. No family switch belongs in shared
movement or history code.

Retain captured LayerTarget, expected mesh and checked storage-index lookups.
Adopt every affected write packet before publication, including normalization
writes outside the initial frame set. Preserve admission through own prepared
gaps, retire before destructive source changes, and reject stale physical up.
Existing quiet detach callbacks retire only removed borrowed frames. Inspector
source identity must remain distinct from the opposite view sharing the group.

Baseline sizes at proposal: MeshPointDrag 117h/273cpp, SurfacePointSelection
110h/353cpp, SurfaceSelectionFrames 58h/115cpp, SurfaceScalarSources 19h/90cpp,
MeshVertexMovement 53h/232cpp. Review responsibilities and removed hardcoded
decision sites after implementation. The stable end state has one movement
algorithm, one coordinate inverse, narrow source facts and toolkit event/paint
translation. No copied C1 movement or preparation body may remain in Qt.

## Pre-implementation boundary review

Retain the actual down-frame vectors through a borrowed MovingFrames view; do
not copy into a private drag cache and leave SurfaceSelectionFrames lastValid
stale. A captureRetained/captured boundary can retain checked frames and start/
previous coordinates without opening history. The first update performs first-
touch selection/frame notification, then activates the existing coordinate batch
before writes. Existing eager Time/Envelope begin behavior remains unchanged.
Finish/abandon of a captured-only click must never end another history gesture.
Keep VertexCoordinateEdits alive for the source owner's full lifetime: its
history actions reference it and its destructor clears session history.

Separate snapping's global modifier fact from event modifiers used for drag
axis locking. Supply 3D/Y-limit/dimension-check facts with existing defaults;
keep the correction/refinement and normalization algorithms unchanged.

A drag's own preparation invalidates paint readiness. Existing surface input
currently requires settled/admitted for every held receipt and would terminate
itself on that gap. New press/hover keep their settlement checks; a captured drag
uses checked binding/source epoch. Durable inverse replay keeps LayerTarget/
index/expected-pointer checks independently of that live epoch. Finish accepted
work before tool/save/source transitions where foreign publication is allowed;
keep the existing pre-detach/destruction hooks quiet and revoke before freeing
borrowed frames. Source primary/dimension changes must not reinterpret a live
captured delta or recreate the history owner.

Opposite coordinate paint prefers its retained frames, reading current vertex
values. Rebuilding those frames during raw adoption can change aliases, nearest
owners and point order. Separate raw geometry/depth adoption from frame prep;
SurfaceAuthoring supplies the original retain phase for opposite local updates.
Preserve its current slots and cached bounds. Index maps also need no rebuild
for coordinate-only publications with unchanged storage identity.

Do not copy existing Time movement effect orchestration. C1 queues reduction
on the first movement event after writes but before sync refresh, then consumes
it at the async pump. Its sync raw/pairs are therefore still unreduced. Active
RT1 queues canonical refresh; active RT0 does not; inactive additionally updates
the opposite local display with no movement canonical refresh. Release intent,
net inverse writes and recorded history are separate: a real legacy transform
history entry independently queues its source Update, even when inactive/RT0.
Shared refresh/coalescing extraction must retain these actual phase distinctions.
The original trace gate remains the authority for exact sync/UI counts.

## Independent original gate and completion

Reuse `Support/OriginalSurfaceFixture.h`; add separate drag fixtures, environment
variables and trace names so the sealed click/overlay datasets remain unchanged.
Archive the committed authorities, fixture and executable provenance before
production changes, then seal exact first/repeat outputs.

Start with Time/Red Waveform and Magnitude/Phase: real cached down, two held
updates, physical up, UI settlement, undo and redo under RT0/1. Bound additional
routes to distinct contracts: trailing current already selected versus first-touch
add; modifier changes after down; actual grid snap; clamped/no-op movement;
collision/refinement; wrapping and linked aliases. Use loaded real geometry and
fixed accepted recipes established by actual execution, without disabling
collision or constructing an oracle from the new port.

Record all six values, topology/owners, current IDs, all ordered frame lists,
origins/last-valid coordinates, logical selection, cached bounds/corners/pivots,
notification order, raw and owning paint, detail flags, actual sync/UI stage work,
copy/serialization counters and durable history. Qualify unobservable direct
method counts separately from Updateable wrapper hooks. Preserve prior Delay
history through the complete transform/undo/redo sequence.

Native proof must reproduce those literal facts, then cover quiet focus/tool/load
retirement, successor capture and stale release. Count first-move capture,
per-update frame/collision/normalization work and resource preparation while
scaling unrelated data. No mesh clone, Vertex owner snapshot or serialization is
allowed on native live updates. Actual Main input needs two held moves and fresh
frames at normal/minimum sizes and DPR1/2. Verify selected paint, retained bounds,
opposite views and inspector behavior, then run click/hover, Time/Envelope drag,
inspector and history regressions. Refactor/style review, truthful TDD evidence
and a coherent commit complete this slice; handles remain the next explicit task.

## Provisional observations

The first real recipes move both times under all four configurations and RT0/1,
with collision enabled and prior Delay history kept separate. Sync wrapper hooks
remain zero although raw products change; direct performUpdate work cannot be
inferred from those wrapper counters. After the UI pump Time-source edits run
Time/Env/FFT/FX, while spectral edits retain zero Time work. Original whole-Vertex
copy counts grow at first movement; native must keep the affected-field inverse.

Undo restores original mesh values while C1 retains the moved lastValid frame
coordinates, cached bounds and inspector readout until another selection event.
For WaveTime RT1 the selected Phase returns to 0.481264650821686 while the
inspector stays 0.504629135131836. This is a recorded original behavior/possible UI
defect, not permission to reconstruct frame bases during raw/history adoption.
Receipt: c1-first/wave-time-plain-rt1-{down-ui,move2-ui,undo-ui}.drag.json in
build/qt-surface-point-drag-integrated. Decide and qualify any inspector correction
explicitly instead of silently weakening the independent original assertions.
The older AsyncUIUpdater sticky-refresh correction is already documented in
ui-bugs.md and the scalar/Guide designs; no separate backend fix is prerequisite.


## Shared source effects and publication boundary

`MeshInteractionRefresh` owns the original raw→local→eligibility/queue sequence
and active versus inactive refresh branch. C1 retains virtual child dispatch;
native callbacks certify continuation after each foreign operation. The original
boolean flags remain borrowed only for this checked synchronous sequence.
`AsyncUIUpdateIntent` owns detail-level accumulation and refresh requests. C1
keeps its original callback ordering and sticky refresh flag; native takes each
request once, the already documented correction. Qt schedules the native pump;
no JUCE UI tree or second preparation coordinator is created.

`SurfacePointDrag` composes the existing coordinate gesture with these source
effects. `SurfacePointSelection` retains inspector/frame identity and checked
input epoch. `SurfaceAuthoring` supplies source/opposite preparation and session
publication. Coordinate-only opposite adoption explicitly retains frames, current
slots, bounds and scalar identity; its durable target factory captures only the
library binding/index/expected vertex, independently of live source readiness.
Point movement math, collision/refinement and wrap normalization remain unchanged.

Initial exploratory raw mismatches exposed a missing production projection in
the native fixture: C1's primary-axis switch includes Playback, which seeds all
three graphical source roles. The isolated surface fixture omitted Playback.
The dedicated drag fixture now composes the real KeyboardPanelModel and
PlaybackModel and executes the normal primary-axis round trip. All initial and
movement raw numbers must match exactly; no manual reference seed or tolerance
is accepted. Supplemental C1 configuration evidence records all 72 phase rows
in surface-point-drag-original-source-config.log, with its fixture source receipt
archived separately. The test point reader also uses the original shared Buffer
projection and the live Spectrum source facade for synchronous raw checks.


## Refactor and ownership review during integration

The original 3D owner remains a composition: SurfacePointSelection owns frame/
inspector identity and the input epoch; SurfacePointDrag owns the checked held
receipt, stable coordinate inverse and source completion. Shared MeshPointDrag
owns frame capture and packet adoption; MeshVertexMovement owns all movement
math. MeshInteractionRefresh and AsyncUIUpdateIntent own reused source sequence
and pending intent. Toolkit models schedule the pump and own physical capture.
A successor event retires an event continuation without discarding accepted
canonical work whose captured source epoch still admits it. Durable replay
publishes its captured binding's canonical effect even when another layer is
shown, without selecting that old layer or rebuilding the successor raw source.

TimePointEditor grows from 1,177 to 1,191 lines only by literal delegation and the
existing adoption branch; PreparedMeshSelection owns the new retain/capture
policy. No new gesture, preparation or eligibility state machine was added to
that large owner. Interactor's existing 1,707 lines become 1,717 while deleting
both original refresh sequence bodies into the shared core. The new surface
collaborators remain below the size triggers. Production diff/line sizes and
the V2 audit are recorded under build/surface-point-drag-*; V2 findings are
pre-existing unrelated review triggers, not additions in this v1 slice.


C1 exposes prior Undo availability while a transform is held. The established
native SessionHistory deliberately disables replay during an active coordinate
transaction. Held phases assert that native guard; post-release availability,
prior Delay preservation and both complete inverse/replay sequences remain
strict. This is a qualified control-availability difference, not a geometry,
source-product or history-content tolerance.


Native inverse replay follows the established Time/Envelope source protocol:
accepted inverse values prepare their owning local products synchronously,
then canonical work coalesces at the UI pump. C1's ResponsiveUndoableAction
keeps the old raw/pair product until that pump. Native replay mesh, frame,
current, inspector and history assertions retain the literal synchronous C1
phase; raw/paint compare exactly to its independently frozen settled phase.
This is an explicit publication-timing qualification, without modifying any
original trace or introducing a float tolerance.


## Original retained Scratch source context

The bounded source probe resolves the remaining initial spectral ULP mismatch:
all twelve paired roles have identical canonical grid float bytes, actual grid
counts (314), primary operands and fresh lookup values. On Time, C1 retains
Magnitude raw time 0.761342763900757 and Phase 0.968161523342133 from the preceding
Red-axis lookup, while its own freshly settled lookups are 0.761342704296112 and
0.968161463737488, exactly native. This is C1 primary-switch callback ordering,
not a different interpolation algorithm, width, epsilon or DSP product.
`source-context-comparison.json` records hashes and operands. Native retains its
existing settle-before-seed contract. A separately recorded original reference
invokes the real PlaybackPanel::doPostCallback once after canonical settlement
for equivalent fresh raw inputs. Cold original249 mesh/frame/selection/inspector/
history facts remain the interaction oracle; only spectral raw/paint products
use that explicitly qualified settled-source reference. No production flag,
manual number override, copied interpolation or tolerance is introduced.


## Final engineering loop

The implementation reuses the original frame/movement/constraint cores and
shares source refresh/coalescing with C1. Refactor review keeps gesture receipt,
frame/inspector identity, source policy and toolkit scheduling in separate
collaborators; no whole-mesh/owner snapshot or serialization is added to native
movement. Source/callback reentry retains accepted canonical work, while quiet
retirement invokes no source callbacks. The actual selector layer switch keeps
one inverse and rejects old releases; captured-layer replay refreshes its original
binding without selecting or modifying the displayed successor.

Touched production files were reread against the style guide, measured, audited
and checked for scalar standard math in hot loops. The only scalar isfinite
occurrences are existing outer control validation. Focused clang-tidy findings
(const-reference parameters/names and nodiscard continuations) were corrected.
No vendor/JUCE generated code changed. Pruned the temporary C1 configuration
case and native grid dump after archiving their source/executable receipts;
kept the concise production-composition fixture and semantic regression cases.
