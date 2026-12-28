# Cycle v1 Time2D depth lines in Qt Quick

Status: implemented and verified as a bounded frontend slice; full frontend parity remains incomplete.
This is the next bounded visible slice after authored Time point selection in
[the active frontend migration](cycle-v1-qt-quick-migration.md). It restores the
original colored Time/Red/Blue depth lines and endpoint points in the Time2D
viewport. Vertex mutation, 3D editing, guide tags and new DSP preparation are outside
this slice.

## Authority and visible contract

The existing implementations are authoritative:

- `lib/src/UI/Panels/Panel2D.cpp::drawDepthLinesAndVerts` selects the original
  `snapshot.colorPoints()`, tests Scratch enablement, paints all depth lines before
  endpoint points, and applies the original colors/alpha/line width.
- `lib/src/UI/Panels/Panel.cpp::createLinePath` prepares deformed world paths using
  guide tables, gains and the original Scratch panel buffer. Its helpers select
  phase-guide dimensions/channels and apply hidden morph-axis guide offsets through
  `Rasterization::GuideCurvePolicy`.
- `cycle/src/UI/VisualDspEnvelopes.cpp` prepares Scratch once, produces its panel
  buffer, publishes it to the optional C1 `PathRepo` sink, and retains the same
  buffer in `VisualDsp::getScratchContext`. `PathRepo` is not another interpolator.
- `ViewportGeometry`, `Buffer` and `VecOps` own existing coordinate transforms and
  array operations. Qt must consume numeric products, not reconstruct these rules.

A deformed line is not equivalent to a straight before/mid/after polyline. Preserve
all defined branches, including the original resolution of 256, the
`1 / (resolution - 0.5)` ramp spacing, guide downsampling/index lookup, gains,
Scratch behavior, and early fallback to an ordinary line. Do not regularize these
choices or substitute a new interpolation algorithm during extraction.

Ordinary lines have two gradient segments. Red and Blue receive respectively
-0.5 and +0.5 **screen pixels** in their projected line positions. Their endpoint
points retain their original unshifted world positions. Deformed lines use a
colored strip at alpha 0.5 and two gray endpoint connectors. Preserve the original
Time/Red/Blue colors, endpoint sizing and line/point ordering. The original
`alwaysDrawDepthLines` behavior is separate from hover-only point visibility.

## Shared core and deletion targets

Introduce one quiet numeric `LinePathPreparation` module in the shared library.
Names are provisional; responsibility is fixed. It accepts literal facts:

- visible dimensions and guide/speed applicability;
- the original before/after positions, point dimension and borrowed cube;
- borrowed prepared guide-table access and the selected Scratch panel buffer;
- the existing morph facts needed by the hidden-axis guide helper.

It returns an owning world XY path or the original no-path result. It owns the
existing numeric branch decisions and arithmetic. No QObject, Panel, repository,
LayerGroup, view lifecycle or GPU object belongs in this module. Borrowed mesh and
table references are valid only during preparation and are absent from its result.

Move the complete mature `Panel::createLinePath` numeric body and its phase-guide
mapping/hidden-morph offset helpers into that core. The C1 method becomes a narrow
adapter supplying its existing buffers, literal flags, guide provider and Scratch
context under the existing synchronization. Keep generic 3D branches intact and
used by their existing callers; do not create a Time-only copy of the 2D branch.

A small `DepthLinePresentation` recipe owns original colors, gradients, connector
and endpoint facts and the pixel offsets. `Panel2D::drawDepthLinesAndVerts` delegates
to that recipe, deleting its replaced policy. C1 still submits through its
renderer. Qt projects the same owning recipe and submits through a native paint
leaf. Guide/deformation rules never enter QML or the Qt item.

The stable end state is:

`C1 or native source -> shared numeric preparation/presentation -> toolkit projection/paint`.

The concrete shared contract is `LinePathPreparation::select(Context, Line,
GuideTables)` followed by `prepareInto(BufferXY, ramp, Plan, Resources)`. The
transient plan retains only borrowed preparation inputs and exposes the original
conditional Scratch requirement. `Context` carries complete `MorphPosition`
current/target facts; it must not reconstruct or snap smoothed fields.
`DepthLinePresentation::Builder` produces owning world paths, ordinary three-point
lines and endpoints. It uses aligned `ScopedAlloc` scratch before copying each
completed deformed path into its owning vectors: existing SIMD ramp rounding can
depend on buffer-start alignment. The local copy is counted explicitly.
`DepthLinePresentation::project` returns ordered Strip/Line/Gradient commands and
the final endpoint pass; both frontends submit that recipe without deciding
palette, connectors, alpha or pixel offsets again.

