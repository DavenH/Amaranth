# Cycle v1 Time and Guide middle-button zoom

Status: implemented and verified. Time and Guide accept real Selector middle
capture, retain original box pixels and scrollbar ranges during direct navigation,
and focus the original scalar inspector. Full frontend parity remains incomplete.
Evidence: `build/qt-middle-zoom-integrated/manifest.json`.

## Visible workflow and authority

Restore inherited Selector middle-button horizontal zoom on the actual Time and
Guide canvases. The current native pointer adapters already translate a middle
button, but both input items accept only left/right buttons and their editors
reject `SelectorAction::MiddleZoom`. Keep Pencil-middle behavior idle as in C1.
Do not add mesh creation, another edit action, DSP preparation or a general gesture
framework for this view-only operation.

`PointListInteraction::selectorAction` already owns button precedence: left/right
actions take precedence over middle; middle alone reaches MiddleZoom. The mature
numeric authority is `Interactor::doDragMiddleZoom`:

- Its ratio uses the difference between current and previous **world Y**, after
  the original integer-pixel pointer conversion; it does not use raw pixel delta.
- It multiplies the current width and clamps it to `[0.001, xMaximum]`.
- It inverts the current local X using that **new width**, then multiplies by
  `xMaximum - width` and clamps X to `[0, xMaximum - width]`.
- Y, height and the four limits remain unchanged. This is neither the wheel
  anchor algorithm nor a generic rectangle constraint operation.

Original `Interactor::mouseDrag` updates last/current pointer before this method,
then performs existing coordinate feedback and repaint. It does not change mesh
values, selection, dirty state, undo or source resources. C1's normal OpenGL panel
registers the Interactor as a mouse listener, so middle reaches this branch. The
separate `PanelInputHostComponent` default left/right gate does not define the
shipping OpenGL panel's behavior and must not be mistaken for a disabled workflow.

## Direct view mutation and cached selection

Middle zoom directly mutates `ZoomPanel::rect`; it does not invoke
`ZoomPanel::panelZoomChanged`, scrollbar synchronization, `doZoomExtra` or
`resizeFinalBoxSelection`. Existing finalSelection/corner pixels therefore remain
cached through movement and release. Wheel zoom takes the notification path, but
its box effect depends on the original virtual boundary: `Waveform2D::doZoomExtra`
is explicitly a no-op, so Time wheel also retains these pixels. Guide inherits
`Panel::doZoomExtra` -> `Interactor::doZoomExtra`, which refreshes the final box.
Characterize both surfaces rather than silently substituting a universal wheel
refresh for middle's cached selection.

The scrollbar start/size facts are cached separately from the live zoom rectangle.
C1's direct middle mutation also bypasses its scrollbar-range updates; native
`scrollZoom` retains those scalar facts until a notifying view change. Both routed
canvases check the actual thumb start/size and getters through two middle moves,
then their update on wheel notification. This is not a second curve view or a
source publication: the renderer continues to use the live zoom.

Original `Interactor::mouseWheelMove` also returns immediately after Shift-pan's
direct rectangle mutation and constraint. It skips box and scrollbar notification
on both surfaces. The viewport's shared `DirectNavigation` tag therefore covers
middle drag and this existing pan route; ordinary wheel zoom and scrollbar
commands retain `Notifying`. No navigation formula or source-kind policy is
duplicated by this distinction.

Native `WaveformViewportModel::applyZoom` currently applies full constraints and
reprojects its owning products. `SelectionGesture::ensureView` and
`SelectionOverlayPresentation::projectCorners` also rebuild boxes when a view tag
changes. Their ordinary behavior cannot substitute for C1's direct middle path.
The implementation needs a narrow explicit view-only publication that preserves
cached pixel corners while retagging their view facts. A later selection/resize
boundary may refresh them; wheel must preserve each surface's actual virtual
policy (Guide refresh, Time no extra refresh). Keep that lifecycle in the existing
selection/viewport owners; do not copy box geometry into Qt input.

## Shared extraction and ownership

Move only the mature numeric body into existing `ViewportNavigation`, proposed
`middleZoom(ZoomRect&, Bounds, int localX, float previousWorldY, float currentWorldY)`.
Reuse `ViewportGeometry::invertX` after the width write. C1 retains SimpleRepaint
and delegates the numeric body; delete the replaced expression/clamp statements.
No PathRepo, mesh, source-family switch or toolkit pointer belongs in this helper.

Native view capture should retain the selected viewport/binding, previous world Y
and its token. Existing input transport forwards accepted middle down, two updates
and completion; numerical policy stays shared. The existing point editors retain
their semantic edit owners. A view gesture must not acquire a history action or
retire an unrelated action by synthesizing an edit. Settle any already-held input
through its existing authoritative boundary before accepting a new capture.

The original Interactor and OpenGL input host expose no true ungrab/capture-loss
callback. `mouseExit` clears hover flags but keeps MiddleZooming and the accepted
view; a later real drag still updates it, and mouseUp is the usual completion.
Native ungrab/focus loss explicitly ends its toolkit capture while retaining the
accepted zoom. Do not invent inverse zoom or claim an original cancel callback.

