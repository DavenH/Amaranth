# Envelope middle-button navigation

Status: implemented and verified for this bounded navigation slice. Full Envelope
authoring and whole-frontend parity remain incomplete. Evidence:
`build/qt-envelope-middle-integrated/manifest.json`.

## Small visible completion

Accept Selector middle-button down, two real movements and release on the existing
Envelope canvas. Reuse the existing horizontal middle zoom, coordinate feedback,
scrollbar behavior and source-qualified capture. Pencil-middle remains idle.
This slice adds no point dragging, creation, reshape, box/handle editing, audio
algorithm, history action or general interaction framework.

Preserve logical selection, vertex values, marker membership and dirty/history
state. Physical release still runs Envelope's original marker inspection and
RT-off intercept calculation. Navigation motion itself prepares no source data.

## Authoritative original boundaries

- `PointListInteraction::selectorAction` owns button precedence and the existing
  MiddleZoom intent. Left/right take precedence over middle; preserve the current
  source/tool gates instead of adding another selector policy in Qt.
- `Interactor::mouseDown` updates the pointer and moving frames, classifies the
  action, then delivers universal focus. After that notification it calls
  `locateClosestElement`, including for MiddleZooming. Thus cached A -> middle-down
  at B can change the current highlight through one trailing query. A zero-hit
  **down** claim is unsupported. Existing Time/Guide middle capsules do not record
  current vertex/cube IDs and do not establish this particular parity fact.
- `Interactor::mouseDrag` records last/current world positions before
  `doDragMiddleZoom`. That method delegates to `ViewportNavigation::middleZoom`.
  It performs no authored hit lookup. Keep zero-hit **movement** distinct from
  the down boundary.
- The shared numeric helper uses previous/current world Y, multiplies/clamps W,
  then inverts local X using the new W. It changes only X/W; reuse it unchanged.
  Do not substitute wheel anchoring or generic zoom constraints.
- `Envelope2D` inherits `Panel::doZoomExtra -> Interactor::doZoomExtra ->
  resizeFinalBoxSelection`. Its notifying wheel path therefore refreshes cached
  box pixels, unlike Time's explicit no-op override. `Envelope2D::panelResized`
  delegates to `Panel::panelResized`, which also refreshes the box.
- Direct middle mutation bypasses both callbacks and scrollbar notifications.
  Keep final-selection bounds/corners and scrollbar start/size through movements
  and release. Existing Shift-pan is also tagged DirectNavigation by the viewport.
- `Interactor::mouseUp` calls `EnvelopeInter2D::doExtraMouseUp` for MiddleZooming
  too. The outer frame/box refresh gate excludes MiddleZooming. The Envelope hook
  unconditionally calls `calcIntercepts` and evaluates Loop/Sustain indices with
  realtime off, then performs the existing selection/marker inspection and repair.
  Realtime on performs the inspection without that extra calculation. This is
  local preparation, despite the raw Updateable pre-hook counter remaining zero.
- `mouseExit` retains the original middle action; a later movement can continue.
  Native ungrab/focus loss ends toolkit capture and retains accepted zoom. It must
  not invent an original mouse-up callback, inverse zoom, or marker preparation.

Envelope's actual initial horizontal maximum is sqrt2 from
`EnvelopeCurvePresentation::viewport`, installed by `Envelope2D::init`. Input stays
normalized Phase/Amp; duration labels are not another input transform. The existing
selection-only C1 fixture assigns `ZoomRect(0,0,1.4,1)`, whose constructor resets
limits to 0..1. That controlled selection context must not silently become the
middle reference. The new probe must explicitly retain the real presentation's
limits and record them, without changing any sealed selection/scalar capsules.

## Reuse and ownership

Keep `ViewportNavigation::middleZoom` and `WaveformViewportModel::middleZoom`
unchanged. `MiddleZoomCapture` already owns the toolkit capture: weak item/model,
viewport and NumericCurveSource identities, captured LayerTarget validity, prior
world Y and a capture serial. Its model protocol is:

    curveSource(), captureView(context), viewTargetCurrent(target)
    updateView(context, target, install)
    directViewChanged(context), notifyingViewChanged(context)

Use that protocol for Envelope, with its existing source admission. No Time/Guide
gesture implementation or numerical body is copied. A middle capture does not
reserve SessionHistory or acquire a point-edit receipt.

Accepted down reuses the prepared scalar context and universal focus notification.
Use existing `PresetSession::withEnvelopeInput` batching, then recheck source,
captured target, pointer receipt sequence and weak facade lifetime after callbacks.
Keep the original trailing hit query at its characterized point, not before cached
focus/selection facts. Down may inspect selected/expanded targets; movement only
records literal pointer facts and the sequenced feedback receipt.

The facade's existing guarded apply/feedback route should serve view movements.
It converts the pointer once under the old viewport, passes the retained world
point to the viewport continuation, and emits the original coordinates afterward.
No stationary producer publication becomes a new pointer event.