Retain `Panel::getLineGuideTable` as the narrow virtual resource boundary.
`CycleV2::TrimeshPanel3D` has a live override supplying its own prepared tables;
the shared numeric core must consume that existing override through `GuideTables`.
The phase-mapping and hidden-offset helpers still move out of `Panel`; preserving
the provider hook does not preserve a duplicate algorithm.

There must be no second copy of `createLinePath`, hidden-guide offsets, Scratch
resampling or depth color policy in either frontend. Existing public C1 wrappers
may remain only where their live callers need that boundary.

## Native source and owning products

Use the existing authored Time snapshot and the existing canonical graphic
coordinator. The depth source prepares only a local render product; it must not
call a second VisualDsp stage, rasterize guides or create another rasterizer.

Read `snapshot.colorPoints()` and resolve its cube/guide facts only while the
source is admitted. Capture under the existing audio -> calculation -> guide
access order; protect the borrowed Scratch panel view with its existing envelope
access boundary. Return owning numeric paths/segments/endpoints before releasing
those scopes. Verify lock order against both actual consumers before changing it.
No mesh, cube, `ColorPoint` pointer or provider buffer may survive in the Qt DTO.

The C1 batch adapter may hold the existing PathRepo gate around local preparation
when its actual `haveSpeed && speedApplicable` facts require it, then release the
gate before projection and renderer submission. This changes the bounded lock
granularity from individual paths to the local batch, without introducing a new
guide guard under the path/render gates. `Panel::createLinePath` keeps its lazy
per-line gate for live 3D callers. The shared core itself owns no lock or PathRepo.

The native path does not need to construct `PathRepo`: VisualDsp already exposes
its authoritative `ScratchContext::panelBuffer`, with the same 256 resolution as
the C1 publication. Add at most a narrow read/capture seam if access requires it;
do not add a second producer or copy a complete Scratch grid merely to draw a
selected local depth line.

Keep preparation and projection separate. A prepared immutable product owns world
paths plus original line/point/style facts. Projection consumes that product and
viewport bounds/zoom. Only the ordinary-line pixel offsets are applied after
projection. Qt owns projected storage and GPU/paint lifecycle. Repainting, hover,
pan, zoom, resize and DPR changes cannot query meshes, guide resources or Scratch
contexts or rerun numeric deformation.

## Invalidation and settlement

The existing raw/canonical producer remains the settlement authority. Prepare a
successor depth product for an accepted selected binding/source change or an
original dependency change, after any required canonical work has settled. Retire
borrowed input admission synchronously before destructive source replacement,
removal, preview-catalog release or document load. Previously published arrays
remain owning and safe.

Depth dependencies are broader than authored cross-section dependencies. In
particular, selected Scratch content/activation/routing can change a Time-dimension
depth path while the primary morph dimension is Red or Blue.
`TimeGraphicSource::envelopeAffectsCrossSection` intentionally returns false for
Scratch when the primary axis is not Time. Using only raw waveform identity or
that method would leave depth paths stale.

Put the relevant selected-source dependency facts behind one shared/domain owner.
The native model supplies typed source/Guide/Scratch events and waits on the same
coordinator; it must not parse a second refresh plan or recreate graphical
eligibility in Qt. A Scratch-only change can rebuild the local depth product
without forcing another Time cross-section. Reuse the canonical prepared Scratch
context and preserve the original event ordering. Coalesce repeated local intents
into one prepared product per completed publication round.

Pointer hover/selection affects the authored-point overlay, not depth preparation.
Navigation only reprojects the existing immutable depth product. Visibility/size
facts can update presentation without regenerating guide curves or numeric paths.

`MeshLibrary::isScratchChannelActive` will own the original configured-group,
index-range and property-active query. C1 2D/3D paths and `OscillatorLayerState`
delegate that one policy. Do not fall back to a literal Cycle group when the
generic binding is absent. `WaveformPresentation::scratchApplicable(viewStage)`
owns the original PostEnvelopes threshold. Shared Waveform defaults describe the
initial guide/speed applicability, while the C1 host continues supplying its live
`speedApplicable` flag: PanelControls changes that flag after routing edits.

