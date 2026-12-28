# Spectrum2D Curve reshape

Status: implemented and verified for this bounded Curve slice. The independent
original gate was sealed after point dragging and before changing native
production. This does not complete Spectrum authoring or the frontend.
This bounded slice covers existing Magnitude/Phase meshes through real near-curve
or Ctrl/Command Selector input, two movements and physical completion. Point
dragging, scalar controls and existing paint remain the established collaborators;
Create/Delete, Pencil, marquee/five handles and sample/DrawWave input stay separate.

## Authority and numerical reuse

SpectrumInter2D has no reshape override or extra drag hook. Its inherited
Interactor/Interactor2D implementation is authoritative. PointListInteraction owns
selector precedence; MeshSelectionGeometry::curveProximity owns seven-pixel
curve proximity independently of the eight-pixel vertex-hit test. A cached box
or handle keeps precedence over reshape. Do not replace this classification with
nearest frequency or enable unsupported actions as point-drag fallbacks.

Down converts/clamps the pointer and sets start, prepares the original frames
from cached hover, classifies the intent, focuses the inspector and performs its
trailing locate. Capture the resulting checked vertex/cube/intercept for the
gesture. The frame basis prepared before trailing locate is a different fact.
Later held movement does not run another nearest-hit search or retarget the
written corner. Each event advances lastMouse from the previous input before
inversion; physical up does not adopt its event coordinates.

Interactor2D::doReshapeCurve delegates all numeric work to CurveReshapeStrategy:
live frame selection uses current intercept plus padding, or the existing
nearest-Phase fallback for an absent intercept; control Y and Curve scale are
read from the current prepared snapshot on every movement. A valid frame sets
LoweredRes, replaces logical selection with current, prepares selected/moving
frames and clears the final selection box. Ordered linked targets come from
getVerticesToMove/shared linkedTargets. sharpnessDelta and applyDelta retain
the original arithmetic, clipping, alias order and atomic rollback.

The independently queried live scale corner uses the original adjusted
interaction morph and current world pointer. Its hidden-axis compensation reads
raw owner morph, including original smoothing current/target behavior and all
Time/Red/Blue link facts. Spectrum scratches interaction Time using its assigned
Scratch channel; do not use raw Time or prepared waveform interpolation as a
substitute. Capture actual getDragMovementScale and near-corner results rather
than forcing the live scale corner to differ from the fixed written corner.
No Phase movement, collision, normalization or point-drag inverse belongs here.

## Source phases, no-write attempts and history

Reuse the established SpectrumGraphicSource bound-role update and source effects.
Raw/local refresh retains the original graphical morph, seeds and current
Spect/Phase binding. Detail uses the existing ViewStage-dependent spectral-role
dispatch, not Time's stage assumptions. Active realtime changes request the
single canonical coordinator; inactive/local/opposite eligibility stays with
MeshInteractionRefresh/SurfaceEditEffects and existing source callbacks. No new
dependency scan, rasterizer or preparation coordinator is permitted.

Valid-frame clamp/no-change is observable: selection/frame reset and LoweredRes
can occur with no Curve writes. A first realtime attempt can queue Reduce while
no Update or Restore follows; record the actual defined flags and callbacks.
Preparation intent, lowered detail and accumulated earlier changes are separate
facts. Direct performUpdate bypasses Updateable pre-hooks, so hook zero does not
prove zero raw work. Compare owning raw products plus actual native counters.

Physical up invokes SpectrumGraphicSource::completeSelectionRelease before
generic release effects. Cello Phase0 has five cubes and naturally exercises the
existing sparse audio-enablement hook. No reshape transform action is started;
prior Delay history must remain independently reversible while authored Curve
values survive its replay. Original C1 does not mark dirty for these no-undo
writes. Native should preserve the established Guide/Time/Envelope correction:
actual persistent writes mark modified without an invented Curve history row.
Keep that correction explicit in numeric/history comparisons.

## Native ownership and deletions

