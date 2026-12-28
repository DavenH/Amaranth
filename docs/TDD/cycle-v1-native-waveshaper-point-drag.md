# Cycle v1 native Waveshaper authored points and dragging

Status: bounded authored point/drag slice implemented and verified after
Detail Reduction commit `1ca33c24`. Full effect/frontend parity remains incomplete.
The independent original and actual Main RED gates preceded production; the
verified replay correction and exact final gates are recorded below.

## Accepted original evidence and replay correction

Original first passes two cases /1,012 assertions; repeat passes two /1,024.
All four files match exactly (4,286,329 bytes) with the same executable. The frozen
965-input /5,511,822-byte closure includes actual compiler dependencies. Setup uses
the real host Red-to-Time primary route, without manual noise seeds or a native
canonical coordinator. A rejected fixture compile and its source are preserved.
Actual Main RED passes lifecycle checks and fails normal/minimum solely at missing
`waveshaperPointInput`; its new fixture is 264 lines. The actual Cello baseline
capture confirms the existing bare curve. Evidence lives under
`build/qt-waveshaper-points-integrated`.

Both RT modes confirm a legacy replay defect. Undo restores the vertices and,
after the action drain, the FX waveform, but its full transfer lookup remains
exactly the post-drag table. Entry 0 is -0.999183893203735 instead of the original
-0.99770200252533. This is an observed current audio-transfer cache, not a claim
of a physical audio recording. See `original-replay-analysis.json` and audio-bugs.

Correct this through the existing `VertexTransformReplay` seam already used by
GuideCurvePanel. Add a narrow shared `WaveshaperGraphicSource` over the real owner:
owning preparedCurrent, positive isPreparedBinding, checked prepareBoundEdit,
setParameterDetail and active facts. A const owner bound-mesh query under
resourceMutex supplies identity; no mutable rasterizer borrow or new renderer.
The facade validates existing library target/durable/effective binding under the
audio exclusion and delegates FX/table preparation to owner.updateDspSync.
Its 42-line implementation is the same source boundary needed by Qt.
C1 captures the target and weak panel lifetime, admits through that facade, then
prepares it after replayed writes. Native coordinate replay will use the same
completion. Keep the original queued action/graph cadence and release behavior.

Preserve the four legacy receipts/source/executable hash. Establish a separate
fixed first/repeat source gate before Qt editor implementation and assert exact
Undo/Redo transfer restoration there. The cache correction may change immediate
replay FX/transfer fields; all selection, coordinates, paint, forward movement,
dirty/history and graph phases must retain their characterized contracts.
This is directly coupled to the new Undo workflow, not a general audio refactor.

The corrected first/repeat passes 2 /1,022 and 2 /1,034 assertions, with four files
matching exactly (4,286,197 bytes). Its separate 967-input /5,515,831-byte source
closure and executable hash remain beside the original broken-cache gate. Exact
field comparison changes only replay FX/intercept/paint fields immediately after
Undo/Redo, and the previously stale enabled transfer. Forward phases, coordinates,
selection, moving frames, work counters, history and graph hooks are unchanged.
See `replay-correction-field-diff.json`; this is the native editing reference.

## Bounded visible workflow and authority

Complete Waveshaper's actual point/intercept paint, hover/current highlighting,
Selector click/Shift selection, two held coordinate updates, sparse physical
release and coordinate Undo/Redo. Include the disabled effect: it remains editable
and its curve fades. Enabled state gates downstream effect refresh, not selection
or local authored editing. Keep the existing darker effect-title recipe.

`cycle/src/UI/Effects/WaveshaperUI.cpp` supplies
`Waveshaper::rasterizer()` to EffectPanel. This is the real private
`Waveshaper::ResourceRasterizer`, not an independent FXRasterizer or Guide source.
`EffectPanel.cpp` composes Panel2D and Interactor2D with Phase/Amp dimensions,
no hidden axes, constant drag movement scale 1 and the point-list inspector spec.
GuideCurvePanel also derives from EffectPanel; its mature point-list policies are
reusable, but its Guide resource/table lifecycle is not a Waveshaper prerequisite.

Point/intercept paint remains `Panel::drawInterceptsAndHighlightClosest`,
`drawViewableVerts`, `highlightSelectedVerts` and `Panel2D::drawInterceptLines`.
They already delegate PointOverlayPresentation; native must use the same core and
existing PointOverlayItem painter. Do not recreate geometry in QML or approximate
the curve from displayed polyline samples. Existing WaveshaperCurveModel reads the
owner's immutable render product; Main currently supplies only that curve source
to a bare WaveformCanvas and has no authored point input.

