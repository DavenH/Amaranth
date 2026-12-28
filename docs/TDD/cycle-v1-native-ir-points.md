# Original IR point authoring in Qt Quick

Status: **IR point authoring and inspector implemented and verified**.
The IR mesh chooser slice is committed at `5e25220d`; its verification is in
[cycle-v1-native-ir-mesh-chooser.md](cycle-v1-native-ir-mesh-chooser.md).
The new reference baseline includes its bounded shared source corrections; mature
C1 pointer/selection/history behavior remains untouched. This document
does not certify full frontend parity; the current checkpoint lists the established
IR input, selection rails, inspector and source qualifications.

## Product and authoritative behavior

Deliver the existing IR panel's authored vertices, intercept line, current and
selected points, selection box/handles, pointer feedback and vertex inspector.
Selection, drag, reshape, membership and history must use the same mature rules
as C1. Preserve the supported imported-IR overlay, filtered impulse/spectrum,
parameter controls and mesh chooser. Audio modelling/deconvolution remains a
separate workflow; it is not a prerequisite for point authoring.

The original owner is `IrModellerUI`, derived from `EffectPanel` and
`Interactor2D`. `EffectPanel` supplies `Dimensions(Vertex::Phase, Vertex::Amp)`,
`VertexPropertySpec::pointList()`, no cyclic line and a supplied `FXRasterizer`.
`EffectPanel::doCreateVertex`/`addNewCube` delegate the existing
`PointListMutation`/`PointListMutationAction` append operation. `Interactor` and
`Interactor2D` own click, movement, moving-frame, selection, release, Pencil and
inverse/history sequencing. These are the reference, including their costs.

| Existing boundary | Reuse unchanged | Client facts/translation |
| --- | --- | --- |
| PointListInteraction, MeshClickSelection, MeshSelectionRelease | Selector routing, modifier, movement/release and selection rules | Physical Qt pointer/key state |
| Mesh2DSelection, PreparedMeshSelection, MeshSelectionView | Hit lookup, owning overlays, frame and selected-coordinate lifetime | Phase/Amp, flat noncyclic point list, captured IR target |
| SurfacePointDrag, MeshPointDrag, SelectionGesture | Single/group transforms and inverse coordinate deltas | Domain limits and source effects |
| CurveReshapeGesture, PointListMembership, PointListPencil | Reshape, append/erase/range replacement, original fitting and bounded history | IR mesh group, checked source completion |
| VertexScalarContextPublisher, VertexInspector | Existing inspector focus, selection, applicability and semantic edits | `VertexPropertySpec::pointList()` and IR source receipt |
| PointOverlayPresentation/Item, SelectionOverlayPresentation/Item | Original rails, points, current/selected ink and handles | Immutable owning products and Qt lifecycle |
| IrModellerGraphicSource and IrModeller | Binding, authored raw, filtering/convolution and deferred audio | Native source publication and explicit completion facts |

No new interpolation, point fitting, mesh traversal, selection algorithm or DSP
belongs in the Qt boundary. Document every newly discovered original policy in
the source owner or shared interaction core, not a second copied controller.

## Shared flat-point controller boundary

The native Waveshaper is the existing flat point-list caller. Its current sizes
are `WaveshaperPointEditor` 978/108 lines, `WaveshaperAuthoredView` 162/91,
`WaveshaperEditSource` 161/94 and its Qt model 230/98 (cpp/header). Copying that
controller into an IR implementation is prohibited and would repeat lifecycle,
gesture admission, source preparation and inspector policy.

Extract the common flat point-view and editor orchestration so Waveshaper and IR
both use it. `WaveshaperAuthoredView` already applies only common point-list
presentation; give that responsibility a shared name and remove the old concrete
implementation. Keep concrete effect source services below the controller. A
small source contract supplies captured target/binding, owning raw publication,
checked local preparation, active/detail facts and downstream publication. It
must not switch on effect kinds or import either effect's parameter/state types
into shared mechanics. Literal dimensions, group, limits and pointer formatting
are supplied by the host. Exact public names and extraction slices remain to be
chosen after the original gates establish which source facts actually vary.
`WaveshaperEditSource` also contains common scalar-context epoch/capture,
adjacent-point limits and group-handle binding. Share those responsibilities;
leave only actual effect owner policy concrete. Renaming the view/controller
while copying that source/context machinery into an IR class would retain the
same duplicated decisions.

