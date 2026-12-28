# Original 3D right-click selection clearing

Status: bounded ClearSelection slice implemented and verified.
Right-click clear works on Waveform3D Time/Red and Magnitude/Phase Spectrum3D,
including Idle completion and the original alternate-button held continuation.
Connected selection remains a separate bounded slice. Full frontend parity is
still incomplete.

## Authority and visible scope

PointListInteraction::selectorAction owns admission and priority. Right inside
the cached selection box without Shift clears before Command is considered.
Thus Command-right inside clears; it must not select connected vertices. Default
Shift-right selects a marquee; alternate right-selection preference retains its
existing Shift-toggle behavior. Left handles and unsupported creation/Reshape
retain their established dispatch.

Interactor::mouseDown prepares all frames, cornersStart and pivots and emits
selectionChanged before dispatch. setMouseDownStateSelectorTool then clears only
the global logical selection, selectedFrame, final box/corners and highlighted
edge, sets SimpleRepaint and chooses Idle. It retains singleXY, singleHorz,
singleAll, current IDs, pivots and cornersStart. doExtraMouseDown does nothing
for Idle; focusGained follows the clear, then refresh and the trailing physical
pointer locate. Clearing does not emit a second selectionChanged or call the
opposite interactor's local update.

Idle mouse-up skips the selected-frame/focus/bounds block, including when a
foreign source event has repopulated logical selection. It still invokes the
unconditional Waveform/Spectrum physical audio-enablement hook, resets transient
marquee bounds and completes the original repaint. Release coordinates do not
become another authored update. Quiet capture loss must not invent physical up.

## Held continuation and history

Interactor::mouseDrag owns the important preference distinction. With default
left selection, a held right button after Clear stays Idle: two movement events
update pointer/FirstMove facts without geometry, DSP, inverse or dirty edits.
With SelectWithRight enabled, its first held event promotes Idle to
DraggingVertex, even at zero displacement. The existing point path adds the
trailing current when absent from logical selection, rebuilds frames, starts
history on that first event and emits the original notifications. Subsequent
movement and physical completion use the established MeshPointDrag and shared
source-effects path. Do not restrict this legitimate continuation to a click.

The alternate route records one affected-coordinate inverse after two accepted
movement updates, independently of an earlier Delay action. Static/inert clear
must preserve any earlier action and must not create an inverse. No whole Mesh,
Vertex-owner snapshot, serialization or new preparation coordinator is allowed.

## Shared reuse and ownership

Reuse PointListInteraction dispatch, SelectionGesture's logical/box operations,
SurfaceSelectionFrames' owning numeric frame products, MeshPointDrag's retained
capture and SurfaceEditEffects. A narrow clear operation on the surface frame
owner may clear selected frames while retaining the three moving frame vectors
and pivots. SurfaceSelectionFrames::clear, Interactor::resetSelection and
clearSelectedAndCurrent are broader retirement operations and are unsuitable.
Literal container and presentation-fact translation is sufficient; no new mesh
algorithm or general command framework is needed.

Retain the original action's physical-release disposition through capture.
The generic no-movement click release currently refreshes frames/focus/bounds;
the cleared Idle receipt must skip that phase. Once actual movement promotes
it to point dragging, use the existing moved release path. Keep source epoch,
receipt token, prepared-gap and callback fences separate. Revocation must happen
before borrowed vertices disappear; stale up must not affect a successor.

The stable end state removes ClearSelection from unsupported surface dispatch
and removes the implicit assumption that every non-group/no-move receipt is
ClickSelecting. It adds no copied traversal, renderer, DSP or source policy.

## Cost contract

Down retains C1's existing current/logical frame expansion, owner queries and
notification. Clear adds only destruction of the affected logical and selected
frame entries and the small box product. It does not rebuild moving frames,
read canonical samples or scan unrelated layers/resources. Idle movement and
up perform no mesh preparation or history capture. Alternate held movement
retains the already documented point-drag phase costs and semantic inverse.
Count copies, preparation, stage work and notifications separately from timing.

## Independent reference gate

Before production edits, archive the authority paths from the preceding group
receipt. The 46-file baseline is archived at
build/qt-surface-clear-integrated/c1-source-before/receipt.json (HEAD 660a68d7),
including Interactor/Interactor3D, PointListInteraction, MeshClickSelection,
Mesh2DSelection/selection presentations and physical release hooks. Preserve
source and executable hashes. Add TestSurfaceClearSelection.cpp and reuse
OriginalSurfaceFixture plus OriginalSurfaceInteractionTrace without changing
their prior bytes or actions.