Reuse CurveReshapeGesture for checked no-undo lifetime, previous/start Y and
actual write intent. Supply shared linked targets, live frame/scale facts and the
existing Spectrum source completion boundary. Keep one checked resolver for
target/mesh/epoch/current-domain qualification and reuse the durable point-index
factory for all target preflights. No native numeric recipe is missing.

The point-drag checkpoint measures SpectrumPointSelection834cpp/119h,
SpectrumPointDrag95cpp/64h, SurfaceEditEffects236cpp/101h,
CurveReshapeGesture91cpp/85h and SpectrumOverlayModel314cpp/107h. Do not append
another full gesture/effects bundle to the selection parent. Compose the quiet
Curve child below it and share the existing source-effect owner/callbacks.
Introduce one stable SpectrumEditGestures composition in place of the parent's
SpectrumPointDrag member. The composition owns one VertexCoordinateEdits, one
SurfaceEditEffects, an injected SpectrumPointDrag child and CurveReshapeGesture.
SpectrumPointDrag borrows the coordinate editor and effects instead of owning
them. Its three retained moving buffers stay with the point child and also serve
the parent's explicit moving-frame preparation during a Curve attempt. Neither
gesture nor a source/domain change reconstructs the composition or coordinate
editor, so earlier point inverse rows retain their stable owner. Future group
receipts borrow those same editors inside this composition; they do not consume
a second replay target or add another effect owner.

This is bounded routing between two semantic receipts of one Spectrum domain.
The parent retains its single resolver, source callbacks, current hit, logical
selection, selectedFrame/context, focus, viewport feedback and owning paint.
The new composition owns receipt selection and common finish/flush/replay only;
it does not classify pointer hits, repeat source admission or introduce a generic
cross-domain interaction framework. Do not simulate Curve through a point
receipt or pass a fake point Context into the Curve path.

The reviewed receipt API is:

```cpp
using FrameAccepted =
        std::function<std::optional<CurveReshapeGesture::MovingTargets>(Vertex*)>;

SpectrumEditGestures(SessionHistory&, Settings&, const Dimensions&);
bool capturePoint(MeshPointDrag::Binding, const Mesh2DSelection::Current& trailing,
                  const MeshPointDrag::Context&, SurfaceEditEffects::Source,
                  const std::function<bool()>& captureCurrent);
bool captureCurve(CurveReshapeGesture::Target, VertCube* fixedCube, float startY,
                  SurfaceEditEffects::Source,
                  const std::function<bool()>& captureCurrent);
MeshPointDrag::Movement movePoint(const MeshPointDrag::Context&,
                                 const std::function<bool()>& firstTouch);
CurveReshapeGesture::Movement moveCurve(float pointerY, float verticalZoom,
        const Rasterization::SnapshotView&, const FrameAccepted&);
bool refreshMovement(const MeshPointDrag::Movement&);
bool refreshMovement(const CurveReshapeGesture::Movement&);
bool finish(const std::function<bool()>& physicalUp = {});
bool pointClick() const;
void abandonQuiet();
void flushPending();
bool prepareReplay(SurfaceEditEffects::Source,
                   const std::function<void(const MeshLibrary::LayerTarget&)>&);
```

The composition also forwards explicit moving-frame preparation, the existing
read-only frame view, captured/pending state, point counts and Curve write counts.
Separate movePoint/moveCurve entry points keep their actual input facts visible;
tiny parent dispatch chooses the captured child. Source-effect refresh overloads
only translate actual movement facts into the one shared SurfaceEditEffects.
They must not repeat active/realtime/reduction/restoration decisions.

pointClick is true only for a captured point receipt without held movement.
Interactor::mouseUp reconstructs frames/focus/bounds for ClickSelecting,
BoxSelecting and DraggingCorner; ReshapingCurve skips that reconstruction even
when no movement occurred. A generic `!moved` condition would incorrectly turn a
zero-movement Curve release into a point click. Shared finish ends/commits the
actual numeric receipt, invokes the sparse physical hook, then runs source
effects. Curve supplies recorded=false and never creates an inverse row. Normal
quiet completion omits that hook and flushes accepted effects while the captured
binding is still legal. Genuine retirement/destruction fences effects and drops
both receipts without foreign preparation/publication.

