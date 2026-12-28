# Next Spectrum2D authored overlay and selection slice

Status: in progress. Original sources are archived before extraction in
build/qt-spectrum-authoring-integrated/source-before. The smallest visible portion
is the owning authored rails/intercepts/free-point overlay; selection and inspector
input follow the same design once their original physical phases are captured.
A displayed point layer does not claim a complete authored spectral editor.

## Outcome and boundary

Render the original Spectrum2D depth rails/endpoints, intercept polyline, black/white outlined intercept and free points, yellow current point, and magenta selected points over the existing bars and authored curve. Support hover, cached-hover click, fallback click where C1 permits, Shift add/remove, leave, and source retirement. Magnitude and Phase remain distinct durable groups; processed harmonic hover/readout stays active alongside authored current-point feedback.

The first slice does not advertise dragging, Curve reshape, marquee/handles, creation/deletion, Pencil, or sample/DrawWave editing. In particular, attaching a point input item must not advertise Time's full `authoringKeys` or arm its opposite-button Create path. Held motion must not silently enter a partial drag implementation. Future real dragging will use MeshPointDrag, not expand this selection-only path into a second movement algorithm.

Vertex Properties focus must be honest. If the original click focuses a writable inspector, either supply and prove its exact bound-source completion callback in this slice, or explicitly keep that inspector focus unavailable until the next bounded scalar slice. Merely omitting `VertexScalarContext::prepare` is unsafe: the existing editor can still write coordinates before discovering that no preparation callback exists. Do not leave Time's stale inspector context active after a Spectrum focus change. The recommended implementation includes the narrow existing inspector completion path, with one captured two-update scalar sequence; it does not reimplement the inspector.

## Authorities already shared — do not extract them again

| Concern | Existing authority | Spectrum facts |
|---|---|---|
| Nearest intercept/free/corner, padding, ties, stale membership | `Mesh2DSelection::locate`, used by original Interactor2D and native PreparedMeshSelection | Dimensions Phase/Amp, hidden Time/Red/Blue; actual padding and selected SnapshotView; adjusted hit morph |
| Free-point visibility, linked frames, pivots | `Mesh2DSelection::prepareViewable`, `prepareSelectedFrames`, `selectionPivots` | Raw owner morph for visibility/frames; original links; envelope=false |
| Selection decision/toggle | `PointListInteraction::selectorAction`, `selection`, `applySelection` | Actual SelectWithRight and modifiers; no local nearest/Shift algorithm |
| Owning geometry and stable indices | `cycle-qt/src/domain/PreparedMeshSelection.{h,cpp}` | envelope=false, **cyclicLine=false**; bind to captured Spect/Phase LayerTarget |
| Point/line styles and projection | PointOverlayPresentation + PointOverlayItem | Existing sizes, six ordered passes, current behind intercept points; actual wrapsVertices for selected projection |
| Depth math and projection | DepthLinePresentation + LinePathPreparation + DepthLineItem | Guide and speed applicable; selected Scratch channel; ViewStage>=PostEnvelopes; Time/Red/Blue line/point visibility |
| Curve/proximity | CurvePresentation + MeshSelectionGeometry::curveProximity | Actual authored waveX/Y and viewport; normalized frequency coordinates, never FFT harmonic indices |
| Inspector | VertexScalarContext/Publisher + VertexPropertiesEditor | componentMesh labels renamed Freq and Magn/Phase; original limits and SpectDelegate completion |

TimePointSelection already composes PreparedMeshSelection. A Spectrum source wrapper can supply different facts to that existing owner; it must not copy TimePointSelection's cache/index/hit machinery. Moving all 1,141 lines of TimePointEditor behind a neutral name would not be a narrow extraction. No new shared selection state owner is needed for this slice.

## Exact extraction: common Guide/Scratch depth preparation

`cycle/src/App/TimeDepthLineSource.cpp` is 120 lines. Its Impl currently owns a reusable sequence and hardcoded Time facts in one place:

1. Acquire audio, calculation, and Guide provider access.
2. Read settled raw SnapshotView; resolve optional active Scratch panel under the existing envelope lock.
3. Provide Guide tables, record used Guide channels/Scratch dependency, and call DepthLinePresentation::Builder exactly once.
4. Return owning world paths and count actual preparation, path points, Guide reads, and Scratch reads.

