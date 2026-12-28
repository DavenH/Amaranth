# Cycle v1 native 2D curve Guide tags

Status: implemented and verified. Original colored Guide-channel tags now paint
from owning prepared facts in the Time, Spectrum and Envelope 2D canvases. The
shared C1 recipe and native text painter replace their former duplicate bodies.
This bounded slice does not establish full frontend parity. Evidence is in
`build/qt-curve-guide-tags-integrated/manifest.json`.

## Current checkpoint and sealed evidence

The accepted original fixture `cycle/src/App/tests/TestCurveGuideTags.cpp` is
397 lines, SHA256
`2f170d3865b9c5e88de6e6e7c0bcec0e14e08f156a5bff95ac918d9e495100bd`.
The frozen preproduction receipt contains 334 inputs / 1,354,816 bytes at
`build/qt-curve-guide-tags-integrated/c1-source-before/receipt.json`, based on
`e782f70e465c8d5c6cc6dc12251a049b44e47622`. First C1 run passed 2 cases / 137
assertions; repeat passed 2 / 143. Both JSON files total 137,079 bytes and are
byte exact. The frozen executable SHA256 is
`ab14e8feaf77d3b70dcc77c9f73db1199b9d9790ab4d706fea2cca30ea5174b5`.
Results, file hashes and source-change checks are in `c1-first-run.json` and
`c1-repeat-run.json` in the same package; the original logs are
`build/curve-guide-tags-original-c1-{first,repeat}.log`.

`curve-guide-tags-projection-v1.json` records genuine Cello Time and Phase
prepared curves, exact ordered texture rectangles/colors at 1x/2x, two actual
ZoomPanel updates, offscreen placement and Time hover/Scales gates. SatBass2 Phase
is an explicit empty-source control: zero cubes, curves and tag commands. It is
not a positive Phase rendering fixture. `curve-guide-tags-mapping-preview-v1.json`
records the actual Inspector Amp assignment alongside an existing Phase Guide,
two ordered dimensions on the same cube, and typed source chooser preview/restore.
It preserves C1's known initial assignment skip, then uses actual undo/redo for
the first write; no backend fix or extra preparation producer was introduced.
These receipts observe CPU toolkit submissions, not GL uploads or font rasterization.

Actual Main RED passed two lifecycle cases and failed normal/minimum only at
missing `timeCurveGuideTags`, with zero skips. The receipt is
`build/qt-curve-guide-tags-integrated/qt-red.json`; its frozen 326-line fixture is
under `qt-red-fixture`, SHA256
`c1e1fcc102b61c257031436f9736380fb9941fa6b13469f21baada7366609124`.
Existing surface tags also have independent pre-extraction baselines: DPR 1 and
2 first/repeat runs each passed 6 / 0 / 0 skips across normal/minimum and 1x/2x.
Each repeat's four surface image hashes match its own DPR's first run exactly;
cross-DPR raster hashes differ legitimately. See `surface-before-results.json`
and the four `surface-baseline-dpr*-{first,repeat}` directories in the package.

Rejected setup attempts remain archived. `preflight-fixture` preserves the first
compile attempt before the missing complete Admission include was added.
`preflight-gate-failed` preserves the 339-line run that incorrectly expected
SatBass2 Phase tags and an immediate C1 Guide assignment write. `preflight-second`
preserves the 393-line fixture, complete source receipt, log/report and passing
98,954-byte projection output; replacing the sole Phase mapping correctly failed
its multiple-dimension precondition. The accepted fixture instead adds Amp through
the real control, retains Phase, and keeps the original multi-tag assertion.
These corrections changed fixture setup/expectations only; no production source
changed before the accepted original gates.

## Integrated verification checkpoint