### Checked frame acceptance before Curve writes

The existing value-based CurveReshapeGesture::update combines frame lookup and
writes. Add one provider-based overload using FrameAccepted. It resolves the
fixed target and queries the live frame once, then invokes the checked provider
only for a valid frame. The provider replaces logical selection with the fixed
current, prepares the moving/selected frames and scalar context, notifies
selection, clears cached bounds and rechecks receipt/source/history ownership.
Only then does it obtain fresh ordered linked targets and drag scale and return
MovingTargets; nullopt aborts before any write. The core preflights the returned
targets and reuses its existing sharpnessDelta/applyDelta arithmetic and atomic
rollback. Tool/load reentry after the first notification must return nullopt
before the core accesses the retired gesture again.

The valid frame's controlY/scaleY remains the snapshot captured before that
notification, as in C1. The linked-target and scale queries occur after it:
CurveReshapeStrategy::movementScale receives the actual current world pointer,
adjusted interaction morph, viewport, raw positioner getters and live link facts.
That independently chosen scale corner does not retarget the fixed written
vertex/cube/intercept. Keep the old value overload behavior for Time, Envelope
and Guide by sharing the internal frame/apply mechanics without a second frame
lookup or new target-array copy. Preserve their existing preflight semantics.

Expose the core's actual persisted loweredDetail in Movement. Completion retains
its existing target/changed/loweredDetail facts; release refresh eligibility is
expressed separately by SurfaceEditEffects::Completion::refreshRequested. A valid clamped attempt still accepts the
selection/frame phase and lowers detail without writes. A missing frame omits
selection notifications but keeps any earlier lowered state and cumulative
effects; callers must not infer these facts from changed or rebuild a second
lower/detail state machine. The first selection callback retains the existing
recursive audio exclusion used by the mature point/Time paths. Raw/local,
opposite, detail and canonical effects stay outside that numeric exclusion.

### Measured deletion and responsibility targets

The checkpoint's SpectrumPointDrag constructor (cpp7-12) creates the editor and
effects, and header59-60 contains their owning members. Delete those ownership
sites and inject the stable composition's two collaborators. Move its
prepareReplay implementation (cpp67-73) and flushPending/pending forwarding
(cpp82/85) to the composition; there is one takeReplayedTarget call and one
shared effect flush/replay owner. Keep point frame/context construction and
SurfacePointDrag delegation unchanged. This should remove roughly 20-30 lines
from the 95/64 point companion rather than add a second lifecycle bundle.

Review the new composition at roughly 150-200cpp/90-110h. The parent should
replace its current point-only capture/move/finish/flush/replay forwarding with
composition dispatch, adding only the Curve intent/capture and checked selection
provider. Do not append a full Curve numeric/effects body to the 834-line owner
or move it into an arbitrary Helpers/partial-Impl file. Record actual after sizes,
remaining parent responsibilities and source admission/effect decision sites;
size estimates alone are not acceptance evidence. Remove any duplicated effect
or replay ownership before claiming the composition complete.

Delete the current rejection of an actual Reshape selector intent and replace
it with checked delegation. The existing common AuthoredPointInputItem remains
the physical capture owner; no new Qt capture/key state machine is needed.
Preserve admission through an own prepared gap, including a completing receipt,
without making new presses admit unsettled products. Source/domain/load/preview
retirement and save/tool completion must cover both gesture kinds. Quiet capture
loss retains accepted values and finishes their source effects without inventing
the physical sparse-up hook. Old callbacks/up events cannot close a successor.
Escape behavior should follow the inherited C1 selection/action route, not
Guide inverse cancellation; record any missing original evidence before claiming
that lifecycle branch complete.

## Costs and independent original gate