The captured source port now carries one neutral preparation-purpose fact,
`Live` or `AuthoredEdit`, under the same existing source epoch. Pointer, Pencil
and chooser operations keep live preparation. Scalar context capture (including
quiet cohort installation) and history replay capture authored-edit preparation.
Wave ignores this fact and retains its original source operation. The IR factory
selects the matching shared facade operation; only
`IrModellerGraphicSource::prepareAuthoredEdit` decides whether the authored mesh
is the active impulse source. It takes SynthSource audio exclusion before
ResourceAccess, preserving C-to-A/B lock order even when the resource fallback
mutex differs. It validates the current target and both bindings, succeeds without
DSP while using the loaded wave, and otherwise delegates live preparation. No native imported-wave branch,
second epoch, or new SurfaceEditEffects state machine owns that decision.

This distinction preserves imported convolution history. The first unconditional
replay/scalar freshness correction recomputed an unchanged imported kernel,
resetting its history: characterization found eight additional rasterize requests
and two changed output phases per imported file. That failed correction remains
evidence. Live/chooser preparation is unchanged; unused authored edits only retain
their checked binding and queued authored raw/UI intent. Source and operation-count
proof must rerun after this purpose boundary before this slice is complete.

Deletion targets are the original Wave-only common view/controller ownership and
duplicate decision sites, not merely their filenames. Measure responsibilities,
policy sites, dependencies and baseline/after sizes. A facade around the unchanged
978-line orchestration plus a second IR state machine is not completion.

The Qt pointer input and authored canvas can similarly share the existing
`PointInput` contract, `WaveformCanvas` extension points and generic overlay items.
The concrete source-to-context model remains a narrow owner of Qt notification,
input token and lifetime translation. Do not reproduce event routing in QML.

## IR-specific facts

IR is bipolar in presentation; stored Phase/Amp coordinates and common point
limits remain 0..1. `IrModellerPresentation` owns the left domain/grid padding,
sample axis and zoom semantics. IR sampling begins at `IrModellerPadding`, while
pointer coordinate feedback converts the padded phase to a commanded sample
number and the amplitude to dB (`IrModellerUI::showCoordinates`). Do not infer an
IR x-min clamp from sampling padding or substitute Waveshaper's coordinate text.
Preserve the original integer truncation for the sample number and reuse
`NumberUtils::toDecibels`, including its absolute-value and `6*log(x)/log(2)`
semantics, zero text and existing formatting; do not substitute another dB rule.

Keep these products independent:

- Binding both IR rasterizers does not certify authored raw or audio readiness.
- Owner `updateDspSync` requests the existing graphic recomputation immediately
  and queues audio work; a real processing block consumes that audio action.
  The graphic path can retain previous output for an empty authored source or an
  unallocated graphic buffer, so a request alone does not certify fresh output.
- Original SourceIr traversal prepares raw, repaints IR, and updates canonical FX
  only when PostFX is eligible. Reuse the chooser slice's typed raw intent and
  per-drain owning receipt through the one existing products coordinator.
- Imported overlay visibility is `isWavLoaded`, while impulse source selection is
  `isUsingWave`. Loaded-wave preview can have legal empty authored raw and valid
  graphics. Preserve legal-empty admission and sparse selected-point paint; the
  independent original drag gate captures that state explicitly.

Both existing Wave binding predicates and IR binding predicates check the current
target, effective/durable mesh and owner binding; neither requires sampleability.
Keep that legal-empty admission. The differing source contract is Wave's
synchronous completion and owning raw snapshot versus IR binding plus a separately
completed raw receipt, immediate graphic work and deferred audio. Wave's concrete
parameter-detail path is not IR policy. Original movement/detail/release, imported
raw and scalar gates are frozen below. Projection consumes completed owning products;
it must not prepare raw DSP, force a graphic result into a readiness flag or drain
pending audio work.

## Original gates and completion evidence