The final seven-target build exited 0. `model-final-run.json` records four native
cases / 606 assertions, including exact frozen Time/Phase placement, mapping and
preview/restore, atomic lifetime publication, and real Envelope Guide removal.
The Envelope case removes Guide 0 after an actual Amp channel-1 assignment:
tags remap to channel 0 while the nonempty numeric samples, raw snapshot,
vertical view and generation remain identical. It adds no authored preparation,
source copy or history entry; only the mature membership owner's one table
preparation for each surviving Guide occurs. `focused-results.json` records two shared cases /
49 assertions and the post-extraction original C1 run, two / 143. Both C1 JSON
files still match all 137,079 frozen bytes exactly.

The first 374-line native fixture and its strict failure/GDB evidence are retained
under `preflight-native-fixture`. It omitted the real Playback composition, so
the source Guide-noise seed changed curve.b.x before the shared projector ran.
The corrected fixture reuses existing SurfacePointDragFixture with Keyboard and
Playback, preserving every frozen expected rectangle/color without tolerance or
manual seeding. `preflight-shared-fixture` retains the earlier literal DTO whose
initial b.y used the assigned-frame value; each literal now matches its frozen
phase, with projected rectangle assertions unchanged.

`regressions-results.json` records these passing integrated gates:

- Source models: 75 cases / 59,864 assertions.
- Display metadata: 8 / 5,027; surface authoring: 6 / 209,948.
- Existing original-GL surface rendering comparison: 1 / 92.
- Prior DrawScales, Hover, PointSize and application-menu GUI fixtures at DPR 2:
  respectively 8, 10, 8 and 5 checks, with zero failures/skips.

All 11 NoLegacy tests pass (`build/curve-guide-tags-no-legacy.log`). Targeted
clang-tidy checks cover 11 production files with no new diagnostics. Seven
unchanged baseline-site warnings remain; their attribution is a source-site
comparison against `e782f70e`, not a separately executed baseline tidy run.
Explicit conversions preserve the original truncation/rounding; the signed -1
channel sentinel has a targeted documented check suppression. Before/after
receipts and attribution are under `tidy`.

The corrected full Tag GUI fixture first passed 8 checks at DPR 1, and the
separate actual-Main Phase/Envelope positive-paint run passed all 3 checks including
lifecycle (`build/curve-guide-tags-other-panels-dpr1.log`). Final full runs now
pass 9 checks / zero failures / zero skips at each DPR 1 and 2, including actual
Phase/Envelope colored-tag paint in normal/minimum layouts. Phase uses the real
domain control and genuine Cello tags; Envelope uses an actual point selection
and Inspector assignment. Final existing-surface baseline runs pass 6 checks
at each DPR. All eight per-frame facts match their pre-extraction raster hashes
exactly in `gui-final-results.json`; earlier comparisons remain in `gui-results.json`.
The packaged app starts audio, captures at 1920x1016 and exits 0. The final shared
graphic suite passes 98 of 100 cases / 293,748 assertions, with two explicit
optional-reference skips (selected-stage Time and width-493 C1 evidence).
Normal/minimum Time, Phase and Envelope scene crops, enlarged text, hidden tags,
retained 3D tags and the packaged app were visually reviewed. See
`app-and-graphic-results.json` and the final capture directories.

`preflight-gui-fixture` retains the first six GUI failures and their assumptions.
Corrections snapshot QRectF values with an explicit Qt.rect, distinguish isolated
grabToImage ink from ancestor-controlled effective visibility, and use real Cello
Guide choices rather than SatBass2's single Guide. Navigation accounts for the
existing one selected-cube lookup at middle-button down, then requires unchanged
work during both held moves and release. At the minimum 880x540 layout, the mature
Time chooser row has zero height. Tags and actual mapping are tested there; the
fixture raises the real window to height 800 for the chooser popup, then restores
540 and verifies the original mapped tag paint exactly. This is not minimum-size
chooser-popup coverage, and no product behavior was changed to satisfy these
fixture assumptions.

## Visible scope and original authority

