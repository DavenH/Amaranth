# Original authored overlays on the 3D surfaces

Status: the first visible overlay slice is implemented and verified. Full 3D input
and overall frontend parity remain incomplete. Thirty original source files were
sealed before extraction under
build/qt-surface-authoring-integrated/c1-source-before/receipt.json. Original
numeric preparation/paint/hover/Shift/navigation/lifetime facts repeat exactly
(87 phases plus 21 preview sidecars); shared C1 adoption passes all 108 files
byte-exactly (4 cases / 39,068 assertions). Shared regressions pass 7 / 539.
Original whole-app GL screenshots retain their known startup-NaN qualification.

Native immutable geometry, paths, stroke color/width/smoothing, actual curve/3D
opposite hover, selection, preview/load retirement, pending emphasis and focused
shutdown pass 6 cases / 209,948 assertions with the independent sealed reference,
zero skips. Straight/guided original GL coverage passes at DPR1/2 (1 / 92 each);
related line/point rendering passes 5 / 2,165. Affected model regressions pass
27 cases / 7,498 assertions with three optional old reference skips; supplying
those sealed Spectrum references then passes all 5 selection/inspector cases /
1,423,254 assertions. Actual Main workflows pass 7 checks at each DPR, zero skips,
covering both waveform axes, Magnitude/Phase, Shift selection, surface current,
Guide tags, navigation and normal/minimum layouts. Spectrum UI regressions pass
9 checks. Final full-app capture (1920×1016) starts audio; full and cropped images
were inspected, including DPR2 and the minimum layout.

Whole-window resizing changes the original inner preparation width and triggers
the existing 200 ms canonical resolution timer; dependent Scratch paths may then
legitimately change. Isolated viewport resize, zoom and pan retain paths/DSP;
unchanged scalar textures survive zoom/pan. Exploratory test failures caused by
conflating these boundaries remain in the receipt, without a claimed production
optimization. The new focused-selection shutdown defect is fixed by the existing
session identity fence; the older deferred Qt Templates crash remains separate.
Current detailed receipts: build/qt-surface-authoring-integrated/manifest.json.

## First visible outcome

Show the original authored lines, paired intercept endpoints, yellow current
point, magenta selected points and Guide channel tags over the existing
Waveform3D and Spectrum3D surfaces. Spectrum covers both Magnitude and Phase.
Connect these products to actual selection and hover in their corresponding
2D editors. Include actual 3D hover and its original opposite-panel current-point
linkage after characterizing that route. Do not require full 3D editing before
delivering this visible slice.

3D click/Shift selection, inspector focus from a 3D press, dragging, handles,
creation/deletion, Pencil, Axe and other topology commands remain follow-on
work. The initial surface must not advertise those unimplemented operations.
Existing surface material, processed columns, controls and navigation remain
with their current owners.
Envelope3D surface publication/material and authoring remain a separate visible
slice; these two surface overlays do not establish the original non-Time
Envelope replacement.

## Authoritative original behavior

- `Interactor3D::updateInterceptsWithMesh` slices every selected-mesh cube with
  `TrilinearMeshSlicer::slice`. It tests **lineOverlaps**, not pointOverlaps,
  and emits ordered `SimpleIcpt` pairs with parent, pole and wrapped facts.
  Visible coordinates are the current primary dimension and Phase. Preserve
  wrapped duplicates and the existing non-wrapping phase limits. Pair slicing
  uses `getModPosition()`; do not replace it with the raw owner morph.
- `Panel3D::drawDepthLinesAndVerts` is intentionally empty. The surface overlay
  is not the colored Time/Red/Blue depth-rail recipe used by the 2D panels, nor
  a wireframe of every mesh edge.
- `Panel3D::drawInterceptLines` draws the pairs after the surface. It uses
  `LinePathPreparation` through `Panel::createLinePath`, preserves ordinary
  dark/light strokes, half-pixel offsets, deformed connectors and endpoint
  adjustments, and thickens a line when its cube equals the **opposite 2D
  interactor's current cube**.
- `LinePathPreparation::select/prepareInto` already owns the 3D Guide/Scratch
  math, including its fixed 256-sample paths. Reuse it unchanged. Existing
  `TestDepthLinePresentation` covers the distinct 2D and 3D branches. Path
  context uses the raw owner morph, independently of adjusted pair slicing.
- `Panel3D::drawInterceptsAndHighlightClosest` paints current first, then the
  outlined paired endpoints. `Panel::highlightSelectedVerts` supplies selected
  points through existing shared selected-frame/projection rules. Do not invent
  extra free vertices: `Interactor3D::updateDepthVerts` is an empty override.