The untouched mature interaction baseline at `5e25220d` now passes first/repeat:
two cases, 4,200 assertions each, 12 files and 412 recorded phases byte exact
(18,364,897 bytes per run). Eight drag variants cover enabled/disabled,
RT0/RT1 and authored/imported; four inspector variants cover enabled/RT modes.
The source/compiler closure retains 4,526 inputs, 54,175,786 bytes and 651 actual
compiler recipes with an immutable executable. The earlier four chooser receipts
remain byte exact after extracting the test-only fixture. C1 evidence uses
`c1-source-before`; the independent actual-window RED owns `source-before`.
See `build/qt-ir-points-integrated/original-gates-receipt.json` and
`original-findings.md`. No production preparation/interaction changed during
these captures.

Actual Main RED completes real click/down/two held moves/up at DPR1/2 before
failing solely on unchanged durable coordinates. Four intended failures and no
other failures/skips are sealed, with stable source/binary hashes and 16 images;
original/released IR crops remain exact. The fixture uses the actual plot region
and shared viewport projection, with read-only coordinates/selection facts.
See `qt-main-red-receipt.json`. There is one eventual full workflow source.

Imported empty-raw C1 before/hover paints no rails or points, yet durable-vertex
fallback finds the real point. Down prepares the moving packs and paints the
selected point alone. RT0 movement retains that sparse selected-point paint;
later SourceIr traversal produces the full raw/intercepts. Do not manufacture
geometry or disable input to hide that valid state.

The 12-vertex C1 baseline copies 27 Vertex values on the first movement and zero
on the second, then 51 at release; inverse replay assigns 12 each time. Its
VertexTransformUndo snapshots the entire affected mesh, including vector growth.
Deep Mesh/JSON/XML counts and unrelated Guide work remain zero. Native sparse
coordinate inverses must stay sparse rather than copying the old whole-mesh
history fallback. Required local raw/graphic/owning-overlay preparation remains
a distinct render cost; total movement is not claimed O(selected points).

Two direct source defects are preserved: authored point Undo/Redo restores
coordinates/raw but leaves graphic/audio at the dragged shape; inspector edits
leave graphic/audio at the prior source, without an audio rasterize request.
Add focused RED before bounded shared owner-preparation corrections. C1 scalar
callbacks retain their original no-coordinate-undo row and prior Delay history;
that existing policy is separate from source freshness.

Scalar detail/global eligibility differs from point dragging: down reduces iff
RT, accepted values refresh iff RT, and release restores/refreshes regardless of
enabled state. The native existing scalar dispatcher already owns this gating.
An extra C1 down Update after prior enablement comes from its documented retained
sticky refresh flag, not a new scalar eligibility rule. Preserve the raw reference
and qualify redundant transport work rather than copying it into domain policy.

A separate Create continuation gate matches the actual load-only source prefix,
without chooser preview/revert: first/repeat files are exact (two files,
2,194,274 bytes per pass). Enabled authored Create moves the appended point12.
Disabled imported Create selects12 but keeps old endpoint8 current at down; after
queued raw preparation, both movement updates change8 alone with selection[12,8].
Qt matches this original quirk. Keep it explicit in the GUI's literal expected
facts and `ui-bugs.md`; do not claim corrected new-point continuation or silently
replace it with the earlier empty-raw fixture. See
`create-continuation-original/{receipt,findings}.json`.

## Chosen extraction and publication boundaries

The existing 162-line owning view is now FlatPointAuthoredView, with its owning
Product in a neutral facts header. One FlatPointState owns the existing cache,
four packs, pivots/corners, source epoch, scalar publisher, adjacent limits and
handle recipes; one FlatPointEditor retains
input receipt and semantic gesture orchestration over the existing services.
Concrete source providers supply binding/display checks, currently available
owning raw, captured SurfaceEditEffects::Source and scalar preparation callbacks.
Those callbacks are values with existing lifetime/target guards. No effect kind,
parameter bank, duplicate source/context state machine or second cache belongs
in the common state. The buildable Wave-only boundary preceded IR composition;
its existing semantic and work-count gates must continue to pass.

The common outer command receipt replaces duplicated Wave/IR lifetime/history/
input-finish/mesh-ticket checks. It reuses SessionHistory::Operation and explicit
abort, with no destructor callbacks; concrete Prepared completion and typed source
publication remain in their hosts. Deletion targets include the original common
source/scalar bodies, not only the renamed view/controller. The build-only
`extraction-review.md` and `flat-point-extraction-plan.json` name exact ranges,
policy owners and provisional after-size targets; the applied responsibility
review records actual sizes and removed decision sites.