Extract that sequence to a small source-neutral `cycle/src/App/MeshDepthLineSource.{h,cpp}` (name provisional). Its input is an already-admitted raw SnapshotView, LinePathPreparation::Context, optional Scratch channel plus literal Scratch applicability, optional visibility, and admitted-cube predicate. It owns common resource borrowing, Builder scratch, dependencies, and counters. It must not contain GroupTime/GroupSpect/GroupPhase switches, TimeGraphicSource, SpectrumGraphicSource, WaveformPresentation, source status enums, or raw/canonical preparation.

TimeDepthLineSource retains its public status/publication and dependency-query contract as a thin concrete wrapper. It supplies WaveformPresentation facts and its existing raw publication, then delegates. Spectrum supplies its existing raw publication, selected source properties, and stage facts. **Delete Time Impl's duplicate locks, provider lambda, Scratch borrow, Builder, and resource-counter fields after moving them.** Do not leave two owners for this sequence. Do not force Envelope's restricted ordinary rails through this change.

Preserve the current lock order and transient topology admission. A numeric SnapshotView owns samples, but its cube links do not grant storage lifetime. Borrow them only on the serialized admitted source path; pass prepared stable membership checks into the existing Builder. Toolkit publication remains exclusively owning paths/points.

Qt settlement wrappers may differ in source invalidation facts. Do not duplicate TimeDepthLineModel wholesale: carry over only concrete subscriptions/facts required by Spectrum, and extract a common queued readiness helper only if the final diff actually duplicates that policy. A new raw-producer interface/framework is not a prerequisite.

## Exact Spectrum producer handoff

Modify `cycle/src/App/SpectrumGraphicSource.{h,cpp}` and `cycle-qt/src/Spectrum2DModel.{h,cpp}`:

- Add the captured durable LayerTarget to source publication, and expose the latest prepared raw publication plus authored preparation revision from Spectrum2DModel. Keep borrowed Mesh access domain-side.
- Supply explicit authored invalidation/settlement notifications. Bars, activity, material, point colors, navigation, and scales must not invalidate or recopy authored geometry. Current `pointerReady()` is for processed harmonics and requires processed products; do not reuse it as the durable authored admission predicate.
- Admit Ready and Empty when the current durable target/mesh is valid and effective==durable. A chooser preview may paint owning geometry; it is not an editing target. Reject SourceUnavailable, GuidesUnavailable, MissingMesh, and UnsupportedDrawWave before storage access.
- Handle `SourceLayerRefresh.bindingPrepared` with a certified read of the actual completed role and expected storage identity, not another `prepareCrossSection`. Current `sourceLayerRefresh` only handles selectedBindingChanged and loses this distinction. Retain AuthoredSourceIntent's seed/projection ordering.
- Add `prepareBoundEdit(expected)` only for the admitted already-bound role, analogous to Time's existing narrow operation. It must preserve current graphical morph and seed and use original source-specific detail/global effects; it must not pull/snap morph, rebind to an unrelated layer, reseed, or prepare an extra canonical grid.
- Separate raw settlement from processed-bars readiness so absence of a processed FFT column cannot hide valid authored points. Preserve current harmonic query/readout behavior when columns are available.

## Concrete selection host and toolkit composition

Use a small concrete `cycle-qt/src/domain/SpectrumPointSelection.{h,cpp}` composing PreparedMeshSelection and existing shared cores, plus a thin `SpectrumOverlayModel.{h,cpp}` PointOverlaySource adapter. The domain owner holds the admitted target, current prepared receipt, point product, pointer feedback, and selection-only input token. It supplies literal callbacks, not new hit/selection math.

Press and release are not just calls to applySelection. C1 Interactor::mouseDown updates existing frames before dispatch; doClickSelect uses cached current/fallback, toggles selection, updates frames, invokes opposite interactor performUpdate, then focus and trailing locate occur. MouseUp reconstructs selected frames/focus/box when nonempty. Preserve observed order from the capture gate. Fence every foreign focus/selection callback with the existing history-operation/target/sequence checks, so a callback that loads or switches source cannot retire a successor token or publish stale points.

A small Spectrum-specific native input translator should use pointInputContext, PointHoverHandler, and checked-token release/quiet retirement patterns. It must accept only supported selection intents; leave wheel/middle navigation on the existing viewport path and do not import TimePointInputItem's Delete/Pencil/reshape keys. Do not copy its 350-line all-gesture capture class. No production test-only getter is required.

In `Spectrum2DCanvas.qml`, compose the existing Spectrum2DItem and a PointOverlayItem(interceptLine=true) inside plotUnderlay. Order is processed bars/threshold -> intercept line -> authored curve/outline -> DepthLineItem -> point passes -> scales/title. Depth lines remain visible with ViewVertsOnlyOnHover because original Panel2D sets alwaysDrawDepthLines=true. Point visibility uses the existing shared rule. Preserve Spectrum2DItem's scale layer above overlays and existing harmonic HoverHandler; point hover must not replace harmonic state. Bind the viewport curve outline width to the shared proximity result.