The viewport already installs its immutable snapshot, invokes the captured source
view listener, then publishes presentation signals only if its QPointer and
snapshot identity remain current. Preserve that atomic ordering. Cache hooks
replace only retained bounds/zoom: preserve raw pointer, modifiers, minor-grid
facts and the pre-zoom world point. Direct changes retain pixel bounds/corners;
notifying Envelope changes refresh them with existing shared selection geometry.

Physical middle release needs a small Envelope-specific completion call in its
input owner. Consume the old toolkit capture before any foreign publication and
run source completion only while the captured source is current; recheck QPointer
and serial before emitting the outer pressed notification. Ungrab/retirement uses
quiet `MiddleZoomCapture::finish` only. Share the existing Envelope release-marker
phase between ordinary point release and physical view release: calculation,
evaluation, shared inspect/repair and prepared-read publication. The middle path
does not refresh frames/box, focus again, invert the release pointer, or emit a
new coordinate message. Keep typed prepared reads so RT-off release does not
trigger an additional cross-section preparation.

## Responsibility extraction before adding hooks

Reviewed starting owner: `EnvelopePointSelection.cpp` approximately 805 lines.
It currently combines checked source admission, selection/marker phases, scalar
facets, retained pointer facts and cached box/hover mechanics. Do not keep adding
view mechanics to this parent.

Extract the complete existing pointer/view-cache responsibility into a concrete
`EnvelopeSelectionView` borrowing the stable `PreparedMeshSelection` product.
It owns PointPointerFeedback, retained PointInteractionContext, cached SelectionBox
and near-curve/highlight facts. Move existing pointer-position, hover inspection,
box refresh and their fields; add the narrow direct/notifying cache methods there.
All geometry still delegates to `MeshSelectionGeometry`, and pointer inversion
still uses `pointWorldPosition`. It owns no engine, document, history, topology
mutation, source-family switch or capture state machine.

The parent retains checked target/tool admission, source preparation, marker and
selection orchestration, scalar focus and lifetime fences. The Qt item retains
physical capture; MiddleZoomCapture retains view capture lifetime; the viewport
retains numerical installation/publication. A rough review target is moving
70–100 existing lines out, adding only thin checked routing, leaving the parent
around 750–790 lines and the concrete helper around 100–140 cpp / 50–70 header.
Measure the actual result and removed decision sites; these are responsibility
review estimates, not permission to split by line count alone.

## Proof and cost boundaries

Before Envelope production changes, the actual C1 sequence was captured in the
existing Envelope fixture, realtime off/on: two real selected points, cached A ->
middle-down B, two moves with a held exit between them, release, then one notifying
wheel. Reuse V1 mesh/selection/current/marker/raw/morph/control capsules. Add only
a tiny view sidecar for full zoom limits, last world point, cached pixel box and
corners, and actual scrollbar ranges. Keep new names/directories; sealed selection/scalar
capsules remain unchanged. No copied arithmetic or separate DSP baseline project.

The native counterpart reuses the existing real-engine fixture, actual viewport
and MiddleZoomCapture. Compare those original products and assert no authored
write/history entry/Guide fill/canonical work, no movement hit/index rebuild/source
copy/preparation, retained pre-zoom coordinates, direct box/thumb retention and
notifying refresh. Pin RT-off physical release calculation exactly once and its
original empty-wave boundary; RT-on performs no such calculation. Down's trailing
hit and focus inspection are separate allowed work.

Routed Qt workflows reuse the existing transport assertions for actual thumb
changes, source/load/tool retirement and callback successor capture. Existing
shared numeric and renderer proofs remain authoritative; this slice changes no
rendering or middle-zoom arithmetic.

## Routed GUI proof

`tst_envelope_points.qml` contains three verified middle workflows alongside
the unchanged marker workflow. The RT-on case uses real Envelope selection and
cached-A to down-B input, pins the single trailing down query, performs two held
movements, and checks unchanged point/source/Guide/canonical/history work and
actual scrollbar thumb ranges. Physical release must not copy or prepare source
data or emit coordinates; a following notifying wheel updates the real thumb.
The two selected points' actual inspector values and checked current IDs remain
unchanged throughout navigation.

The RT-off retirement case disables held input without inventing physical-up
preparation, then proves A/Escape deselection retains a second capture until a
real source load retires it. Old movement/release cannot affect the new document.
The final case uses real toolbar buttons to reject Pencil middle input and a
one-shot focus callback to start a successor capture while the outer press is
still publishing. Production-size captures use the existing Envelope fixture.
The full file passes six Qt checks including setup/cleanup, with no failures or
skips; see the integrated evidence below.

## Domain responsibility extraction and current implementation