IR detail dispatch must also retain the original source graph: raw Reduce/Restore
notification first, then raw Update/eligible FX preparation. Reuse the existing
DynamicDetailUpdateable state for FX and its original PostFX connection rule;
pass that state into VisualDsp::Preparation instead of copying its reduction or
phase-unwrapping algorithms. Concrete IR facts enter the existing products queue;
no second coordinator or generic IR flag is added to flat interaction state.

Keep checked raw eligibility in IrModellerCurveModel. Decoration consumes an
owning value already installed/admitted by Source, then quietly installs point/
selection paint before canonical observers. Rechecks after foreign publication
use that same source predicate and existing round/lifetime. A consumed numeric
notification notice must not accidentally retire valid Decoration publication;
the existing retained raw identity/round are the source facts, not a new sticky
ready bit or independent point-model eligibility rule.

Existing Wave adopt calls scalar prepared/retired observers and is not a quiet
installation. Split geometry installation from those callbacks for IR. If scalar
context itself must be installed in the cohort, split install/notify in the one
existing VertexScalarContextPublisher, retaining its slot/epoch and ordinary
prepare behavior. Do not introduce a second publisher or observer queue.

Generic inspector publication lacks typed IR intent. Concrete captured scalar
preparation/publication must supply it according to the characterized eligibility.
A later weaker same-target generic fact must preserve an already-current raw
wait before invalidation/pull, matching existing products/Envelope/Guide stronger-
intent rules. Keep immediate no-products/no-pending fallback. Test this through
actual changed products/reentry or the completed public point cohort contract;
silent no-op pulls must not be blessed with trivial call counters/private getters.

## Integration checkpoint

Shared implementation, numeric/reference regressions, actual IR and shared Wave
window workflows, and Release proof are verified. Full frontend completion
remains open in the main migration plan. Evidence lives under
`build/qt-ir-points-integrated/`; failed and superseded receipts remain immutable.

The Wave-only extraction now serves both effects. Original Wave controller
978/108 lines becomes literal construction21/14 over one FlatPointEditor959/114
and State305/128; Wave source161/94 becomes its50/15 policy factory. The shared
Frame128/69 deletes duplicated outer command lifecycle bodies from both hosts.
The Qt transport is shared275/121, with Wave25/17 and IR93/44 literal/cohort
clients. One53-line QML canvas owns shared rails, points and selection layout;
the leaves provide typed input and the IR graphic underlay. Cache, frame/pivot,
adjacent limits and scalar epochs are owned once. The959-line editor receives a
cohesion review rather than another input lifetime solely to reduce line count.

One existing products queue carries typed raw/detail intent; DynamicDetailUpdateable
retains original FX connection behavior. Source installs current raw before
Decoration quietly installs owning point paint and scalar context. Checked observer
delivery uses the same source admission and publisher epoch. Empty raw remains
legal input. Document replacement clears old transient detail without preparing
old-target raw against a new document. Double restores inspector availability but
retains C1's cached summary until a semantic selection/value event updates it.

The shared ordinary point branch now publishes owning selected-point paint and
inspector selection after writes, as C1 does. It adds no frame capture, DSP or
IR-specific branch. Captured AuthoredEdit preparation skips unchanged imported
convolution kernels/history only when the loaded wave is the active source;
Live/chooser preparation remains unchanged. Source policy is centralized in the
shared IR facade with audio-C before resource-A/B lock order.

The corrected C1 first/repeat gate matches all12 files byte for byte
(18,365,177 bytes each). Four imported JSON files are whole-byte original matches
after schema/baseline tags alone. Authored changed fields are narrowly mapped to
independent frozen original products or the public BlockConvolver oracle;
40 scalar output fields are qualified by the explicit authored-freshness contract,
not claimed old-output bit parity. The rejected unconditional hook's imported
history reset and all older source observations remain preserved. Final
`inspector-final/receipt.json` revalidates the exact scoped C1 output.