No SelectionOverlayItem/SelectionGesture instance is required to draw unimplemented handles in this first slice. Selected frame preparation can still supply correct selected points and inspector values. Add handles only with the later real group gesture, not inert affordances.

## Production touch list and deletion review

Expected existing changes: SpectrumGraphicSource.h/cpp, Spectrum2DModel.h/cpp, TimeDepthLineSource.h/cpp, Spectrum2DCanvas.qml, Main.qml, main.cpp, cycle/CMakeLists.txt and cycle-qt/CMakeLists.txt. Add only the concrete selection/domain projection/input and neutral depth-source files needed above; a Spectrum depth-model adapter can stay small and source-specific. Wire the inspector through the existing PresetSession ownership boundary rather than a new singleton or a family branch in VertexPropertiesEditor.

The refactor pass must verify: one Guide/Scratch resource-preparation owner; one PreparedMeshSelection cache per admitted source; one Spectrum raw producer; no duplicated nearest/Shift/frame/curve/path algorithm; no SourceSpectrum2D branches in generic owners. Current baselines: TimePointEditor1141, TimePointSelection220, PreparedMeshSelection162, TimeDepthLineSource120, TimeDepthLineModel161, Spectrum2DModel432, Spectrum2DCanvas72 lines. Report actual new/touched sizes and responsibilities before accepting growth. Do not add Spectrum behavior to the oversized TimePointEditor.

## Original gate and compact tests

Use two cohesive actual C1 workflows, with source/executable hashes archived before production edits. Reuse the real Cello/SimpleBass harness and existing literal capsule techniques; no executable copies, fake triangles, or processed-column-derived authored geometry.

1. **Magnitude/Phase selection:** real prepared six-value/topology/owner facts; two distinct hover hits; cached press/up; Shift add/remove; fallback press without hover if actual C1 admits it; focused frame/callback order; processed harmonic hover/readout in parallel. Include an inactive/filter material role as facts, not another gesture matrix. If writable inspector focus is included, capture two actual scalar updates/release, exact selected raw changes, and the original no-undo scalar contract while preserving a prior history action.
2. **Guide/Scratch rails and retirement:** one actual guide/Scratch-bearing source, pre/post-Envelope stage, all original depth dimensions/endpoints and deformed paths; navigation; selected domain/layer switch; chooser preview/revert/replacement and load retirement. Retain old owning numeric products to prove they survive replacement. Record actual Guide/raw/canonical/audio effects and qualify unavailable counters.

Extend `cycle/src/App/tests/TestSpectrumHover.cpp` or add one focused sibling `TestSpectrumPointSelection.cpp` using its existing Fixture; keep the current harmonic oracle unchanged. Add one literal reader alongside OriginalSpectrumHover only if a separate sidecar is needed. Keep the frozen reader factual: no derived native expectations or hidden original behavior implementation.

Native proof belongs in a focused new `cycle-qt/tests/TestSpectrumPointSelectionModel.cpp`; TestSpectrum2DModel is already951 lines. Use existing real NativeGraphicSessionFixture, primary numeric comparisons, and operation diagnostics. Add the Spectrum composition assertions to existing TestSpectrum2DRendering (424 lines), and source-neutral extraction regressions to existing TestTimeDepthLines (including exact paths and unrelated Guide scaling). Existing lib/TestMesh2DSelection, TestPointOverlayPresentation, TestDepthLinePresentation already guard core math; do not repeat their matrices.

Add one bounded actual-Main route to `tst_spectrum2d.qml`: visible rails/points, hoverA/B, click/ShiftA/B/up and source retirement, with fresh production-size crops. Reuse existing fixture geometry and world/viewport helpers instead of building a new capture app. Preserve the existing harmonic/scale/navigation tests. A second short route is justified only if the actual preview/load retirement cannot be covered coherently in the first.

## Genuine gates, not unrelated blockers