The sealed original capture passes one case / 130 assertions and repeats all
16 V1 capsules plus 16 view sidecars byte-exactly. It establishes down's cached
current 64→84 trailing lookup, unchanged direct box bounds/corners and scrollbar
thumb, notifying-wheel box refresh, and RT-off physical release's 384→0 raw
sample boundary. LastMouse and the fixture-only Texture rectangle remain C1-only
state; native does not add shadow fields to imitate them.

EnvelopeSelectionView is 100cpp/50h. It borrows PreparedMeshSelection and literal
Dimensions, and owns the complete retained Context, pointer receipt, cached box,
mouse-over, near-curve and highlighted-edge facts. Pointer inversion, prepared
locate, hover/proximity, vertex-hit/selector facts and box construction moved
unchanged from the parent and still delegate the existing shared authorities.
Direct view notifications update only bounds/zoom; notifying changes also rebuild
the box. Neither synthesizes a pointer event or changes retained world values.

EnvelopePointSelection changes 805→836cpp (109h) despite removal of those fields
and methods. The additional code is checked view routing and the characterized
middle-down frame/context capture, universal focus, callback revalidation and one
trailing locate. Movement is O(1) receipt/world recording with no locate, frame,
box, owning geometry, source or Guide work. Physical completion reuses the one
existing calc/evaluate/inspect-and-repair source phase through finishMarkers;
ordinary release retains its separate frame/box/focus phase. Middle completion
does not invert its release coordinates, refresh context/frames/box, create
history, or dispatch a second preparation.

The >800 review retains this cohesive source/selection/marker/receipt owner:
PreparedMeshSelection owns storage and prepared point publication,
EnvelopeSelectionView owns view facts, EnvelopeGraphicSource owns preparation,
EnvelopeMarkerEditing owns marker rules, and VertexScalarContextPublisher owns
inspector handoff lifetime. No mature arithmetic or lifecycle decision is copied
into the new view helper. The parent remains orchestration; future drag/reshape
state machines require separate concrete collaborators rather than more growth.
No production source is copied into the toolkit adapter. The old view-cache
fields and implementations are deleted from the parent, and marker-release
preparation has one shared caller-independent boundary.


## Integrated verification and refactor/style review

- The original baseline passes 1 case / 130 assertions. Its repeat passes
  1 / 242. All 32 binary files (16 V1 capsules plus 16 view sidecars) and 16 JSON
  summaries repeat byte-exactly and match the post-integration C1 run. The combined
  original/shared Envelope tests pass 5 / 2,034.
- Strict native middle comparison passes 2 / 50,290 with the separate original
  middle directory. Retained Envelope, inspector, history and native audio model
  regressions pass 69 / 351,120. RT0 release calculates once and consumes its
  original empty-wave prepared product; RT1 does not calculate. Movement retains
  geometry/publication identity and adds zero hit/index/preparation/copy work.
- Routed middle and retained marker checks pass 6; existing Envelope checks pass
  8, Vertex Properties 6 and guide assignments 5. All have zero failures/skips.
  Real toolbar Pencil rejection, two drags, A/Escape continuation, notifying wheel,
  quiet capture loss, source replacement and reentrant successor capture run.
- Ubuntu standalone Debug builds CycleQt, Cycle_tests, CycleNativeViewModel_tests,
  CycleNativeDocument_tests, CycleNativeView_tests, CycleNativeControlRendering_tests
  and CycleSpectrogramGraphic_tests with `--parallel 6`. Both no-legacy checks pass.
  Original Envelope controls and shared authored-point painting pass 8 / 713
  using the actual xcb/OpenGL backend. The initial offscreen run selected software
  and failed the existing GPU precondition; it is not counted as passing proof.
- Production-size routed captures and the real Cello app capture were inspected:
  the Envelope remains aligned/clipped, direct navigation retains its authored
  points/curve, and the notifying scrollbar updates. `native-final.png` is
  1920×1016; the real app exits 0. No assertion, leak or QML diagnostic was found
  in these native/routed logs.

The refactor pass inspected complete production changes and confirmed shared
geometry/navigation/marker rules remain authoritative. New domain view helper:
100cpp/50h. Domain parent: 836cpp/109h with the cohesive >800 review above; Qt
facade: 234cpp/97h; input item: 323cpp/63h. No new type/kind switch or scalar math
in a visualization hot loop was introduced. `git diff --check` passes. The Cycle
V2 architecture audit runs successfully; this slice changes no V2 production file.
`clang-tidy` is unavailable. Existing user V2/TDD/build changes remain separate.

Qualification: the C1 lastMouse/action bookkeeping, highlighted-corner enum and
fixture-only texture grip are consumed but have no invented native shadow fields.
The original wheel sentinel is not treated as a native pointer event. Only
semantically supported fields are compared; cached box behavior is independently
proved through actual subsequent press admission. Down's one trailing lookup is
allowed and observed, while both movements have zero lookups.

Next visible Envelope work is its original colored hover/reshape feedback and
curve reshaping, then remaining authored gestures and chooser. Middle navigation
does not count as completion of these workflows.