No-hidden depth ranges are empty, so original depthVerts/viewable paint stays
empty. All ordinary FX points, including null-cube padding intercepts, come from
the intercept passes. Preserve initial current-intercept indices independently
of currentVertex; hidden=false never decrements the null-cube intercept index.

## Interaction, history and preparation contract

Interactor mouse-down prepares original moving frames before selection, uses the
cached hover/current for MeshClickSelection, notifies focus and only then locates
the pressed pointer. Preserve hover-A → press-B capture and trailing-current order.
Shift and cached current must be characterized with actual mouse events rather
than setting current or selected pointers in the fixture.

No-hidden point movement reuses PointListInteraction and MeshVertexMovement; no
cube collision/refinement or hidden-frame policy is added. Base Phase/Amp limits
are 0..1. Interactor2D's GLOBAL Alt plus exactly one selected point uses existing
MeshSelectionGeometry::adjacentPhaseLimits against the prepared intercepts.
Command/Shift axis locks, event modifiers and global snap modifiers remain distinct.
Do not copy Guide's neighboring-point or click/drag policies into a new editor.

The first held move starts VertexTransformUndo; C1 copies all selected-mesh
vertices once. Commit compares/copies once and records Transform Vertices only
for an actual change. The native inverse should reuse stable VertexCoordinateEdits
and preserve prior unrelated history. Release coordinates are sparse event facts,
not an invented final movement. Quiet retirement must not synthesize physical up.

`WaveshaperUI::updateDspSync` calls the real owner. ResourceRasterizer locks
audio → resource before delegating FX behavior. `Waveshaper::updateDspSync`
prepares the FX waveform every accepted local update and rasterizes the transfer
table only when enabled. `renderProduct` owns its storage under the resource lock;
`linInterpTable` observes the actual WaveshaperTransfer. No Guide Single table,
Guide baking, source admission traversal or second transfer algorithm belongs here.

PointListInteraction::effects and existing AsyncUIUpdateIntent own RT0/RT1 and
active-source cadence. Retain synchronous local work, queued eligible Effects
work and original release/history ordering. Updateable observers do not see direct
performUpdate calls; capture actual FX products and transfer values as well as
requested graph callbacks. Do not infer no local preparation from a hook count.

Replay needs independent observation before choosing a native correction:
WaveshaperUI does not override captureTransformReplay. TransformVerticesAction
restores coordinates and its ResponsiveUndoableAction queues SourceWaveshaper.
That graph's rasterizer node updates FX, while the DSP node has no target; no
explicit transfer rasterization was found in this path. Record mesh/FX/transfer
before, immediately after Undo and after draining the actual action. Do not repair
C1 or claim stale transfer until the original gate proves it. A confirmed legacy
defect gets a bounded policy decision, not a general backend-hardening project.
If confirmed, GuideCurvePanel::captureTransformReplay already demonstrates the
narrow existing correction seam: target-qualified VertexTransformReplay admission
and preparation consumed by TransformVerticesAction. Reuse that hook and the real
effect preparation callback; do not add a second updater or table algorithm.

## Native ownership and deletion targets

Keep a domain-specific WaveshaperPointEditor and a thin typed facade over the
existing AuthoredPointInputItem/PointOverlayItem/PointOverlayProduct transport.
The owner borrows the real effect, library target, Settings and SessionHistory;
it does not construct another rasterizer, old Component or source coordinator.
The completed product must be certified before input admission. Retain owning
paint through preparation gaps and withdraw borrowed input on source retirement.

Compose PreparedMeshSelection, MeshClickSelection, MeshPointDrag,
SurfaceEditEffects and VertexCoordinateEdits directly. Derive the prepared cache's
two hidden paint facts from dimensions.numHidden(), deleting its blanket hidden
assumption. Phase/Amp depth ranges are empty, so its free/viewable pass already
stays empty; never manufacture another point pass. Keep source-specific binding
and owner preparation outside those shared algorithms. Budget the domain owner
at 350–450cpp/<130h and the source facade below 100cpp; review unexpected growth
before adding more behavior. Do not clone GuidePointEditor or add a family switch.

The domain API supplies refresh/metadata, owning Product and work facts, pointer
feedback, hover/leave, accepted press token, drag/release/quiet finish, ownsInput,
history replay and the existing scalar observer/context. Press installs the
accepted token callback before foreign inspector-focus notifications, then uses
checked continuation across trailing locate. Domain owns target/token admission;
Qt must not infer it from borrowed ready state or token!=0. Sparse physical up and
quiet retirement remain separate. Source changes retire before cached pointers
can be queried; same-binding coordinate preparation retains original frames.