- `Panel3D::drawGuideCurveTags` owns tag order, dimension colors and placement;
  `Panel::createGuideCurveTags` owns the existing channel-number artwork.
  Tags are part of the mouse-over/DrawScales pass.
- `Interactor3D::locateClosestElement` owns normalized Euclidean endpoint/free
  lookup and its tie/change rules, then delegates corner choice to
  `MeshSelectionGeometry::closestCorner`. `Mesh2DSelection::locate` has a
  different query and is not a replacement.
- `Interactor::mouseMove` updates the opposite current point only when the hit
  changes and ViewVertsOnlyOnHover is false. A 3D hover supplies its mouse Y as
  the opposite 2D mouse X; the reverse route supplies primary position and 2D X.
  Leave resets mouse flags without clearing the cached current point. Preserve
  these facts rather than synthesizing hover from navigation or repaint.

## Extraction, ownership and deletion

Extract the paired-slice and 3D hit operations into a quiet shared core used by
the original interactor and the native surface domain. Callers supply admitted
mesh storage, dimensions, morph, viewport, wrapping/limits and existing storage
admission. Retain the original reduction workspace and shared corner algorithm.
Delete the replaced algorithm bodies from `Interactor3D`; do not copy them into
a Qt model or enlarge TimePointEditor with another panel's behavior.

Extract the literal 3D line/tag recipe into a shared presentation boundary used
by Panel3D and Qt. Preparation owns world paths and numeric render facts;
projection owns the original viewport operation order and pixel offsets.
Delete the replaced Panel3D line/tag decision bodies. Preserve the current
shared point passes and renderer rather than creating another point painter.

`MeshDepthLineSource` already owns native Guide/Scratch borrowing, dependency
tracking and counted path preparation. Its current input is 2D
`SnapshotView.colorPoints()`, which cannot stand in for the 3D pairs. Extend
that resource boundary narrowly for the extracted paired-path preparation,
sharing its resource scope instead of cloning locks, provider/dependency logic
or introducing a second coordinator. No GroupTime/GroupSpect/GroupPhase switch
belongs in the shared slice, path or presentation algorithms.

The native domain borrows admitted source storage on the serialized control
path. It consumes the existing raw/source and canonical settlement boundaries;
it does not rasterize another waveform or derive authored geometry from
processed columns. Qt owns subscriptions, immutable publications, viewport
projection and paint lifecycle. Existing WaveformCanvas plot layers provide
the composition points on WaveformSurfaceCanvas and SpectrogramCanvas.

Use the existing MeshLibrary group selection as the sole logical selection.
Prepare its coordinates with the **3D dimensions**, not the 2D selected pixel
product. Exchange opposite current-cube identity through a checked captured
target and stable cube index; no Mesh/Vertex/VertCube pointer enters an owning
toolkit render product. Existing 2D gesture/history/inspector owners remain
authoritative. If a narrow current-identity facet is needed, expose the fact
from that owner without adding a second selection registry.

## Concrete paired-slice and hover boundary

Proposed `lib/src/Inter/MeshSurfaceSelection.{h,cpp}` contains two quiet
operations, with no constructor, receipt, source-family types or notifications:

```cpp
namespace MeshSurfaceSelection {
using Admission = Mesh2DSelection::Admission;
using InteractionMorph = std::function<MorphPosition()>;
struct Slice {
    const Dimensions& dimensions;
    const MorphPosition& morph;
    bool wraps;
    juce::Range<float> yLimits;
};
void appendPairs(std::vector<SimpleIcpt>& destination,
                 const std::vector<VertCube*>& cubes, const Slice& slice,
                 VertCube::ReductionData& reduction);
struct Current {
    Vertex* vertex {};
    VertCube* cube {};
    int interceptIndex { -1 };
    int freeIndex { -1 };
};
struct Query {
    const std::vector<SimpleIcpt>& pairs;
    const std::vector<DepthVert>& viewable;
    const Dimensions& dimensions;
    MeshSelectionGeometry::Viewport viewport;
    Admission admission;
};
struct Result {
    Current current;
    bool changed {};
    bool repaint {};
};
Result locate(const Query& query, const Vertex2& pointer,
              const Current& previous, const InteractionMorph& morph);
}
```

`appendPairs` owns the complete existing per-cube reduction, line-overlap test,
wrapping and emission loop. It preserves cube order without sorting, deduping
or dropping wrapped aliases. Input cubes are admitted live storage, with no new
per-cube eligibility rule. The original wrapper retains hasRasterizer-before-
clear, vertex lock, cache clear, `getModPosition`, wrapping/limits capture,
null-mesh return and final `meshAuxiliaryPrepared`. Keep SimpleIcpt unchanged:
its pair indices, parent, pole and isWrapped are existing gesture inputs.