Down retains existing intercept/viewable/corner lookup and affected frame/focus
work. Movement costs the original live frame lookup, fixed cube-corner/hidden-axis
query and O(linked targets) writes/frame notifications, plus explicitly required
local rendering. Nearest-intercept fallback is O(intercepts) only on its mature
fallback branch. No movement hit search, whole-mesh copy, serialization, collider
setup or normalization pass is added. Commit has no coordinate snapshot/inverse;
it performs the existing physical hook and required source effects only. Scale
unrelated layers/history in native operation-count proof without changing the
affected source product.

Use new TestSpectrumCurveReshape.cpp and the frozen
Support/OriginalSpectrumTrace.h unchanged. Dedicated
CYCLE_SPECTRUM_RESHAPE_ORIGINAL_DIR / CYCLE_SPECTRUM_RESHAPE_EVIDENCE_DIR select
unchanged authored .bin and .selection.bin products plus a small .reshape.bin
sidecar of actual frame/scale/fixed/live target facts, current/last/start pointer,
four frame lists, raw/adjusted/graphical morph and available intent/detail flags.
Sidecar frame, live scale-corner and getDragMovementScale values are observations
of the phase-current source after the event and any declared UI drain. They are
not necessarily the frame/scale inputs consumed before that event's refresh.
Interactor::getMorphPosition aliases the raw owner; the new sidecar's third morph
role reads the actual selected Spect/Phase graphical rasterizer instead. The
unchanged shared writer's legacy morph field retains its existing owner meaning.
The existing renderer writer captures literal original paint; no synthetic
QPainter or copied Curve formula is an oracle. Original and evidence paths are
separate, with exact repeat comparison and sealed source/executable provenance.
Action/lastMouse bookkeeping and unexposed direct-call counts stay qualified C1
diagnostics; do not add native shadow getters solely to populate those fields.

The V2 sidecar's opposite-view cache references contain an explicit
StorageObservation (Null=0, CurrentMesh=1, ForeignCache=2) and a current-mesh
ordinal only for CurrentMesh (-1 otherwise). The first original gate exposed a
retained Magnitude pointer
in the opposite 3D current cache after switching to Phase. Both modeChanged
variants update products without clearing that cache. Observe membership by
pointer comparison only: never dereference a foreign alias, alter original
interaction state, or require native identity parity for this unadmitted legacy
cache. Opposite frame order and owning origin/lastValid values remain captured;
their vertex references use the same encoding. Written targets, live scale
targets and all current-view frame IDs retain strict storage admission.

Two cohesive cases avoid a full mode/entry/link/realtime cross product:

1. Real Cello Magnitude near-curve/linked and Phase Ctrl/Command/unlinked, each
   realtime0/1, two movements and release. Compare every supported numeric/paint
   phase, retained current and ordered linked targets; unchanged non-Curve fields,
   no new history and original dirty policy are explicit.
2. Magnitude Ctrl/Command with prior real Delay history, plus Phase near-curve
   outward clamp. All forty saved Phase0 vertices have Curve1 and its five cubes
   retain Red/key Guide9 with the other axes, including Curve, unassigned. Clamp
   therefore requires no setup mutation or fake geometry. Both clamped movements
   must retain a real valid frame; their actual
   write intent and preparation/detail phases are captured, not guessed.

After certification, native tests must match both movements and source effects,
prove no inverse row and the bounded dirty correction, preserve prior point and
parameter history, and cover capture loss/source/reentry retirement. Actual Main
must route two movements, show original near-hover width/cursor and retain source
output after completion. Refactor/style/cost checks and a coherent commit precede
any implemented status; this design alone does not close Spectrum authoring.

## Implementation and responsibility review

Independent review found one stable coordinate editor and one source-effect owner
in SpectrumEditGestures (128 cpp / 64 header lines). Point ownership/replay/flush sites were deleted:
SpectrumPointDrag shrinks 95/64→84/59. CurveReshapeGesture grows 91/85→130/107 shares frame
and apply mechanics while preserving the existing value overload's preflight
order. SurfaceEditEffects (236/102) only renames its completion eligibility fact to
refreshRequested; this distinguishes physical release refresh from actual writes.