- **Unmeasured original side effects:** doClickSelect explicitly calls the opposite interactor's performUpdate. SpectrumInter2D::doExtraMouseUp calls SynthAudioSource::enablementChanged when the mesh has fewer than six cubes, even for a click. Capture actual effects before asserting zero DSP/local preparation. The native host needs a concrete Spectrum hook; Time's release policy is not an oracle.
- **Prepared identity/settlement:** current Spectrum2DModel cannot certify an authored receipt to another consumer. Fix this producer boundary before attaching input; do not paper over it with independent prepare calls or queued rereads of whichever mesh is current later.
- **Inspector completeness:** a focus publication enabling existing scalar/Guide controls requires actual bound-edit and finalization callbacks. Do not make a writable fake context or add a generalized read-only inspector framework as an escape hatch.
- **Borrowed topology:** keep snapshot cube links on the admitted serialized domain path and retire before preview/load destroys storage. Owning paint products must contain no Mesh/Vertex/VertCube pointers.

These are local extraction/capture gates. They do not justify waiting for sample spectral synthesis, 3D editing, a global undo redesign, full malformed-file recovery, or complete Spectrum point dragging.

## Acceptance and costs

Exact original points, frame order/aliases, six values/topology, raw samples, source facts and shared line/path commands must pass. Production crop must show actual yellow/magenta points and colored rails over unchanged bars/curve in both domains. Hover, click, release and source retirement must have bounded counters, not just screenshots.

Publication may build one selected-mesh stable index/free-point product and one required local rail product. Hover uses existing prepared lookup/proximity plus the harmonic query: zero mesh clones, serialization, raw sample copies, Guide preparation, or unrelated work. Click/up preserve actual measured frame/focus/source hooks; no coordinate/history edit is implied by selection. Navigation only reprojects existing owning products. Test 0 versus4 unrelated real Guide layers in one deterministic sequence, with actual permitted original source effects counted honestly.

After the refactor/style/semantic/render/Qt gates pass, commit this visible slice and continue real Spectrum dragging/reshape and remaining authoring. This slice closes the missing overlay/selection region; it does not complete Spectrum authoring or the whole parity goal.

## Shared display resources

TimeDepthLineSource delegates to MeshDepthLineSource, deleting its duplicate
resource borrowing, Builder and dependency ownership. Spectrum's session domain
uses that same neutral owner. SpectrumAuthoringPresentation supplies original
inherited dimensions/cyclic/style/Scratch facts to C1 and Qt. Numeric paint
products own their coordinates and retain no topology links; navigation only
reprojects them. Guide/Scratch invalidation remains source-specific and waits
for raw/canonical settlement. Native original display and depth regressions are
retained alongside the newer selection/inspector proof below.

## Selection and physical input design

Original selection/inspector characterization first passes 2 / 43,174 and
repeats 2 / 43,606, with 72 phases / 144 numeric files byte-exact. The separate
Guide assignment/gain/history gate passes 1 / 52,360 and repeats 1 / 52,888;
176 files are byte-exact. Its first attempt exposed an incorrect fixture
assumption about redo retaining the current transaction's actions; JUCE starts
a new transaction. Production history was unchanged and the failed artifacts
remain qualified in the receipt. Source receipts and direct-call versus wrapper
qualifications are under build/qt-spectrum-selection-integrated. The
source-private 3D opposite product remains a separate unported UI counterpart,
never mapped to extra FFT/grid work.

SpectrumPointSelection owns one prepared selection/depth/context cache,
with the Qt overlay deleting those domain responsibilities and retaining
only readiness/queue/property translation. PresetSession adds private construction
using its existing history/identity/inspector/completion collaborators and one
public domain borrow; no gesture algorithms or forwarding-method family in that
large parent. Source prepareBoundEdit and certified prepared completion are
required before writable inspector focus. Existing no-undo scalar policy stays.

Before attaching the fourth physical input item, the shared capture/binding
serial, focus/reentry, quiet retirement, middle/wheel and captured pointer
mechanics were extracted from the three mature Time/Guide/Envelope items in
dcdd6378; [shared input design](cycle-v1-authored-point-input.md). One common Qt base and narrow target
contract own these mechanics; typed concrete items retain only source-specific
key/action translation. Delete the existing copies. Preserve each source's
prepared-gap and rejected-move behavior, original per-phase complexity and
old-receipt-before-callback retirement. Detailed implementation plan is
/tmp/spectrum-selection-composition.md. Spectrum's typed facade and routed input
are now being integrated; no Spectrum input verification is claimed yet.

The session-owned spectral service remains constructible without graphical
services: MeshDepthLineSource now acquires VisualDsp only during an admitted
prepare, not its constructor. A data-only PresetSession must not bootstrap
rendering merely to own its authored services. Resource lock order and numeric
preparation remain unchanged; this adds one O(1) service lookup per required
local depth product. Cold-session and real graphical fixtures both need proof.