## Complexity and numeric rules

C1 currently copies the local color-point list, visits each visible depth line, and
prepares up to 256 samples per deformed line on paint; ordinary lines are O(1)
each. The migration may move this work to publication boundaries, but cannot add
work proportional to unrelated layers, meshes, audio samples or history.

- Preparation is O(d * 256) for d deformed local lines and O(d) for ordinary lines.
  The owning copy is explicitly counted; it is not described as free.
- Projection is O(p) in the prepared numeric points. Use the existing Buffer/VecOps
  world-to-pixel transforms; paint loops perform only indexing/lookup/submission.
- Hover/selection requires zero depth preparations, cube scans, guide-table reads,
  Scratch reads or canonical work. Navigation requires zero numeric preparations,
  source copies, DSP stages, Single/bulk guide preparation or unchanged uploads.
- Table lookups/index clipping that cannot be expressed with available vector
  operations may retain the mature sparse loop. Do not introduce scalar `std`
  transforms inside sample loops. Preserve original float operation order and
  document any required exact-rounding exception rather than loosen parity.
- Do not deep-copy Mesh, serialize state, or store topology in the product. This
  slice has no history, dirty-state or document-content mutation.

Use counters for local preparations, produced/copied points, projections and
borrowed-resource reads. Existing raw/canonical/Guide counters establish that the
local presentation did not introduce preparation elsewhere.

## Characterization and verification

Before changing the mature preparation body, run a focused actual-C1 recording
trace against real saved meshes and preserve its artifacts and binary/version.
Capture world strips, gradient screen segments, connectors, endpoint positions,
colors, widths, scale flags and operation counts. Do not use the new core as the
only oracle after extraction.

Two cohesive cases should cover the boundary:

1. Real saved Time depth lines with ordinary and guided branches, using real
   prepared Guide tables and an active selected Scratch route. Record before/
   after products through the actual `Waveform2D::drawDepthLinesAndVerts` caller.
   The first capture must establish which saved rows actually exercise each
   branch; do not silently substitute synthetic straight paths.
2. A real selected Scratch update while primary is Red or Blue, with the selected
   authored Time binding retained. Assert the original depth product changes and
   compare the native result exactly while Time cross-section and unrelated
   preparation counters remain governed by the existing source contract.

After extraction compare shared/native owning world outputs to the preserved C1
recording and independent current C1 host. Include pointer/nav and unrelated-domain
scaling counts, preview/load retirement and retained owning arrays. Add a small
GL-inclusive original/native rendering comparison for gradients, connectors,
endpoint circles and pixel offsets; reuse the current reference backend instead
of reviving a broad established widget matrix. Inspect an actual production-size
Cello Time crop and a guided/Scratch successor. Preserve truthful evidence in the
active migration checkpoint only after the visible slice is complete.

### Recording seam and saved fixtures

Reuse the actual `CycleTestHarness`, repository `Waveform2D` and its prepared
`WaveformInter2D`. `Panel::setPanelRenderer` is already public. Existing
`RecordingCurveRenderer` in `lib/tests/TestCurvePresentation.cpp` and
`OutlineRenderer` in `TestViewportPresentation.cpp` establish the narrow test
pattern: derive from `GLPanelRenderer(nullptr)` and override only the called
submission methods. Call `drawDepthLinesAndVerts` directly, not a full GL paint.
Restore the previous renderer before the local recorder dies.

Record copies at `drawLineStrip` entry, before GL scaling; record both `drawLine`
overloads, `drawPoint`, current color and width. This captures the real old
preparation without copying its formula, exposing protected buffers, constructing
a hidden replacement panel or requiring a GL context. World connectors retain
`scale=true`; gradient straight segments are already screen coordinates. Preserve
that distinction in the artifact. Assert unexpected submission methods if they
would escape into GL instead of supplying a giant generic mock renderer.

Decoded saved-content inspection supplies a small candidate set, not a claim that
the runtime branches have already passed:

- Cello Time layer0 contains five cubes: one references Phase Guide1, the others
  have no guide references; its layer Scratch channel is null. It supplies the
  guided versus ordinary comparison without inventing routing.