Deliver the original colored Guide channel numbers along authored 2D curves.
`lib/src/UI/Panels/Panel2D.cpp::drawGuideCurveTags` is the authoritative roughly
66-line recipe. Panel::render calls it after the name and virtual scale labels,
only while the panel is hovered and raw DrawScales is nonzero. Tags do not follow
ViewVertsOnlyOnHover; disabling that option does not make tags appear outside.
They are decorations, not new hit targets, selection or an editing tool.

Panel2D borrows one rasterizer SnapshotView and its curves, captures
Interactor::meshElementAdmission(snapshot), and checks admission before touching
a nonnull curve.b.cube. For admitted deformed cubes it reads guideCurveAt for all
six dimensions, in original order. A tag is submitted only for a channel inside
the existing 32-entry Guide-tag atlas. Empty atlas returns without drawing.
Guide/effect point-list curves normally have null cube links and produce no tags;
do not invent cube ownership or a tag when the actual prepared source has none.

The location is based on already-prepared curve.b.xy and curve.tp.d, not a fresh
curve evaluation, authored vertex corner, surface intercept pair or sampled
polyline. Preserve the complete original arithmetic:

- Project both anchors through ViewportGeometry using the current full Bounds
  and ZoomRect. This preserves panel padding and the original panel-height clamp.
- Call existing Geometry::getSpacedVertex(1.5f * firstAtlasHeight, d, b). Its first
  argument is int: truncate before the existing spacing calculation. Do not use
  the 3D recipe's -6 spacing, anchor offset or float-distance approximation.
- Start cumulative width/count at zero per curve. x is anchor.x+width-2; y is
  min(panelHeight-tagHeight, anchor.y-tagHeight/2+(count odd ? 1 : 0)).
- Apply original roundToInt to submitted x/y; integer cumulative width receives
  each float atlas width with the original conversion. Increment count/width
  only for valid submitted channels, preserving duplicates and dimension order.
- Keep the six original dimension colors and texture-source rectangles/metrics.
  Do not sort channels, center the group or clamp it to a new visible rectangle.

No Guide waveform sampling, gain arithmetic, rasterization, topology mutation,
history, dirty mark, focus change or source preparation belongs in this recipe.

## Shared extraction and C1 deletion

Add a narrow CurveGuideTagPresentation core under lib UI/Presentation. Its
prepare(curves, cubeAdmitted) captures owning numeric anchors and ordered channel
facts only; it returns no Vertex/VertCube, Curve, Mesh, callbacks or borrowed views.
The predicate is invoked before isDeformed/guideCurveAt. Copying whole Curves
would copy their transform arrays unnecessarily; retain only b.xy, tp.d and the
six channel values needed by the mature projector.

project(prepared, bounds, zoom, TagMetrics) applies the unchanged placement body.
Reuse Geometry and ViewportGeometry. Existing SurfaceOverlayPresentation::Tag
and TagMetrics already express dimension/channel/source/bounds/color output;
reuse that vocabulary rather than add a competing tag record. Share the existing
private surface tagColours palette with this core so the identical six colors
have one owner. Keep the 2D and 3D placement recipes separate and explicit.

C1 Panel2D retains snapshot/admission capture and renderer submission only:
prepare, project, then set texture bounds/color and drawCachedTexture for each
result. Delete its palette, curve/channel traversal and placement body after
delegation. Panel3D keeps its existing preparation/projector and output unchanged.
Neither caller acquires a new Guide table lease or changes rendering order.

## Native capture, storage and admission

Rasterization::SnapshotView already owns curves. Their b/tp.d numbers are stable,
but legacy cube pointers are not owning and must never reach Qt paint. Capture
channel facts under the existing quiet source/topology exclusion, then publish
shared_ptr<const Prepared>. A retained numeric snapshot alone does not keep its
former Mesh/cubes alive. Recheck source receipts before any topology dereference.

Keep tag publication independent of point-input state. NumericCurveSource owns
a separate CurveGuideTagPublication containing shared_ptr<const Prepared> and
rawPointSize (default 1). Return it by value from curveGuideTags(); the shared
pointer owns its numeric data. Null Prepared means no available tag publication;
an owning empty Prepared means a certified source has no tags. Each existing
CurveModel captures at its completed source boundary, outside paint/input policy.
No new source-family coordinator or callback dispatch table is needed.