Two cases bound the new matrix. The first covers four configurations and both
button preferences: real three-point box setup, static right clear and Idle up,
Command priority, retained frames/pivots/corner starts and unchanged raw/stage/
history facts. One WaveTime route sends a real opposite 2D click between clear
down and Idle up, explicitly qualified as a reentrant source-event probe rather
than normal physical capture. It verifies no new surface focus or bounds phase
and arms actual stale voice enablement before physical up. The second covers
two inert default held updates versus an alternate zero first event plus two
changed updates, physical up and complete transform/prior-Delay undo/redo.

Write clear-* names with .clear.json via CYCLE_SURFACE_CLEAR_EVIDENCE_DIR. Repeat
with CYCLE_SURFACE_CLEAR_ORIGINAL_DIR plus a separate evidence directory, using
the [original-surface-clear] filter. An optional
CYCLE_SURFACE_CLEAR_SETTLED_SOURCE=1 invokes the actual original Playback post
callback once against settled inputs, preserving the existing qualified
spectral raw reference. Cold primary phases remain independent evidence.

Record all six values, topology, current IDs, four ordered frame lists, origin/
lastValid, pivots, cornersStart, final box/corners, highlight/action, callback
ordering, inspector owner, owning raw/paint, detail/movement flags, source stage
hooks, copy counters and history. Direct method counts remain qualified as
unavailable where the existing writer says so. Seal exact first/repeat and keep
all prior group/point/click/overlay traces unchanged before implementing.

Native proof must replay those observed phases, preserve prior Delay and one
point inverse, and cover quiet tool retirement plus successor/stale up. Reuse
the existing source/focus/load retirement regressions. Actual Main needs default/alternate clear, Command priority, pointer current
and selected ink, empty inspector feedback and two held updates at normal and
minimum layouts after acknowledged resize/preparation. Run existing click,
group, point, inspector and history regressions, inspect responsibility/style/
operation counts, then commit this coherent visible slice and continue.

## Implementation and verification

The production change stays within the existing four frame/selection files.
SurfaceSelectionFrames::clearSelection delegates shared SelectionGesture logical/
box clearing and clears only selected frames plus owning logical paint. It keeps
the three moving lists and pivots. SurfacePointSelection admits the existing
shared ClearSelection action, captures the empty inspector context, focuses,
locates and retains the existing point receipt. A captured no-movement release
fact distinguishes ClickSelecting from Idle. Physical release and publication
use the existing checked callbacks before retiring the input token. Idle held
pointer facts update without hit searches or source preparation.

No mature C1 production code changes. Before implementation, all 46 archived
source hashes matched. The independent cold first/repeat contain 131 byte-exact
capsules: 2 cases /43,397 and 2 /43,659 assertions (repeat includes output checks).
The separately settled original matrix also repeats all 131 capsules exactly
with the same assertion totals. Its source/fixture/executable receipts and trace
hashes are in build/qt-surface-clear-integrated/manifest.json.

The focused native Clear cases pass 3 /628,499 assertions. The final related
model regression run passes 39 /3,746,419, no skips, including original point,
group, source, inspector and retirement behavior. Actual Main Clear input passes
6 at DPR1 and 6 at DPR2 (four data rows plus setup/cleanup), no skips. These cover
normal/minimum layouts, Command priority, actual selected-ink removal, two held
updates, exact mesh undo/redo and unchanged work for Idle movement. Pixel queries
use the actual grabbed image scale. The existing app workflows pass 19, zero
skips. The rebuilt actual app starts audio, captures at 1920×1016 and exits with code 0; final receipts are in the
manifest.

The refactor review finds no extra domain algorithm, frame reconstruction or
source-effect owner. SurfacePointSelection grows 620→629 lines; the frame owner
182→190; headers are 143/87. Their responsibilities and stable collaborators
remain unchanged. Modified production adds no scalar math loops. Whitespace,
clang-tidy project diagnostics and the two native presentation boundaries pass;
the V2 audit retains the existing 22 triggers, with no V2 production in this slice.
The final tests and review are bounded Clear proof, not whole-frontend closure.
