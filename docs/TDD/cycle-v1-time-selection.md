# Cycle v1 Time 2D authored selection

Status: implemented and verified as a bounded frontend slice. This slice adds authored
intercept/free-point geometry and real hover/click/Shift selection to the existing
Time 2D viewport. Hidden-topology dragging, creation, reshape, depth-line rendering,
Envelope topology and 3D tools remain separate named slices. Unsupported authoring
intents must be rejected before any selection or write.

## Authority and shared boundary

`WaveformInter2D` supplies Phase/Amp with hidden Time/Red/Blue, the source group,
Scratch eligibility and the original Time rasterizer. `Waveform2DModel` already
waits for canonical settlement and `TimeGraphicSource` owns its binding/seed/update
lifecycle. New interaction must consume that same prepared SnapshotView. Hover and
selection do not prepare DSP, rebuild guide tables or create a second rasterizer.

`Mesh2DSelection` extracts the remaining `Interactor2D::locateClosestElement` body:
nearest intercept in X, strict free-point comparison, null-cube previous-intercept
fallback, original phase matching and closest-corner lookup. Existing
`MeshSelectionGeometry` owns all distances, phase matches and corner choice. The
result preserves original raw candidate-index change detection; a free point can
replace the nearest intercept without replacing the comparison's original index.
Cached hover remains authoritative at press, and the trailing locate occurs after
selection and its moving frame have been established.

`Interactor::updateDepthVerts` supplies the other numeric extraction: raw hidden
base/depth ranges filter ownerless vertices in durable order and retain the exact
alpha recurrence. These raw ranges differ from interaction morph: the latter uses
`Interactor::getModPosition`'s ignored-Time and Scratch-time adjustment, shared once
through `Mesh2DSelection::interactionMorph`. Both callers supply literal facts;
neither the native owner nor a QML adapter may copy either policy.

C1 delegates these bodies and deletes the obsolete `setExtraElements` corner
adapter (no repository overrides). `PointListInteraction` continues to own click
and Shift selection disposition. Existing `closestOwner`/`linkedTargets` own linked
frame membership; `PointOverlayPresentation` owns point/current/selected paint
facts. Hidden intercept rendering must retain the original non-null-cube filter,
not use the Guide point-list paint population.

## Ownership and operation costs

The shared core is quiet and borrows only admitted mesh/snapshot/query facts under
the caller's existing model/render lifetime. The native owner pins a durable layer
identity and checked vertex identity/index; load, replacement, layer change or
preview retirement ends input before old storage is deleted. QML receives owning
world coordinates and selection/current flags, never mesh or cube pointers.

Prepared free-point work is O(n*h), h=3 here, plus O(i+d) local geometry publication.
Original hover is O(i+d+8) for a cube-owned hit. A null-cube intercept
retains its existing O(n) durable phase-match scan, and empty prepared data falls
back to O(n*h) closest-vertex search. Down/release add original selected linked-frame work O(k*owners/links), with
no whole-mesh copy, JSON/XML work, DSP preparation, undo action or dirty change.
Build direct pointer/index facts while preparing the required point product; no new
O(n) mesh-index search may appear at each press. Navigation reprojects owning
products without querying mesh topology or preparing source samples.

## Proof and completion

Before accepting the slice, run an independent actual C1 trace for cached A-hover /
B-press ordering, null-cube/wrapped intercepts, ownerless/free-point ties, empty-data
fallback, Shift selection and Time/Red/Blue/Scratch context. Shared tests compare
against the frozen original recipe, including alpha/order and raw changed facts.
Native/UI tests must use real saved data, verify owning paint and original selected
cube/Morph feedback, retire held input on load/selection/preview, and assert zero
canonical/source preparation, copies, history and dirty work on hover/click.

Colored depth lines are deliberately not approximated here. Original
`Panel2D::drawDepthLinesAndVerts` and `Panel::createLinePath` require their own shared
numeric preparation/projection extraction, retaining guide/Scratch tables, straight
gradient fallback and Red/Blue half-pixel offsets. Guide has no equivalent hidden
source-depth path; its completion does not establish Time depth-line parity.

## Integration and responsibility checkpoint

The independent C1 trace passed before delegation: 1 case / 339 assertions in
`build/time-points-original-sticky-baseline.log` (the earlier 328-assertion trace
is `build/time-points-original-baseline.log`). Actual WaveformInter2D events prove
cached A-hover/B-press ordering, linked Shift frames, unchanged vertices/raw Time
snapshot/Guide fills/history, retained numeric indices across the real
Waveform3D layer-selection reset, and cached corner retention across a same-slot
Red morph/raw preparation. These baselines establish original behavior, not the
result of comparing two newly delegated callers.