## Atomic source, tag and font publication

Add a trailing optional<CurveGuideTagPublication> argument to existing publish,
publishLayers and publishState. Omitted means preserve the current tag publication;
an explicit {nullptr, rawSize} clears it. publishCurveGuideTags(publication) is
the small tag-only wrapper through publishState(currentState, publication).
Tag equality is owning Prepared identity plus rawPointSize; no numeric equality
scan, new public freshness token or tag state inside CurveLayer/CurveMetadata is needed.

Each source entry computes change flags, installs every changed layer/state/
metadata/tag/font fact, then invokes callbacks. Emit existing changed first when
numeric/state/metadata changed; use QPointer to guard the subsequent independent
curveGuideTagsChanged. Both notifications observe coherent current source facts,
including under reentrant load/publication. No member writes occur after either
callback. A tag-only change emits only curveGuideTagsChanged and does not advance
numeric generation/metadataRevision or invalidate the viewport's curve/grid.
Repeated identical publications remain quiet; numeric early returns must also
consider whether the supplied tag publication changed.

Each CurveModel supplies new numeric layers and their captured tag publication
in ONE existing source call, never sequential curve-then-tag calls. Metadata-only
Point Size delivery reuses Prepared and supplies the current raw setting in the
same state/metadata call, even while point input is unavailable or previewed.
Coalesced font/Scales changes retain both facts. Existing caller lifetime/target
guards still apply before capture/publication and after source callbacks.
Default preservation is for state/metadata updates. Audit every Time/Spectrum/
Envelope publish branch: numeric clear, retire, unavailable or unadmitted empty
must explicitly clear Prepared; a certified empty source publishes owning emptiness.

Audit every Time/Spectrum/Envelope numeric clear, retire and unadmitted-empty
publication. These paths explicitly supply null Prepared; the default preserve
behavior is for retained state/metadata updates. A new curve cannot accidentally
inherit a previous binding's tags merely because its producer omitted this fact.

## Certified display storage

Actual caller tracing matters: TimePointEditor::refresh retires when effective
mesh differs from current; EnvelopeSelectionState binds currentMesh and checks
selectedAdmitted. SpectrumEditSource::inspect separately accepts effective display
binding. Therefore a point-editor input gate/cache is not the complete display
authority for chooser previews. Preserve these interaction policies unchanged.
main.cpp constructs each Time/Envelope/Spectrum CurveModel before its dependent
point facade. Borrowing that facade's PreparedMeshSelection index back into its
source creates a dependency cycle or registration protocol. Do not do that.
Each CurveModel instead owns its small display MeshCubeIndex; this intentional
local storage duplication preserves the existing one-way source→input boundary.

The tag capture must use the displayed certified snapshot plus effective mesh:
TimeGraphicSource/SpectrumGraphicSource::isPreparedBinding reuse
GraphicSourceBinding::isPreparedCurrent (current LayerTarget, effective pointer,
actual rasterizer binding); Envelope supplies its certified Publication.target
and existing preparedBinding/updateMetadata receipt checks. Do not gate paint
on active/editable/current-mesh equivalence or invent a fallback mesh pointer.
Binding checks alone do not certify raw freshness. Use the completed source/
canonical publication and retained owning Snapshot receipt; a slot mutation stamp
identifies replacement, not in-place content or a successful preparation.

GraphicSourceBinding::isPreparedCurrent checks current/effective binding pointers,
not raw-snapshot freshness by itself. Capture only at the existing completed
canonical/source publication boundary and retain its owning snapshot/target facts.
Recheck those facts and use the positive display index before cube dereference.
C1's meshElementAdmission is instead a snapshot-bound retired-element denial set;
retain that original predicate in the shared core caller. These policies have
different owners and must not be silently substituted for one another.