`locate` scans free vertices before pairs with minimum `1e7f`, strict `<`
ties, and original scalar projection/subtraction/multiplication order. Its
normalization width/height are the full display dimensions, not the inner
drawable dimensions. Admission skips the existing vertex/cube entries before
use. A wrapped intercept winner adds one to pointer Y, then calls the existing
`MeshSelectionGeometry::closestCorner`. Evaluate the quiet InteractionMorph
query only for this winning-cube lookup, where C1 calls `getModPosition`; it
carries no effects or lifecycle. Do not add a post-corner eligibility policy.

Keep changed and repaint separate: empty pairs and free arrays reset only the
two current indices and return false, retaining cube/vertex. A nonempty but
all-denied query clears all current fields and returns index-change intent
without setting SimpleRepaint. Ordinary winners compare the old/new winning
**index**, even if a different corner wins within that index. C1's adapter
maps the result fields, ORs repaint and returns changed under its existing
lock; it must not replace repaint with changed unconditionally.

This deletes the paired-emission and hit/corner-dispatch algorithms from
Interactor3D while retaining its gesture orchestration. `glueCubes` consumes
the current pair's pole and parent. `Interactor::doBoxSelect` walks pairs in
order, rounds their projected coordinates and adjusts wrapped Y before corner
selection. Preserve those callers and aliases. Panel3D's line, point, current
and tag passes keep the same pair view until their paint extraction is accepted.
Unrelated `sliceLines` has its own existing cube slicing and is outside this
extraction; do not reroute it through a render-only product.

Native owning paths carry a cube storage index. Build the pointer-to-index map
once per adopted binding/topology in O(cubes), then use O(1) lookup per pair;
wrapped pairs share their cube index. Existing 2D PreparedMeshSelection already
has O(1) cubeIndexOf, so its current-identity facet can supply an index with
captured target/effective-mesh certification. No repeated cube scans per pair
or hover, no global registry, and no pointer-bearing map in toolkit products.
Retire indices with their binding/topology; an integer alone is not admission.

Extract the opposite-hover decision from `Interactor::mouseMove` into one
quiet `PointHoverLink` value function. Inputs are geometric direction
(surface-to-curve or curve-to-surface), actual changed result, hover-only
setting, source world pointer, retained opposite pointer and primary position;
the output is an optional opposite pointer. Surface-to-curve replaces opposite
X with source Y and retains opposite Y; the reverse sets opposite X/Y to
primary/source X. Original and native hosts both consume this decision. They
retain opposite existence, admission, normal opposite locate, repaint and
continuation fences. Linked locate must not recursively dispatch a new physical
hover. Never force cube identities to agree: the two queries can legitimately
resolve different cubes, and thickness reads the actual opposite result.

Remaining evidence questions: capture initial/current index quirks, wrapped
ties, existing free-point presence and actual cross-panel publication/repaint
phases. These are original-gate facts, not reasons to expand the shared core or
require a 3D editing backend.

## Settlement and lifetime

Capture the selected LayerTarget and expected effective mesh before borrowing
pair links. Certify them against the real source binding before every lookup
or preparation; sampleability or processed-column presence alone is not the
authored admission test. Chooser candidates may paint their real owning
geometry, but are not durable editing targets.

Retire borrowed pairs/current-index admission before load, layer/domain replacement,
preview disposal or structural removal can destroy storage. Adopt successors
only after the existing producer settles. During a prepared gap, immutable
paint products may remain visible, while hover rejects access to stale links.
Fence foreign notifications so an old continuation cannot overwrite a new
binding. Retained owning products must survive preview revert and load.

Original current indices start at zero and survive resets independently of
cube/vertex identity. Native retains those numeric slots, clears every borrowed
pointer and disables admission until successor preparation, then uses the shared
bounds-checked current-point lookup. This preserves the initial yellow endpoint
without allowing an old mesh address to certify a new source.

Native source invalidation disables hover while retaining owning paint. A settled
producer with unchanged preparation identity resumes that product without paths;
actual source/dependency changes prepare one local product. Definitive unavailable
sources and destructive retirement hide retained paint while external owners
remain valid. Targeted surface/current-point repaint notifications do not emit a
general StateChanged update. The first Qt wiring uses shared canvas composition
to put lines before outlines and points/tags afterward.

