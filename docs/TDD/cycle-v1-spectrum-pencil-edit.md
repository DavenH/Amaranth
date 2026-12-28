# Spectrum2D Pencil Edit

Status: implemented and verified for Pencil Edit in Magnitude and Phase.
Fitted Create remains gated and is the next visible slice. The full frontend
remains incomplete.

## Visible slice and authority

Enable original Pencil Edit strokes on Magnitude and Phase Spectrum2D, including
owning path feedback, two movement events, the unsmoothed final endpoint, release
elsewhere, affected-coordinate undo/redo and quiet/source retirement. Use the
existing Selector/Pencil toolbar and focus-safe 4/5 keys. SelectWithRight changes
the edit button through PencilInteraction::action. Fitted Create, point/cube
creation/deletion, sample/DrawWave and other topology remain separate and gated.

Original authority is Interactor::mouseDown/mouseDrag/mouseUp,
doDragPaintTool/doMouseUpPencil and Interactor2D::doExtraMouseDrag/commitPath.
SpectrumInter2D overrides none of that Pencil arithmetic. The existing shared
PencilInteraction owns button choice, 2048-point smoothing and raw endpoint;
HiddenPencilEdit owns prepared-intercept gathering, interpolation, closest corner,
ordered linked-target writes and rollback. PencilPathPresentation and the existing
Qt SelectionOverlayItem own the path product/paint. MeshPencil already composes these
cores for hidden-dimensional strokes; its Y limits match Spectrum [0,1].

Reuse the numeric implementations unchanged. The Qt boundary translates physical
events, checked source/storage receipts, ownership and render lifecycle only.
No copied interpolation, path smoothing, nearest corner, fitted curve, topology,
collision or history algorithm belongs here.

## Ownership and stable end state

Add one long-lived MeshPencil child to SpectrumEditGestures, sharing its existing
VertexCoordinateEdits and SurfaceEditEffects with point/Curve/group gestures.
MeshPencil needs a narrow injected-coordinate-editor constructor; preserve owned
construction for existing Time/Envelope callers. A second Spectrum inverse or
replay consumer is not acceptable. The common editor outlives every child. The composition borrows the existing
audio write lock: final endpoint math/commit runs under that lock, which is
released before physical/source callbacks. Movement retains its existing numeric
lock scope. No audio-thread allocation or toolkit lifecycle moves into the core.

Spectrum supplies its checked binding/target factory, real prepared snapshot,
adjusted interaction morph, viewport and current link facts. Reuse the existing
source resolver and source-effects route. Down retains original cached frames,
selection/focus and trailing locate without synthesizing a selection. Pencil
movement and up must not run point first-touch or click frame reconstruction.
Expose the owning path through the existing point overlay product and compose
the existing SelectionOverlayItem in Spectrum2DCanvas; no new painter is needed.

The selection parent is 1,033 cpp lines after group completion. Review its concrete
source, inspector, presentation and physical-input responsibilities before adding
Pencil routing. A cohesive extraction must remove an owned responsibility and its
state from the parent, retain checked callback/epoch ownership, and reduce the
original file materially. Do not move the same callback switchboard into a helper
or add another mutually exclusive source family. Record exact baseline/after,
collaborators and deletion targets before production changes.

## Prepared-view extraction boundary

The original parent baseline is 1,033/127 cpp/header lines. PreparedMeshSelection
remains its one cache and precedes SpectrumEditGestures in member order; a new
SpectrumAuthoredView borrows both cache and the composition's SelectionGesture.
Order cache → gestures → view keeps borrowed frames alive during cleanup. Moving
the cache inside the view would create a lifetime dependency cycle.

SpectrumAuthoredView owns Product/revisions, owning point/box/depth/path products,
MeshDepthLineSource dependencies and retained pointer/view facts. It owns no
GraphicSource preparation, admission/ready flag, source epoch, input token
validation, inspector observer, history or foreign completed callback. Its token
is a copied paint fact. Parent supplies the one bindingChanged decision and
admitted/display/command availability facts; quiet geometry adoption reports
geometry/selection/retention/link changes. Parent retains retire → admit → quiet
cache adoption → frame/context callback ordering and prepared-gap checks.

Replace EnvelopeSelectionView with MeshSelectionView, used by both real clients;
delete the old files. Supply literal dimensions and range, explicit world/Alt
and cursor visibility/boxing facts. Envelope retains [0,sqrt2], physical Alt and
boxing; Spectrum supplies dynamic frequency limits, snap Alt and its existing
false boxing cursor fact. Source validity and display validity remain separate.
Spectrum's opposite locate changes its located-world position without overwriting
the physical feedback receipt. Preserve that distinct state. Literal reset
operations also preserve each current caller's selection-interior feedback.
No source-family switch or admission policy belongs in this neutral view.