A typed WaveshaperPointEditorModel (target below 220cpp) and a small typed input
item reuse the existing input capture/rebind/ungrab/focus/visibility/wheel and
Qt-event conversion contracts. PointHoverHandler, PointOverlayItem and
PointFeedbackMessage already provide hover, paint and admitted feedback. No new
GUI base/framework or Guide/Time adapter churn is needed. It stores shared owners
and scalars before signals, checks QPointer around foreign calls and clears its
local token before quiet domain finish. Middle-view helpers may decline to let
the existing viewport handler route navigation. No unsupported A/Delete/Pencil/
reshape/group binding belongs in this adapter.

Extract the exact WaveshaperUI coordinate formatter into WaveshaperPresentation
and delete that C1 body math. It normalizes both axes by WaveshaperPadding; neither
Guide's X-only formatter nor a generic unpadded readout has the right semantics.
QML replaces the bare Waveshaper canvas composition with the existing curve,
intercept/point paint and input items; no geometry or editing policy moves there.
The existing provisional passive-canvas drag assertion must become a quiet
navigation probe while retaining its numeric/navigation independence checks.

Use existing target-qualified SourceLayerRefresh for local prepared paint and
eligible Effects work. Broad WaveshaperChanged on every movement would force RT0
Effects and its current curve handler only republishes old samples/alpha. Preserve
that event for its current parameter role; do not use GeometryChanged or fake
morph movement as a refresh adapter. Inspector focus uses the existing scalar
facet with point-list spec and captured target lifetime.

Pointer move may scale with the actual selected points and required local FX/
transfer render. It must not scan unrelated meshes/Guide layers/history, clone a
Mesh, serialize state or prepare canonical products outside original effects.
Down/hit discovery retains the mature local intercept/vertex search. Commit and
replay own the smallest coordinate delta and one checked source completion.

## Independent first/repeat gate

Use a new cohesive `TestWaveshaperPointInteraction.cpp` over CycleTestHarness and
the actual Cello preset/effect. Existing runtime proof contains broad parameter/
audio capture unsuitable for pointer phases; reuse its public renderProduct and
linInterpTable observation boundary, not its full matrix or an alternate transfer
implementation. Reuse the unchanged OriginalSurfaceAuthoring::Recorder for actual
Panel submissions and existing real MouseEvent transport patterns.
Setup uses the actual MainPanel Red → Time primary route after load suppression,
with Waveform3D's real drawable width. No reference noise seed or native canonical
coordinator is injected into this independent original graph characterization.

Two cohesive cases cover RT0/RT1 with enabled editing and disabled editing,
cached hover-A/press-B, Shift selection, two moves, sparse up and prior Delay
history. Record ordered all-six vertex values/IDs/owners, current/selected IDs,
four original frame arrays, pointer/zoom/bounds/flags, actual point/intercept paint,
FX intercepts/waveform, full table lookup ramp, effect state, dirty/Undo/Redo,
graph callback types and mesh/Guide work. Stable IDs are fixture-owned facts;
never serialize addresses or dereference aliases after target replacement.

JSON receipt read/write are separately opt-in through
`CYCLE_WAVESHAPER_POINTS_ORIGINAL_DIR` and
`CYCLE_WAVESHAPER_POINTS_EVIDENCE_DIR`. Freeze source closure/executable and exact
first/repeat bytes before production. Leave existing Waveshaper runtime and
Guide/original interaction fixtures untouched. The recorder proves toolkit numeric
submissions, not GPU rasterization or physical audio output.

Actual Main RED must fail solely at absent waveshaperPointInput at representative
and minimum sizes, before future model APIs. After implementation use real routed
hover/Shift/two-move/physical up, Undo/Redo, enabled/disabled input, stale load/
source/capture retirement and real inspector focus. Reuse existing native render,
Waveshaper transfer/audio and no-legacy suites. Record exact C1 parity separately
from any explicitly authorized replay correction. Finish with responsibility,
size/operation-count/style/tidy review, actual paint evidence and a coherent commit.

Create/delete, reshape, marquee/handles, Pencil, chooser/model-wave/deconvolution,
IR authoring and all remaining effect/3D workflows stay outside this bounded slice.
Their missing controls must not be hidden behind a claim of complete effect parity.

## Implementation and refactor review