Current focused native/publication/quiet-publisher checks pass12/68,891. Wave
points/chooser/inspector pass20/508,735 and Wave membership/Curve/group/Pencil
pass17/1,224,500. Rendering passes20/61,708, shared choosers12/1,275 and document
contracts18/31,267, with configured reference corpora and no skips. C1 supported
headless/runtime reference checks pass17/11,012; its other related source/control
checks are separate from the immutable full point/inspector gate. Native phase
vectors remain fixed as unrelated Guides/history grow, with no deep Mesh,
Vertex-copy, JSON/XML or unrelated Guide preparation. Fourteen real imported
convolution blocks remain exact through replay and scalar edits.

The earlier full model sweep reports674 cases:622 pass, two old-contract failures
and50 optional reference skips. Both failures reproduce in the preserved earlier
binary and their pointer-identity/observable-gap premises predate this slice.
Separate test-only maintenance now verifies stable provider forwarding and an
explicit real preparation gap. All625 established cases run pass6,551,765 assertions
with50 optional reference skips; new surface-Erase RED is separate. See
`build/native-model-contract-maintenance/`, `baseline-incidents/contract-review.json`
and `ui-bugs.md`. The earlier failing receipts remain preserved.

Actual Main's full point/inspector/preview/Double/compact/preset-retirement and
creation/Erase workflows pass both enabled-authored and disabled-loaded rows at
DPR1/2:12 passes, no skips,104 images. Shared Wave point/membership/Curve/group/
Pencil/chooser window regressions pass84 checks with168 images across both DPRs.
Debug and Release Qt/normal C1 build; actual Release Cello starts
audio, captures1920x1016 and exits normally. Legacy exclusion passes Debug/Release.
Final architecture review finds no copied domain algorithm or extra coordinator;
25 real LLVM18 units have27 reproduced old advisories and zero new/unqualified
findings. See `final-production-review.json` and `tidy-review/final-results.json`.

## Toolkit retirement follow-up

Actual Main at 880x540 gives the IR curve/input zero bounds while their QML
`visible` property remains true. An owned pointer stayed pressed and its domain
edit stayed active. `AuthoredPointInputItem` is the existing toolkit capture owner;
extend its visible/enabled retirement boundary to zero width or height using the
same checked `clearCapture` path. This is O(1) per layout change, performs no
numeric preparation of its own, and adds no family-specific QML state or second
input lifetime. Restore positive bounds without reviving the old input token.
The physical regression keeps the real press, resize, release, restoration and
unchanged durable/history assertions. Zero geometry is observed separately from
visibility rather than changing layout policy to satisfy the fixture.

The IR Decoration consumer must also check its inherited numeric-source lifetime
before accessing the outer curve's raw admission, including after scalar
observers. During member destruction the outer QObject pointer can still exist
after its raw/product members have retired. Reuse `curveSource()`; do not add a
second raw predicate. The real teardown regression drains a legal-empty raw round
from the loaded-WAV source while numeric destruction is notifying observers.
This is a preventive lifetime correction; the invalid first fixture's empty
identity premise is preserved separately and is not a behavioral RED claim.

## Acceptance contracts

The verified original gates capture C1 pointer-down, two distinct moves,
pointer-up, Undo and Redo with real input and inspector publication, covering enabled
and disabled IR, realtime on/off, authored and supported imported-wave state. Native and window evidence must
retain these observations and shared interaction coverage for
hover/current, additive/marquee selection, retained moving packs and view changes.
Include a second update in each live semantic gesture. Do not seed private DSP or
force current/selected pointers. Preserve failed proof and raw source closure.

Record current/selection/four moving packs, six-coordinate storage, authored raw,
graphic impulse/magnitudes, pending audio and real-block audio products separately.
Also record inspector applicability, callback phase order, paint commands and
operation counts. Movement may scale only with the edited selection and required
local products; enlarge unrelated Guides/history and require fixed copy,
serialization, lookup, preparation and rebuild counts per phase. Navigation must
reuse prepared products and never repeat DSP or one-mesh history capture.

Retain the completed refactor, style/hot-loop/audit review and semantic/window
evidence for future changes. Verify actual Main
authored overlays/input at normal, expanded and hidden/minimum layout, both DPRs,
enabled/disabled and imported-wave states; include preset replacement, chooser
preview/revert/accept, inspector, Undo/Redo, window closure and foreign-observer
retirement. Rerun Wave shared-controller/source/chooser/selection regressions.
Commit the coherent slice, update the main migration checkpoint truthfully, then
continue its remaining frontend completion criteria.