SpectrumPointSelection grows 834/119→904/121 remains above the composition review trigger.
Its responsibilities are one durable source resolver, cached/current/selected
state, owning paint/scalar frames, checked notifications and input routing. Stable
collaborators own numeric Curve/point receipts, inverse ownership, effect policy,
hit geometry and source preparation. The 70-line cpp growth adds checked Curve
frame acceptance and fact assembly plus explicit two-kind dispatch; it contains
no Curve formula, linked-target traversal or effect eligibility decision. Future
group receipts must borrow the same composition, rather than grow another local
editor/effects bundle. No generic cross-domain switchboard or arbitrary partial
Impl was introduced.

The Qt projection queues the existing effect flush for an actual pending receipt,
including valid clamped Reduce-only attempts that publish no canonical work. It
rechecks QPointer after publication; this adds neither a coordinator nor a raw/DSP
pass. Same-binding owning redraws preserve the receipt, while new input still
requires prepared settlement.

## Verified checkpoint

The original gate passed 9 cases: first 203,598 / repeat 204,030 assertions, including
seven unchanged prior Spectrum cases. All 48 new phases repeat 144 files byte for
byte. The accepted fixture/shared writer hashes remain exact; the rejected V1
opposite-cache recorder, its partial data and GDB diagnosis are explicitly
retained as rejected evidence. No C1 production algorithm changed.

The first native combined Curve/point matrix passed 13 cases / 8,381,613 assertions,
zero skips. Seven new Curve cases cover six original recipes, ordered selection
callbacks, physical/quiet/source/tool/load completion, first-frame reentry before
any write, prior real point and Delay inverses, and unrelated Guide/history work.
The broader run passed 93/94 cases and 17,693,905 assertions. Its one existing Guide
comparison omitted a reference environment; corrected focused Guide checks pass
2 cases / 557,623 with zero skips. This is separate corrected evidence, not a claim the
first broad command had no skips. Existing Time/Guide/Envelope Curve numeric and
lifecycle paths are included.

Actual Main passes 6 Qt phases including setup/cleanup at each DPR 1/2. Four rows
cover both spectral domains, near/Command entry, normal/minimum layouts, original
hover width/cursor, two held updates, stable token/hit-search count, Curve-only
writes, unchanged Time stages, no inverse row and release elsewhere. Captures
were reviewed at production size; owning point/rail/curve paint remains visible.
The existing Spectrum selection/inspector/Guide Main fixture passes 9; focused
Time Curve passes 6 and Envelope Curve/marker/retirement passes 5. Guide Curve
Main results are recorded in the linked manifest. Existing renderer checks pass
9 cases / 409 assertions with no skips, using the original surface trace directory. The historical
temporary Qt pipeline-cache warning remains qualified in ui-bugs.md.

The actual app loads Cello, starts audio, captures 1920×1016 and exits 0. The Guide
panel and original darker effect titles remain visible. Eleven NoLegacyPresentation
boundaries pass. Authoritative style/hot-loop review and scoped diff-check pass.
Targeted clang-tidy reports the relocated existing early-return-loop suggestion
and untouched locateLinked value parameter; no numeric/lifecycle defect was found.
The V2 audit reports 22 existing triggers in 560 files; no V2 production is in this
slice. Independent composition and reentrancy reviews are clear.

Evidence: build/qt-spectrum-curve-reshape-integrated/manifest.json and linked logs,
frozen source/executable receipts, captures, sizes and slice-file list. Native
no-undo dirty correction, phase-current sidecar observations and foreign opposite
cache qualification remain explicit above. Escape/global selection-key behavior
has no new Spectrum-specific original gate here; complete that application/group
route in the next slice rather than infer it from Guide behavior. Next: Spectrum
marquee/five handles and literal right-clear, then remaining authoring workflows.