## Selection implementation responsibility review

The concrete SpectrumPointSelection owner is 594 cpp / 102 header lines. It
composes prepared selection/frame lookup, depth resources and scalar-context
publication, with guarded callback continuations and captured target retirement.
Shared PointListInteraction, Mesh2DSelection, MeshSelectionGeometry,
DepthLinePresentation and existing scalar/Guide command services own algorithms.
The Qt overlay must delete its duplicated source/cache/resource policies before
acceptance; its remaining responsibilities are subscriptions, settled receipt
transport, owning property projection and physical input translation.

PresetSession grows by 42 net implementation lines for concrete service
construction, inspector observation and existing save/tool/storage/load retirement
paths. It stays orchestration, with no gesture forwarding family. Its preexisting
1,200-line size trigger requires the next authoring-service expansion to extract
all editor/inspector composition and lifecycle together, deleting those policies
from the parent rather than creating another partial-class facade.

The raw Spectrum producer now distinguishes completed prepared reads from actual
cross-section preparation. A certified bound edit adopts the current raw product
without re-preparing it; stronger binding/seed/morph intents still take precedence.
Its preparation revision identifies admitted raw publication adoptions, including
those prepared through the session service; crossSections continues to count
actual source preparation. Both counters need focused inspector proof.

Captured Guide inverse refresh covers any live contributing spectral layer. It
must preserve the displayed layer/role and refresh canonical FFT/effects even
when the edited layer is hidden; an unbound hidden raw role is not re-prepared.
This is separate from merely switching the displayed Magnitude/Phase mode.

## Verified selection and inspector portion

Original click/Shift and scalar/Guide inspector input now uses the one session
SpectrumPointSelection owner and shared AuthoredPointInputItem. The Qt overlay
deletes its own source, prepared selection, depth resources and preparation
policies; two owning paint facets consume the same domain product. Its typed
input item is 16 cpp / 20 header lines. The facade is 286/104, domain 594/102,
raw producer 512/151 and source 307/142. No interaction/render/DSP math was copied.

Strict native proof passes 5 cases / 1,423,254 assertions: literal original
six-value/topology/raw/frame/callback order, cached/fallback/Shift input, two
Curve values in both domains and RT modes, prior Delay inverse, Guide/gain,
physical versus quiet finish, retained owning products and callback destruction.
Hidden Spectral layer A→B Guide inverse preserves B's binding/raw publication
and restores exact canonical frequency/time products. Four unrelated Guide
layers do not increase the affected-phase copies/preparation. RT0 movement
defers preparation until completion; RT1 bound preparation is adopted through
preparedReads without another raw cross-section. Physical completion is proved
separately. No scalar or gain undo policy is invented.

C1's fixture-only clear has no shipped counterpart: native uses a real
Shift-remove warmup and compares actual callback suffixes. The established
corrected Guide command owner applies the initial mutation; those payloads
match C1's actual redo, with the original first-mutation deficiency explicitly
qualified. Direct opposite3D calls remain unexposed and that private UI product
is still unported; no fake DSP replacement or zero-call claim was added.

Actual Main passes 9 selection/inspector and 9 display checks, with no failures
or skips. Magnitude/Phase yellow/magenta points, rails, Guide and edited Curve
crops and full apps were inspected. The tiny original white marker is compared
against the identical frame with only its point layer hidden, avoiding a fixed
full-intensity assumption for subpixel raster coverage. Current highlight
persists on leave as C1 does; HoverOnly controls overall visibility. Harmonic
readout/navigation remain independent. The real 1920×1016 app starts audio and
exits normally. Rendering passes 10 / 2,277; native display/Time/Spectrum
regressions pass 22 / 57,642, harmonic 2 / 3,807 and both toolkit boundaries pass.

Guide and Envelope actual-Main regressions pass 20/15. Full Time repeats with
36 passes and normal inferior exit under GDB, but earlier ordinary/full-GDB
runs crashed during deferred QQmlContextData::emitDestruction after a passing
Curve row. Isolated editing and dialog+editing routes pass. This intermittent
Qt Controls teardown remains open in ui-bugs.md; no cause/fix is claimed and
the failed logs are retained. It is not relabeled as a clean first full run.

Owned diff/style/hot-loop and architecture checks pass; clang-tidy is unavailable.
Evidence: build/qt-spectrum-selection-integrated/manifest.json. Drag, reshape,
marquee, Pencil, authoring keys and authored 3D remain incomplete; the TDD stays
in progress. Continue the original playback bar and remaining visible workflows.