- SatBass2 Time layer0 contains seven cubes, two referencing Amp Guide0, and
  selected Scratch0 is active. It supplies active speed plus amplitude guidance
  and the non-Time-primary Scratch successor.

Freeze the original trace before replacing either body. Keep raw float outputs
and literal submission facts in an evidence artifact together with preset, morph,
seed, viewport and executable identity. Preserve the original executable for the
same-machine before/after comparison; do not require platform-specific float
hashes as a cross-platform unit-test contract. After extraction the current C1
recording remains the actual-host integration comparison, and the frozen artifact
guards this port's original output. Small pure core tests cover any remaining
numeric branch boundary without copying the whole mature algorithm into tests.

## Refactor and style gate

Before completion inspect the production diff, removed C1 bodies, new branches and
touched file sizes. Record baseline/after responsibilities and stable collaborators
in this document. `Panel.cpp` is already large: this extraction must remove numeric
preparation and guide-policy responsibilities, not replace them with another
switchboard. The native point editor must not absorb line preparation; it remains
selection/admission orchestration.

Run `git diff --check`, the applicable architecture audit, touched-file `wc -l`, a
hot-loop scalar-math check and proportionate semantic/rendering/interaction tests.
Review any file crossing the repository responsibility thresholds before adding
more behavior. A shared facade with the old policy still present is incomplete.

### Shared extraction responsibility review

The shared implementation removes the numeric path, guide-channel mapping and
hidden morph-offset algorithms from `Panel`. The provider override remains a
required collaborator, while `Panel::createLinePath` supplies literal context,
borrows the existing Scratch view under its conditional gate and delegates.
`Panel2D` uses the shared world preparation and Frame recipe, releases the resource
gate, then submits literal projected commands. `Panel3D` keeps its established
surface/intercept painter and uses the same extracted numeric path through its
existing `Panel` boundary. No V2 file or source-family switch was added.

| Production owner | Before | After shared extraction | Responsibility |
| --- | ---: | ---: | --- |
| `Panel.cpp` | 1133 | 898 | Panel lifecycle, viewport/overlay orchestration, renderer boundary |
| `Panel.h` | 305 | 301 | Existing panel interface and toolkit state; path math helpers removed |
| `Panel2D.cpp` | 407 | 376 | 2D curve paint and literal shared depth Frame submission |
| `Panel3D.cpp` | 728 | 715 | Existing 3D paint, with shared numeric path/Scratch eligibility |
| `LinePathPreparation.cpp` / `.h` | — | 210 / 65 | One complete original 2D/3D preparation recipe |
| `DepthLinePresentation.cpp` / `.h` | — | 147 / 90 | Owning preparation, shared render facts and projection |

The remaining `Panel` size triggers are reviewed as existing panel/renderer
ownership; this slice materially removes algorithms instead of relocating a
switchboard. `MeshLibrary` gains only the configured Scratch activation query,
reused by C1 2D/3D and `OscillatorLayerState`. `WaveformPresentation` owns the shared
stage threshold and initial flags; it does not take over mutable C1 panel state.
The path and presentation sources retain the original Buffer transforms and
sparse indexed table lookups. The hot-loop scalar `std` math scan is clean.

The pre-extraction sources and executable are frozen in
`build/qt-time-depth-lines-integrated/original-baseline.json`. Original configured
2D traces passed two cases / 978 assertions; the original mapping and actual 3D
provider-override host passed two cases / 15 assertions. These establish the
baseline, not an integrated post-extraction result. Post-extraction world/pixel,
native rendering, lifecycle and navigation proof remain required.


### Producer completion boundary

The native depth model consumes two existing producers. Add only literal completion
facts: Waveform2DModel exposes its existing preparation-request revision and emits
a settled notification after draining even when its owning curve is unchanged;
GraphicProductsModel exposes the existing Scratch preparation counter as a revision.
The consumer waits for both producers to settle. These facts do not initiate work,
replace ownership, or create a second preparation coordinator.

The domain depth source captures its selected Scratch route (including inactive
routes) and Guide channels during required local preparation. Canonical Scratch
revision changes can invalidate that route even when a Red/Blue primary retains
the raw Time snapshot. Typed source/Guide/Scratch events and existing canonical
preparation remain authoritative. Selection, hover, scales and local viewport
navigation do not request depth preparation. A workspace resize that changes the
canonical preparation width retains its existing producer lifecycle.