The actual common live index owners are PreparedMeshSelection::cubeIndices and
MeshSurfaceOverlay::m_cubeIndices. Both build the same ordered pointer→ordinal
map; extract only that numeric storage algorithm into a neutral MeshCubeIndex:
rebuild(const vector<VertCube*>&)→visit count, indexOf(VertCube*) and clear().
Delete their old cube-map fields/construction/lookups and delegate, preserving
first-ordinal behavior and existing per-owner operation totals. Vertex indexing,
binding/admission and invalidation remain with their existing owners. The helper
owns no Mesh, receipt, observer, registry, source kind or editing state.

Rebuild a display index at certified binding/topology boundaries, not every morph,
gain or scalar source update. In-place membership deliberately retains LayerTarget
slot identity, and SourceLayerRefresh currently has no storage-change bit. Thus a
snapshot/mesh/count comparison cannot alone validate a cached ordinal. The agreed
narrow checked lookup reuses VertexScalarContext::captureCube's actual rule:
cached ordinal must be in range and live cubes[ordinal] must equal the candidate
before dereference. At one certified capture, a new/moved candidate can rebuild
the shared index once and retry; still-foreign candidates reject. This observes
actual storage change without a new stamp, observer or a point-owner dependency.
Do not repeatedly rebuild for each denied curve. First binding/index repair is
O(mesh cubes); ordinary capture remains O(curves*6) with zero index rebuild at
fixed storage, including unrelated Mesh/Guide/history growth. Metadata/navigation
performs zero captures. Prove the at-most-one repair bound with actual counters.
C1's Interactor::RetiredMeshElements is its different snapshot-bound denial set;
preserve that negative admission policy in the shared core's C1 caller.

Old immutable paint may finish after topology/load/preview retirement because it
contains only numbers. Existing QPointer/target/settlement fences govern capture;
clear unavailable publications before borrowing a replacement. Preview capture
uses the same source-bound API and is part of this slice, not a blocker.

## Semantic invalidation and view-only projection

Use owning snapshot identity plus displayed target/mesh to deduplicate ordinary
preparation; retain the old owning view to prevent recycled-address equality.
Never key on wave size: Envelope RT0 may clear waves while curves also change.
Same-snapshot font/visibility metadata must not recapture channels or source data.

Mapping changes need an explicit semantic path even if numeric identity remains.
VertexGuideEdits::assigned rebuilds existing dependencies, prepares the matching
current source when eligible, then emits its typed target/prepared/graphics facts.
PresetSession::vertexChanged routes those via SourceLayerRefresh. Guide-layer
removal/remapping is owned by MeshLibrary and existing source notifications.
Reuse those accepted events to refresh captured channel facts for the affected
displayed binding; do not reconstruct dependencies in Qt or rely exclusively on
sample-pointer change. Hidden/noncurrent replay must not relabel the visible role.
No global revision, menu polling or new source-kind switch is needed.

Zoom, wheel, direct middle navigation and resize reproject the owning anchors/
tags only. Point Size recomputes shared font metrics and reprojects tags; hover
and DrawScales alter visibility only. Accepted scalar/point/Curve/Pencil/topology
edits use their existing completed local source publication before tag capture.
Do not make a tag consumer trigger another render, raw preparation or canonical
settlement. Underlying curves/rails/current/selection/input phases remain intact.

## Toolkit reuse and responsibilities

SurfaceOverlayItem already owns 32 channel-number metrics, shared fontStyle,
QString/color conversion, shadow/colored text paint and current DPR behavior.
Extract that complete text-measurement/submission responsibility into one small
toolkit tag-paint collaborator reused by its existing tag pass and the new curve
tag item. Keep existing surface line/path paint with SurfaceOverlayItem. Do not
add a 2D/3D mode switch or reuse the surface path source as a fake curve source.