Shared extraction is implemented and verified by the evidence below.
Mesh2DSelection is 129 cpp / 63 header lines: prepared hit assembly, raw hidden
range capture/filtering, ordered selected frames, and interaction morph adjustment.
Inner nearest/phase/corner/owner/link geometry remains in MeshSelectionGeometry.
C1 Interactor2D delegates hit assembly and deletes setExtraElements; Interactor
delegates free points, selected linked frames and adjusted morph. Frame aliases
are deliberately retained: addToArray did not deduplicate selected/link expansion.
The legacy getVerticesToMove caller now supplies literal link facts to the same
linkedTargets eligibility boundary. A missing repository reports links disabled
in isDimensionLinked, preserving the existing no-repo helper tests without
repeating cube/start/hidden topology predicates in callers.

PointOverlayPresentation::copyIntercepts now accepts a hidden-dimensions fact,
centralizing C1's non-null-cube population filter. Its owning product trims to that
logical count. The original Panel filled only numGood entries but passed the full
buffer to drawScaledInterceptPoints, whose count argument was ignored. Trimming
stale trailing slots is a bounded source-buffer correction, not a new visible-point
policy. The existing 3D entry point remains outside this change.

Native TimePointEditor (377 cpp / 68 header lines) owns checked identity/query/
selection/publication, not rendering algorithms or DSP. awaitPrepared blocks input
across the canonical queue while retaining checked cached corner facts and owning
geometry. Same-binding raw morph refresh keeps that corner until a locate; durable
retirement clears vertex/cube while preserving numeric current indices exactly as
PanelState::reset does. The initial intercept and free indices are both zero.
Pointer-to-index feedback uses a direct map built alongside geometry preparation;
selected feedback is O(1). The session callback publishes Selection/EditState/State
only, without Geometry, dirty or history changes. PresetSession grows 1128→1137
lines for composition/routing; no selection algorithm is added to that existing
oversized orchestration file.

Rendering retains established depth order: history and gray intercept line below
the current fill; point overlay at z2; original scales/title at z3; Guide's
final selection/Pencil presentation at z4. Colored source depth paths remain
unimplemented and are not replaced by an approximation in this slice.

Measured C1 responsibilities shrink: Interactor 2138→2080 cpp lines; Interactor2D
440→371 cpp / 45→44 header; Panel 1146→1133 cpp. PointOverlayPresentation is
148→154 cpp / 81 header lines. The removed bodies are delegated policy, not
retained compatibility copies. The shared locator still receives separate projection
bounds and input-host normalization metrics, as required by closestCorner's existing
independent host-metric proof. No new node-kind switch, mesh snapshot, history host,
scalar standard-math visualization loop or DSP preparation coordinator is introduced.

The interaction-morph assignment retains original SmoothedParameter semantics:
ignored-Time and Scratch assignment change its target only. With smoothing active,
implicit float conversion still reads the raw current value; with smoothing
inactive it reads that assigned target. The shared helper must not snap or use
setValueDirect to make the adjusted target immediately current. Focused shared
coverage asserts current, past, target and float conversion in both smoothing
modes, while preserving the original Scratch query admission and count.


## Verified evidence

Ubuntu standalone-debug, GCC 11, Qt 6.5.3, six build jobs. All350 native model cases /
307576 assertions pass (two already-tracked VisualDsp.cpp:32 guards in the broad
run). Final Time/Guide model coverage passes 31/31979; final C1 Time/Guide coverage
passes 14/33211; new and mature shared selection passes 13/182702. Focused rendering
passes 23/7370, both no-legacy boundaries pass, and43 routed Qt phases pass across
Time 5, Guide 15, waveform 8, Envelope 8 and processed 7. Three Time workflows include
real Downfall edge points and a real Cello guided interior selection with magenta
pixel proof, quiet canonical/raw/history counts and held-input retirement.

The shared chart passive hover now lives once in WaveformCanvas and drives the
waveform's externally owned hover fact, preserving scales/help/history when Time
input covers the plot. Standalone waveform items retain native hover events. The
old rendering assertions tied to immediate sibling parentage now check relative
paint order across scene branches while retaining alpha/pixel/lifecycle checks.
Source behavior and production-size captures are linked from
`build/qt-time-points-integrated/manifest.json`. The actual 1920×1016 app launch is
clean. Whole-Time-panel pixel parity remains unestablished until the original
colored depth paths are rendered; no substitute path is shipped here.