Delete parent groupContext/refreshBounds/action math, Product building/revisions,
depth refresh/dependency fields, hover/view/leave/linked-locate mechanics and
quiet geometry-copy classification. Parent keeps named delegation and input
admission sequencing. Expected reduction is 230–260 removed lines with 20–30
lines of delegation, near 800–835; measure actual responsibility removal instead
of moving callbacks or forcing a line target. Existing MeshClickSelection owns
the remaining original click sequence; reuse its hooks if that sequence is touched.

Stable owners remain PreparedMeshSelection (IDs/frames/copies), SelectionGesture
(box/capture/affine lifetime), MeshDepthLineSource (depth numeric products), shared
presentations (paint) and SpectrumEditGestures (numeric children/inverse/effects).
Verify unchanged sealed selection/scalar/Guide/point/Curve/group and Envelope view
contracts after extraction; no new numeric oracle or extra preparation is needed.

## Final responsibility and style review

SpectrumPointSelection shrinks 1,033→930 cpp / 127→111 header lines while adding
Pencil admission/dispatch. SpectrumAuthoredView is 188/118 and owns prepared paint,
depth dependencies and pointer projection. MeshSelectionView is 135/66 and replaces
the deleted EnvelopeSelectionView 123/57 for both real clients. The parent remains
above the 800-line review trigger: its remaining source admission/token lifetime,
inspector notification and physical event orchestration stay cohesive, while the
complete presentation/depth responsibility and state have actually been removed.
The planned 800–835 estimate was not achieved; further topology belongs in a
separate stable owner, not more algorithms in this parent.

SpectrumEditGestures is 270/107, MeshPencil 209/114, SurfaceEditEffects 243/110 and
the toolkit input base 361/92. Policy owners remain the existing numeric children,
one coordinate inverse, one effects owner and one toolkit capture lifecycle.
PresetSession grows 1,409→1,413 cpp lines solely to publish the existing global
StateChanged event after its existing guarded tool command; this replaces facade
workarounds and adds no new domain algorithm or lifecycle owner. No other Session
responsibility is added. Independent review found no additional blocking issue.
Touched hot loops contain no scalar std::<math> transforms. Targeted clang-tidy
reports only pre-existing nodiscard suggestions on Spectrum facade getters; the
corrected view and Session units have no user-code warnings. Architecture audit
retains only existing Cycle V2 triggers. git diff --check is clean.

## Original event and source-effect contract

Down establishes the original Pencil action, resets path and captures last/current
pointer alongside existing frame/focus ordering. Each drag appends the smoothed
segment, then PaintingEdit applies the shared hidden edit over prepared intercepts.
The closest corner uses the current raw pointer, not the smoothed endpoint.
Persistent coordinate writes and local preparation intent are distinct facts.

Physical up appends the last drag pointer without smoothing and applies the final
segment before committing the inverse, invoking Spectrum's sparse (<6 cubes)
audio hook and finishing source effects. New mouse-up coordinates are ignored.
The final segment can change release intent independently of the last movement.
A hit-to-miss active stroke can retain an inverse while having no final raw request;
inactive-source retained change has the original different release intent. Pin
these facts with the actual original fixture rather than inference.

SurfaceEditEffects currently consumes retained movement facts at finish. Extend
that one owner to accept literal fresh release state when the numeric child has
new endpoint work. Do not call refreshMovement merely to seed flags: that would
prepare before the physical hook or duplicate preparation. Existing point/Curve/
group callers retain their current default behavior. No Pencil-kind branch or
second activity/realtime decision site belongs in the effects owner.

Quiet capture/tool/domain/layer/save completion retains accepted Edit writes,
commits one affected inverse and flushes accepted source work, without appending
an endpoint or invoking the physical hook. Load/destruction retires pointer borrows
before old storage dies. Reentrant callbacks and stale release tokens cannot
write or finish successor sources. Preserve prior point/group/Delay inverse rows
and their durable captured replay when switching gesture families.

## Focused tool-key routing

The first real-Main run reaches both Pencil movements, physical completion and
exact inverse replay, then exposes missing Spectrum 4/5 handling. Reuse the
existing pointInputTool mapping and extract the repeated typed-item guard/
CaptureStamp/cleanup phase into AuthoredPointInputItem::handleToolKey. Time,
Guide and Envelope delete their duplicated tool-key blocks and supply checked
select/current callbacks; their other key order and focus/modifier guards remain
unchanged. Spectrum supplies the same thin callbacks through its model to the
existing PresetSession::selectAuthoringTool service. The target interface and
backend tool policy do not grow a source-family switch.
The wider checks exposed a missing global tool-state publication: Guide tool
selection reported a vertex/selection change, leaving Time metadata stale.
PresetSession::selectAuthoringTool now publishes StateChanged once after guarded
selection, within its existing history publication scope. All subscribed facades
refresh from the same authoritative event; per-facade refresh workarounds are
removed. StateChanged only prepares graphics when a real style/identity/position
fact differs, so a tool-only change keeps prepared data. Focused regressions cover
synchronous cross-facade metadata, callback destruction/successor capture and
unchanged DSP/Guide/copy/history counts before and after settling. The helper owns toolkit
capture lifecycle only, not domain edits or selection policy.