Use the existing pre-storage hooks: TimePointEditor::beforeTopology retires the
captured binding before MeshPointMembership creation/deletion/Pencil replacement
and replay; PresetSession::retireSourceEdits covers layer removal and replacement.
Retire all surface borrows at documentAboutToLoad, before foreign inspector/history
callbacks. Preview effectiveMeshChanged notifications run while the chooser still
retains the candidate. Producer invalidation and layerRemoved notifications may
arrive after deletion and cannot serve as the sole lifetime fence. Coordinate edits
retain their current settlement path without topology revision stamps.

## Responsibility and style review

The native session adds composition/retirement and targeted notification only.
Its existing 1,295-line orchestrator grows to 1,317 lines; existing Time editor
1,141 to 1,164 and Spectrum selector 594 to 613 add checked hover facets and the
pre-topology retirement seam. No new gesture algorithm enters those files.
SurfaceAuthoring owns the two source policies/link routing; MeshSurfaceOverlay
owns one admitted slice/cache; MeshDepthLineSource owns Guide/Scratch borrowing;
shared cores own slicing, hit rules and presentation. Toolkit models subscribe and
publish immutable products, and items translate them to painting. New production
files stay below 300 lines. Interactor3D shrinks 1,056 to 950, Panel3D 723 to 645,
and Panel 903 to 876 by deleting the mature algorithms now shared by both callers.

The ownership review found and corrected retained line emphasis during a pending
prepared gap: a checked numeric opposite cube is tied to the same owning paths
and matching binding identities. It does not grant hover admission. A successor
product or destructive retirement clears the memo. No raw link enters Qt products.
The session shutdown callback now uses its existing identity fence before touching
services; native spectral selection teardown reproduces the former failure.

The architecture audit reports existing Cycle V2 size triggers (no V2 production
change belongs to this slice). New visualization loops contain no scalar standard
math; path projection uses Buffer operations. clang-tidy is unavailable on this
host. Final diff/style and focused verification pass; the coherent slice is ready to commit.

## Cost contract

C1 pair preparation visits the selected mesh cubes once. Required deformed
paths cost O(pair count * 256); ordinary paths cost O(pair count). Native may
cache this local product by actual source/morph/Guide/Scratch changes. It must
not rebuild paths for current/selected colors, visibility or navigation.

Hover retains C1's O(pair count + existing free-point count) search, constant
cube-corner lookup and, when applicable, the opposite panel's original lookup.
It performs no mesh clone, serialization, raw sample copy, Guide preparation
or canonical DSP work. Selection-coordinate publication scales with selected
frames. Navigation only projects retained owning coordinates and never
rebuilds height scales or uploads an unchanged surface texture. Record counters
for pair visits, path preparation/points, source/index work and projection;
scale unrelated layers while keeping the displayed delta fixed.

## Pre-extraction original gate and acceptance

Archive the exact original source/executable receipt before production edits.
Use real loaded presets and existing C1 fixtures/render tracing; no fake
triangles, reconstructed path oracle or processed-column-derived expectation.
Capture Waveform and both Spectrum domains with ordinary, wrapped and actual
Guide/Scratch-deformed pairs. Record ordered coordinates, stable cube/vertex
identities, pole/wrapped facts, six-value mesh/selection/frame facts, all line
commands/path points and tag facts. Preserve raw versus adjusted morph inputs.
Match the native settled
canonical context: use the actual normal C1 primary switch/full update and
record the inner Waveform drawable preparation width, selected Scratch source,
stage/detail and FX. A private performUpdate=false setup retains an old-axis
Scratch grid and must be qualified separately; outer and inner widths are not
interchangeable. Do not repeat the unmatched setup diagnosed in Playback.

Capture two distinct actual 2D hover hits and click/Shift selections and their
3D result, then two actual 3D hover hits and the opposite 2D result. Include
leave, hover-only visibility, Time/Red primary axes, navigation, preview/revert,
layer/domain switch and load retirement. Characterize callback/preparation
effects before assuming a zero-work phase. Obtain production-size original
GL-inclusive crops and native crops, with fresh-frame readiness and DPR1/2
coverage for the new paint recipe.

Require exact numeric pair/path/render facts, actual selected/current linkage,
bounded operation counts and matching native/shared rendering. Existing surface
and 2D authoring regressions must remain green. Measure touched files and
inspect responsibility/deletion changes before accepting the extraction;
baselines are Interactor3D.cpp (1,056), Panel3D.cpp (723), MeshDepthLineSource.cpp
(97) and TimePointEditor.cpp (1,141 lines). Passing this slice closes these
missing visible overlays, not full 3D editing or the overall frontend parity goal.