Original baseline setup must install CycleMeshLibraryConfig bindings just as the
shipping bootstrap does. The historical manual CycleTestHarness group seeding
leaves generic bindings null; its first Scratch diagnostic therefore had haveSpeed
false despite a live literal Scratch layer. That incomplete fixture is not a
statement about original Scratch math. Establish the corrected old-body recording
before delegating either rendering body.


Prepared Guide Single tables also invalidate referenced local depth products when
realtime global graphics is off. The original painter reads those tables on its
next paint; retaining an old path through the next zoom would be stale. The typed
bindingPrepared publication therefore rebuilds only the required local depth
product, without adding a canonical pass, another Guide fill, history or dirty
work. Navigation continues to project that current immutable product. Global DSP
eligibility and local owning render-product freshness remain separate contracts.


## Integrated verification and final responsibility review

The coherent slice is complete. Source, model and paint responsibilities remain
separate: TimeDepthLineSource (120 cpp/52 header) captures transient resources and
cached dependency facts; TimeDepthLineModel (161/70) coalesces intents and waits on
the existing producers; DepthLineItem (197/77) caches shared projection and literal
native paint products. Their products retain no mesh/cube/table pointer. No domain
algorithm or source-family switch entered QML or the toolkit adapter. The source's
capture method intentionally keeps resource lifetimes and owning publication in
one scope; the shared numeric function retains the complete original algorithm.

The refactor pass rechecked every production change, removed-policy overlap,
responsibility sizes, lifecycle ordering and hot loops. Panel's remaining size is
reviewed above; the extraction removes 235 cpp lines and four numeric/palette
responsibilities. The native sources stay below responsibility thresholds. The
architecture audit reports existing unrelated V2 triggers, with no V2 production
change in this slice. Whitespace and scalar-hot-loop checks pass; clang-tidy is
unavailable on this host.

Verified on Ubuntu standalone-debug, GCC11/Qt6.5.3, explicit six build jobs:

- Independent old C1 configured trace: 2 cases/978 assertions; original mapping
  and actual Panel3D provider host: 2/15, before delegation.
- Current C1 compared with the frozen old submissions: 2/9756, exact coordinates,
  primitive order, colors and widths for Cello/SatBass2 and the Red-primary Scratch
  active/disabled sequence at the recorded viewport.
- Native Time/Guide/depth models: 34/43048, including two RT-off Guide moves whose
  prepared Singles coalesce into one changed local depth product before history
  release, without raw/canonical work. Navigation adds no source preparation.
- Existing raw/canonical producer regressions: 16/27259; C1 Time/Guide/layer
  regressions: 36/39707; shared path/presentation and virtual provider: 4/343.
- Native rendering: 23/14332. The independent navigation oracle was corrected to
  preserve C1's scalar connector projection instead of reusing Buffer strip ends;
  production coordinates and all exact comparisons remain unchanged.
- Routed Qt: 45 phases including fixture setup/cleanup (Time7, Guide15, waveform8,
  Envelope8, processed7). Both rebuilt native no-legacy binaries pass. A broader
  boundary run's sole failure was a missing, unbuilt Morph test executable; the
  ten existing binaries passed, and this was not treated as a product failure.

The actual 1920×1016 Cello/SatBass2 applications and production-size routed crops
were visually reviewed, including Red-primary Scratch successors and hover-only
points with always-visible depth. GPU comparison checks exact projected numeric
recipes plus bidirectional ink support within one physical pixel and rendered
Time/Red/Blue hues. Native/GL active-ink maximum channel differences are 125/63;
Cello's five small overlapping endpoint clusters amplify circle coverage
quantization. No blank-area percentage or pixel-identity claim is used. Whole-panel
pixel parity, exhaustive 3D branches and an independent borrowed-producer deletion
fixture were not established by this bounded proof. Existing QObject retirement
paths were reviewed; owning-array/layer/preview/load retirement is tested.

All evidence and logs are indexed by
`build/qt-time-depth-lines-integrated/manifest.json`. The existing temporary Qt
pipeline-cache diagnostic remains tracked in ui-bugs.md. Continue with Time point
dragging and the remaining authored/vertex/loop workflows; this slice does not
complete the frontend.