The compact Phase preview is present in the captured app. Its fixture now uses
the established Envelope gold-hue/difference assertion rather than demanding an
opaque RGB value from a thin diagonal stroke. No painter or numeric code changed.

## Complexity

C1 down captures full transform state plus required frames/focus; native reserves
an empty affected-field batch and performs the same required frame/focus work.
Movement is O(prepared intercepts + touched linked targets), plus a bounded path
copy for owning paint. It must not fit curves, set up collisions, refine/normalize
point dragging, clone a Mesh/owners, serialize, rebuild storage indices or prepare
unrelated Guide resources. Up scans the final segment and commits affected fields
before source completion. Count these operations per phase with unrelated Guide
geometry and history scaled while the edited source/delta stays fixed.

## Verification gate and completion

Before production edits, seal original source hashes and capture a fresh original
first/repeat gate using the unchanged OriginalSpectrumTrace writers. Use five
bounded Magnitude/Phase/realtime/button/link recipes covering forward/reverse,
hit-to-miss/release with its inactive companion, and repeated-X/gap no-op. Use real event setup, two movements,
release elsewhere, undo/redo and prior Delay history. Record path/raw pointer,
frames/callback/inspector, exact mesh/raw/point/depth paint, displayed frequency
column ordinal/data, source activity/detail and physical hooks. Existing transport
fixture composition qualifications stay explicit; do not hand-set reference
morph values or manufacture a matching producer.

Then establish native admission RED, integrate shared production, and prove exact
original outcomes, owning feedback, complete lifetime/replay sequences and phase
operation counts. Run actual Main Pencil routes at DPR1/2 in normal/minimum sizes,
inspect production-size path/curve screenshots, and retain existing point/Curve/
group rendering and source regressions. Review/refactor/style/hot loops, run
proportionate checks, update the checkpoint and commit only this coherent slice.
Continue fitted Create/topology and the remaining original frontend afterward.

## Current checkpoint

Implemented bounded Pencil Edit after the sealed cfe32bad group baseline. The
original receipt seals 65 production files before implementation. Corrected
original first/repeat pass 62,759 / 63,398 assertions in one case with five
scenarios: 71 phases / 213 byte-identical files totaling 4,335,996 bytes. Binary,
fixture and source hashes remain in the runner receipts. Native admission RED
checks all five exact before states/raw/point paint/callbacks/column data, then
fails only token-zero admission: 167,792 assertions and five expected failures.
Actual-Main RED records two unavailable Edit-button hints plus setup/cleanup.

The original reverse route first exposed a natural smoothed gap on its second
movement. Its corrected first endpoint lies just beyond a real prepared intercept;
both movements write with a distinct final endpoint. No morph, production math or
tolerance changed. Rejected captures and the earlier temporary SnapshotView-query
compile error are preserved with fixture receipts.

Final integrated native coverage passes 146 cases / 39,100,326 assertions, with
no skips: Pencil exact matrix/lifetime/complexity/shared inverse plus Spectrum
point/Curve/group/selection, Time authoring/Pencil/tool keys, Envelope/Guide and
3D source regressions. Focused shared-tool publication adds a 3-case / 291-assertion
pass. Rendering passes 13 cases / 61,471 assertions. Eleven no-legacy checks pass.
The Debug build includes CycleQt and all three native model/render/view targets.

Actual Main passes four phases each at DPR1/2: normal Magnitude and minimum Phase,
real toolbar and focused 4/5 route, two explicit movements, exact held geometry,
owning gold/blue preview, release elsewhere and one inverse/redo. Exact per-field
checks and path-append counters also reject extra input during publication/capture.
Time, Guide and Envelope key/lifetime fixtures pass 10 / 4 / 3 Qt phases. Captures
were visually reviewed at production size. Actual Cello app exits normally after
1920×1016 capture with audio output started.

Two automation findings remain explicitly open in ui-bugs.md: simultaneous
ColdBootstrapProof fixtures can collide in temporary preferences homes (current
runs are serialized), and an earlier serialized DPR2 run received an unconfirmed
extra movement. The final scale gates pass strict event/geometry checks; neither
finding is hidden with a production workaround or weaker parity assertion. The
render suite's deleted-temporary-home Qt pipeline-cache warnings are pre-existing.

Evidence: build/qt-spectrum-pencil-edit-integrated/manifest.json and runner
receipts; logs build/spectrum-pencil-integrated-model-final.log,
build/spectrum-pencil-view-dpr{1,2}-final.log,
build/spectrum-pencil-rendering-regression.log and
build/spectrum-pencil-actual-app.log. The reference column is compared at the C1
headless Playback ordinal; equal displayed-column choice between incomplete
transport fixtures is not claimed. The callback recorder replaces the inspector
observer in the exact trace fixture; prior selection and actual-Main checks cover
real inspector integration separately. Existing canonical pipeline proofs remain
the authority for full-grid products.

Continue with fitted Pencil Create through the existing shared fitter/membership
cores, then point creation/deletion and the remaining frontend inventory.