The new CurveGuideTagItem binds the existing NumericCurveSource and viewport,
observes curveGuideTagsChanged independently and consumes only owning tags. Add
one late-decoration slot to WaveformCanvas; its existing hovered/DrawScales gate
owns visibility independently of point visibility. This transports real display
products even when input is unavailable, including chooser preview. It translates
measured metrics/shared commands and owns no topology, evaluation or history.
Use existing PointOverlayPresentation font facts and original atlas metrics.
Do not add a new painter/font family or duplicate the existing tag text loop.

## Responsibility, size and deletion review

Panel2D.cpp shrinks from 379 to 337 lines: it retains original snapshot/admission
capture and renderer submission, while shared CurveGuideTagPresentation owns the
curve/channel traversal and 2D placement recipe. SurfaceOverlayItem.cpp shrinks
from 233 to 201 lines: it keeps surface path/line painting, while GuideTagPaint
owns the reused font metrics, QString/color translation and tag text submission.
The existing 3D placement recipe remains distinct from the 2D recipe; neither
toolkit caller gains a placement-mode switch or another tag paint algorithm.

MeshCubeIndex is the single ordered cube-index implementation for
PreparedMeshSelection, MeshSurfaceOverlay and CurveGuideTagCapture. The former
two owners' independent cube-map construction/lookups are deleted. Each caller
still owns its appropriate local index storage, binding/invalidation policy and
operation accounting; the shared helper owns only pointer-to-ordinal mechanics
and checked live-slot lookup. Display capture does not borrow a point facade's
admission policy or create a source/input dependency cycle.

The three existing numeric producers remain below 600 lines: Waveform2DModel.cpp
350, Spectrum2DModel.cpp 573 and EnvelopeCurveModel.cpp 403. They orchestrate their
existing source completion, semantic refresh and metadata delivery; the new
80-line CurveGuideTagCapture owns checked numeric extraction/cache mechanics,
and NumericCurveSource owns atomic owning publication and notification. The
94-line shared projector owns the original geometry decisions. The 55-line
GuideTagPaint owns toolkit text submission, and the 119-line CurveGuideTagItem
only binds/reprojects owning products and manages toolkit lifetime. No history,
eligibility, source preparation or topology policy moved into paint, and no new
per-sample/bin/pixel math loop or source-kind dispatcher was added.

## Phase costs, gates and completion

C1 visible paint is O(prepared curves * 6 + emitted tags), with its existing
admission capture. Native source capture may scale with that selected prepared
product and its checked source-local cube index. Navigation is O(tags),
independent of Mesh size and Guide samples. Enter/leave/Scales toggle is O(1)
metadata work plus already-required local paint. Repeated view/state publication
does not rebuild tags. No full Mesh scan, curve-array/sample copy, source/DSP prep,
Guide bake, JSON/XML or history work occurs during command/hover/navigation.

Before extraction, seal actual C1 source/binary and first/repeat numeric evidence.
Use existing real preset/recording renderer support to find genuine deformed
2D curves, including ordered multiple dimension tags and a clipped-edge example.
Capture original source rectangles, submitted pixel bounds/colors/order at1x
and one enlarged size, then two navigation updates and enter/leave/Scales toggles.
Use actual source commands for one mapping change and chooser preview/restore.
Do not create fake curve geometry or a copied expected-placement algorithm.

Establish actual Main RED at missing 2D tags. Native proof compares shared output
to frozen C1 commands and verifies retained curve/source products, one capture per
accepted source/mapping phase, zero additional render/DSP/Guide work, and unchanged
navigation/metadata cost with unrelated mesh/Guide/history growth. A concise shared
case covers null/denied cube admission, empty metrics and invalid channel skipping.
Qt normal/minimum DPR1/2 must show actual colored tags at the curve, correct font
and visibility, two-update navigation, mapping/preview freshness and existing
surface tags unchanged. Inspect screenshots and text at production size.

Complete the C1 deletion, shared/Qt ownership refactor, style/static review and
original/native/UI regressions before marking implemented. Full View/frontend
parity remains incomplete after this bounded visible addition.