## Native boundary plan

The two domain editors expose the same narrow facts:
`captureViewTarget(context)`, `isViewTargetCurrent(target)`,
`viewPointer(context, target)`, `directViewChanged(context)` and
`notifyingViewChanged(context)`. Admission remains with each existing source and
the shared Selector intent; Pencil-middle is idle. These operations neither
reserve an edit/history token nor scan authored points. A captured LayerTarget
continues to guard load, layer, source and tool retirement.

Accepted middle down also reuses the original universal focus notification so
the scalar inspector follows the canvas. That callback may synchronously retire
or replace its caller. Facades pin their curve and expected input receipt around
the domain call; the helper and input item recheck weak owner/viewport/source,
capture serial, binding and actual capture admission before adopting it. The
focus notification does not acquire a history gesture or prepare source data.

The Qt facades capture the accepted target and initial world point. For movement
they reuse the existing input receipt and feedback sequence: pin published Time
columns before the quiet domain `viewPointer`, pass its accepted world point to
the local viewport operation, then publish and emit coordinates through the
existing reentrancy guard. There is no second pointer inversion or hit search.
The stored world point is the pre-zoom point, matching original showCoordinates.

`MiddleZoomCapture` is a small toolkit-only collaborator for both existing input
items. It owns the captured owner/viewport, checked target, prior accepted world Y
and the weak numeric curve-source identity. The existing input item retains raw
local position. Capture and its cache listener require the viewport to retain the
facade's actual curve source; a replacement on the same viewport cannot adopt the
old input or retag the old source. Content generations are not view leases.
It keeps view capture independent of the existing edit
token. Ending or losing it retains the view; Guide's edit cancellation must not
inverse another gesture merely because middle capture ends. The existing
`pressed` notification covers either capture and retains the current passive
hover handoff contract.

The proposed viewport hook is a single owner callback corresponding to the
original ZoomListener boundary. After installing the immutable viewport snapshot,
it calls the captured source's cache method before public presentation signals.
Direct middle retags cached pixels on both sources. A notifying zoom retags Time's
cache and refreshes Guide's box through its existing owner. The cache methods do
not call pointer conversion again: SelectionGesture receives literal viewport
facts and Guide refresh uses the stored world point. Snapshot identity and
QPointer checks suppress outer signals after deletion or reentrant replacement;
old input teardown cannot unregister a successor's callback.

The concrete toolkit collaborator is
`cycle-qt/src/presentation/MiddleZoomCapture.{h,cpp}`. Both existing input items
delegate its checked capture and listener ownership; the Time changed-listener
tests view admission separately from edit-token activity, and Guide capture loss
ends the view helper without invoking edit cancellation. Raw pointer handoff
continues through the existing `pointerPosition`/`pressedChanged` facts.

Both facades expose `captureView` (target plus initial world),
`viewTargetCurrent`, `updateView` and the named source cache hooks. Their existing
ordinary pointer apply routine now accepts a quiet operation and optional
`void(Vertex2)` viewport continuation. It still owns receipt/Time-column pinning,
publication and reentrant feedback delivery for both ordinary and view input.
An accepted clamped or zero-Y move remains accepted even if the viewport returns
no changed rectangle. No second feedback-framing policy was introduced.

Source feedback now preserves the shared original keys and mouse-usage facts.
The single capability translation lives in Main's `showAuthoringFeedback`, used
by both authoring model connections: omit the unimplemented A-deselect shortcut, retain
literal other usage flags, and expose middle only while the existing global tool
owner reports Selector. The same `authoringMiddleAvailable` fact feeds both
canvases' entry/navigation help. Pencil remains idle for middle and does not
advertise it. Neither a formatter nor a per-source eligibility branch belongs in
this Qt capability translation.

The domain implementation keeps pointer conversion and view-cache mechanics in
`TimePointSelection` and `GuidePointSelection`; editor wrappers supply only
current source/tool admission and the existing shared Selector action. Their
view operations never acquire a history gesture or action. Accepted middle-down
uses the existing lifetime/batching operation while notifying the prepared scalar
context, matching C1's universal `InteractorListener::focusGained` delivery at
`Interactor::mouseDown`. The operation creates no history entry. A missing scalar
context is prepared through its existing source owner before focus delivery;
ordinary movement does not repeat that inspection. `SelectionGesture::retagView`
updates only its retained viewport, and `viewExtentChanged` compares existing
bounds/normalization facts in O(1). Time's notifying path refreshes the box only
when those extent facts change; a zoom-only wheel notification retags its pixels.
Guide's notifying path uses its original box refresh. This extent distinction
preserves `Panel::panelResized` (`lib/src/UI/Panels/Panel.cpp:364`), which explicitly
calls `resizeFinalBoxSelection` even though Time's `doZoomExtra` is a no-op.

The cache hook carries the newly installed viewport and the already-retained
world point. It must not call the existing context conversion after zoom: doing
so would replace the original pre-zoom currentMouse used by the readout. Binding
and Selector-tool checks remain source-owned and invalidate held view input on
document, layer, effective-source or tool replacement. There is no copied
selection geometry, source-family switch in Qt, or new generic input framework.