The domain composes the existing point selection/drag, coordinate inverse and
SurfaceEditEffects owners. Its 511-line implementation exceeds the initial 450
budget because it also owns guarded source/scalar callbacks, token-qualified
settlement and immutable product transport. Those are one binding lifetime:
source policy stays behind WaveshaperGraphicSource, selection/movement behind
MeshSelectionView/MeshClickSelection/SurfacePointDrag, history behind
VertexCoordinateEdits, and RT/queued work behind SurfaceEditEffects. No new
NodeKind branch, point algorithm, resource table or duplicated graph scheduler
was added. Keep future membership/Pencil/group mechanics in their existing
shared owners rather than growing this slice into a copied Guide switchboard.
The typed Qt model is 217cpp/97h and uses the existing shared capture/input and
paint machinery; QML composes those items without coordinate algorithms.

PresetSession grows by 26 lines to 1,491cpp. They exclusively construct/connect
this domain owner, retire it before document storage, settle it for Save/tool changes and
route replay completion. The session's preexisting size remains an extraction
concern; moving these delegates to another callback bundle would not remove a
responsibility. No new editing or resource policy belongs in that orchestrator.

Integrated review found and corrected two boundary omissions before runtime:
scalar capture now receives the existing collision collaborator, and adapter
teardown unconditionally delegates its exchanged token to the domain's guarded
finishOwnedInput. The latter flushes released pending work without letting a
stale adapter retire a successor capture. Qt's registered input item also permits
the engine's required QQmlElement subclass, consistent with the existing typed
inputs. The initial rejected compile log remains in the evidence package.
Numeric curve publication retains its established queued transport: synchronous
local FX/transfer and point products remain exact, while the prior owning numeric
curve must remain unchanged until the completed UI publication.

## Integrated proof and physical input qualification

| Check | Result | Evidence |
| --- | --- | --- |
| Native focused | 5 cases /181,383 assertions | native-focused.json |
| Related point/effect | 56 /6,437,236 | point-regressions.json |
| Display/source | 74 /53,349 | model-regressions.json |
| Surface /original GL | 6 /209,948 and 1 /92 | surface-original.json, rendering-original.json |
| Effect control rendering | 3 /91 | rendering-waveshaper.json |
| Rebuilt Document publication/boundary | 6 /89 | document.json |
| Shared graphics | 98 /293,748; two optional reference skips | shared-graphic.json |
| Actual Main | 10 checks per DPR1/2; existing controls 6 | gui-right-dpr{1,2}.json, gui-old.json |
| Corrected C1 post-production | 2 /1,034; four files /4,286,197 bytes exact | original-post.json |
| No legacy presentation | 11 pass | no-legacy.log |
| LLVM18 tidy | 12 units; no new sites | tidy/results.json |

The selection-only Main row uses the actual original SelectWithRight preference
and real right press/release; both same-point Shift toggles, exact mesh/history
and quiet numeric/preparation assertions remain. Physical dragging, sparse up
and stale-load rows retain default-left input. This is explicit coverage, not a
default-left toggle claim. The no-hidden selection box expands by ten pixels and
gives handles priority. At the minimum 209x85 plot, no in-bounds hover retains the
upper Cello point while escaping its selected box. C1's numeric fixture uses the
saved outside hover [557,-5] before press [557,19]; native reproduces that exactly.
A real QWindow hover cannot use that synthetic recipe. Preserve the failed
left-selection captures/source and candidate diagnostics; do not force Select,
change zoom/curve or hide handles. The original right-selection branch supports
the physical workflow through the same core. See qt-hover-recipe-correction.json.
This does not claim the later group-handle workflow.

Other rejected fixtures are retained. Disabled post-commit work correctly includes
one Effects stage, as C1's actual action requests; all per-key deltas stay fixed
against unrelated Guide/history growth. The old knob invariance assertion now
compares exact isolated numeric paint: newly authored hover paint can change
independently. Numeric, navigation, GPU and history assertions remain intact.
Nine tidy diagnostics are exact unchanged baseline sites, not a newly executed
historical checkout. Three targeted style reruns are preserved. Outer float casts
retain the formatter's original double arithmetic and final assignment rounding.

App, Document and shared-graphics no-legacy witnesses were rebuilt; the other
eight are existing binaries. The requested standalone-release CycleQt target
builds with GCC11/Qt6.5.3, -O3/-DNDEBUG and tests disabled. Its real Cello window
captures at 1920x1016, starts audio and exits zero. This establishes startup,
not a measured morph speedup or physical audio parity recording. It contains the
verified working tree with the ordinary precommit version. Reviewed actual
normal/minimum point and packaged Release captures. See manifest.json and
release.json. Next: point creation/deletion and first/second-point recovery;
the remaining effect/frontend workflow families stay explicitly open.