The domain responsibility review measures Time editor 827 -> 854 lines, Guide
editor 910 -> 942, source selection helpers 260 -> 298 and 303 -> 336, and
SelectionGesture 287 -> 303. The large parents add only checked source admission
and named delegation. Existing pointer conversion is moved out of them into
their source-fact helpers and uses the shared viewport inverse once at each
existing conversion site. Cache construction/retagging stays with those helpers
and SelectionGesture; arithmetic remains in ViewportNavigation. Guide's existing
Selector classification is named once and reused by semantic press and view
capture. View movement does not acquire a SessionHistory gesture, perform authored
hit lookup, copy selected coordinates or prepare source data. A missing context
at down may copy only the selected facts through the existing scalar owner.
Scoped diff whitespace and hot-loop checks are clean. The parents retain
source admission, publication and lifecycle orchestration; numerical navigation,
pointer conversion and selection caches remain in their named collaborators.

Source helpers retain the actual raw pointer, modifiers and minor-grid facts at
accepted input conversion. A later view callback replaces only bounds and zoom
in those retained facts; its bounds-only payload is not a new pointer event.
Time's accepted scalar box refresh consumes the retained world point directly,
so it does not reinvert the last pixel under the newly zoomed view. Guide's
retained selection context likewise keeps its input pointer and command/Alt
facts. This keeps view publication from changing subsequent authoring context.

## Costs and proof

The numeric operation and its captured view facts are O(1) at down, each update
and completion. Accepted down also delivers the original scalar focus inspection,
which is O(k) in the selected/expanded targets and reuses the prepared context.
Original Interactor down additionally performs its existing selected-frame and
authored-hit work before/after classification; native must not add a full-mesh
scan to view capture. Reprojecting retained visible curves, grid and
overlays is required local rendering work, separate from source preparation.
There are no sample/column copies, Guide Single/bulk fills, canonical stages,
mesh/vertex copies, serialization, history entries or dirty edits caused by zoom.
Each wheel view change owns one O(1) box-view metadata publication/read. The existing
two-wheel Time overlay regression therefore requires exactly two metadata reads;
its geometry/sample copies, index visits and source preparation remain unchanged.

`TestAuthoringMiddleZoom.cpp` uses real Cello Time and Guide panels, actual selected
vertices and original input methods. It records down, two moves, held exit,
release and a real wheel contrast without copying the zoom formula. Versioned
capsules contain current/last/start world positions, all raw zoom fields, viewport,
final box/corners/grip, selection IDs, mesh values, raw curve and operation/history
facts. Optional byte comparison verifies extraction against separately frozen
original capsules; no synthetic painter or new GL framework is introduced.
Its setup explicitly selects Time/Guide layer zero, disables snap, enables all
three links and sets Time seed 713 before explicit preparation; restored global
settings and ambient noise state do not determine the reference.

`CYCLE_MIDDLE_ZOOM_EVIDENCE_DIR` writes captures;
`CYCLE_MIDDLE_ZOOM_ORIGINAL_DIR` reads an immutable original directory. Do not
overwrite that original input during extracted/native verification.

Before implementation freeze the old executable, sources, binary captures and
assertion-free result. Then require exact zoom/pointer/cache parity, real native
two-move input on both surfaces, retained-view ungrab, unchanged mesh/history/DSP
counts, original wheel regression and production-size app evidence. Keep the
remaining Time hidden-topology creation/Pencil workflows as separate later slices.

## Defined wheel reference repair

The first fixture declared MouseWheelDetails without initializing its POD flags.
Its accidental smooth branch made only the wheel contrast invalid. Zero-initialize
the event, rebuild the corrected fixture with the separately frozen ORIGINAL
Interactor object inserted ahead of the library, and retain that executable and
build provenance. The original middle body must not delegate to the new helper in
this oracle. Compare all ten non-wheel capsules against the initial archive before
accepting the two newly defined wheel capsules. Production math is unchanged.

## Verified outcome

The independent corrected original passes 1 case / 82 assertions; extracted C1
passes 1 / 152 with all twelve capsules byte-identical. Shared middle/wheel checks
pass 4 / 40. Native middle/feedback/viewport checks pass 20 / 5888, including
original numeric comparisons, two real moves, wheel/pan cache policy, source/load
retirement, retained scalar pointer context, inspector focus and unrelated active
parameter ownership. Related source/selection/Console/scalar checks pass 55 / 34974.

Full real-QML Time passes 17 phases and Guide 17, including focus-callback
successor capture. Native cases also cover curve retirement during focus/publication. Production-size captures show
the actual selected boxes and both surfaces. The actual Cello app launches,
captures at 1920x1016 and exits cleanly; final CycleQt no-legacy boundary passes.
The architecture audit exits zero with existing V2 size warnings, touched-file
responsibilities and hot loops were reviewed, and diff whitespace is clean.
Clang-tidy is unavailable. Scalar controls retain their original dirty/no-undo
policy; this view-only slice does not change that separate contract.

Next visible slice: original Time opposite-button point creation, continued drag,
and membership/coordinate undo/redo. See `cycle-v1-time-point-creation.md`.
