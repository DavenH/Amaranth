# Native Waveshaper Pencil editing and creation

Status: **implemented and verified**. Real Waveshaper Pencil Edit/Create now
reuse the shared PointListPencil owner, with owning gold/blue path paint, original
physical release, source/transfer behavior and separate durable history. The old
GuidePencil pair is deleted and Guide uses the same stroke engine.

Six native cases pass 155,884 assertions; related contracts pass 113 cases/
21,416,393 assertions with no skips. Actual Main passes six phases at each DPR 1/2,
covering normal 1920x1016 and minimum 880x540, enabled/disabled input, two movements,
sparse up and exact Undo/Redo. Guide's full 20-phase window suite passes. Four
focused rendering cases pass 61,062 assertions; five shared cases pass 1,926 and the
legacy-presentation exclusion passes. Final original post-gates preserve all 14
reference files/35,383,344 bytes exactly across five fresh processes. Debug and
Release apps build; Release starts audio, captures 1920x1016 and exits normally.

Eight production units have zero new LLVM18 advisories; eight old Guide advisories
are independently reproduced. The responsibility/style/audit evidence and all
source/compiler/binary closures are indexed by
`build/qt-waveshaper-points-integrated/pencil/manifest.json`. Whole-frontend parity
remains in progress; Waveshaper chooser and IR authoring/chooser are separate work.

## Scope and authority

Deliver original Pencil Edit and fitted Create through the real Waveshaper canvas,
including owning orange path/blue raw tail, physical release, retained source and
transfer behavior, durable inverse/replay and checked retirement. Waveshaper
chooser and unrelated universal keys remain separate visible slices. Model and
deconvolve belong to other sample workflows, not to WaveshaperUI.

WaveshaperUI inherits EffectPanel's Phase/Amp, zero-hidden-dimension Interactor2D.
The authoritative input sequence is Interactor::mouseDown, doDragPaintTool,
mouseDrag and doMouseUpPencil, followed by Interactor2D::commitPath. Existing
PencilInteraction owns button choice, smoothing, endpoint and sparse edit proposals;
AutoModeller::modelToPath owns fitting. PointListMutation and its existing native
PointListMembership service own ordered replacement and inverse storage. No new
interpolator, fitter, range-erasure loop or mesh copy belongs in this slice.

With default left selection, left Pencil edits and right creates; the saved
right-selection preference reverses the buttons. First movement appends the raw
down/current pair. Later movements append previous-smoothed +0.2*(raw-previous).
The movement cap is 2,048 path points. Normal physical release appends the last raw
drag pointer, not newly supplied mouse-up coordinates. Preserve reverse/repeated-X
and zero-span behavior of the current shared cores. Grid snapping and group
collision proposals do not belong to flat Pencil edits.

Edit scans the current flat mesh and applies only the latest smoothed segment's
Amp proposals through the existing Resampling/Buffer implementation. A touched
point requests local preparation even when its value is equal. One inverse owns
all touched Amp deltas across the stroke; it is called Transform Vertices. Create
only paints a path during movement, fits once at normal release with
modelToPath(path,1,false), and submits one owning half-open[start,end) replacement
called Pencil Draw. Preserve fitted order/Curve values and untouched endpoint
retention through PointListMutation; do not invent a per-point action loop.

## Reuse and deletion target

The former GuidePencil was already a numeric point-list stroke owner. Its only dimensions are
literal Phase/Amp; it depends on PointListMembership, VertexCoordinateEdits,
PencilInteraction, AutoModeller and PencilPathPresentation. It contains no Guide
layer, table, noise, gain or runtime policy. It is now PointListPencil; the Guide caller and CMake references migrate
mechanically before the Waveshaper caller is added. The old header/source pair and
code names are deleted, with no alias, copied Wave stroke or parallel fitter.

The shared owner retains path/edit/fitter state and one quiet history transaction.
Its binding translates target/mesh and checked coordinate-target capture only.
WaveshaperPointEditor keeps input receipts and composes its existing
SurfaceEditEffects source; Guide keeps its own table/publication route. The shared
stroke must not decide source activity, prepare a Guide table, publish inspector
focus, select an effect, rebuild a mesh cache or own another source epoch.

The reuse audit found a real lifetime defect in the former GuidePencil lifecycle. finishCreate calls
membership.replaceRange and finishEdit calls edits.commit; each may enter foreign
history-scope or membership callbacks. The former implementation subsequently
read gesture/owner state. A bounded retained owner/capture-generation fence
and local completion facts now protect the measured reentry boundaries, following
the established Curve/Selection lifetime contract. Reject an old same-target
continuation after retirement or successor capture. This is a shared ownership
fix, not a reason to duplicate the stroke in the new frontend.

## Shared replacement completion boundary

The shared stroke must preserve one numeric replacement owner while allowing the
Waveshaper's original synchronous source/selection phase before final current
assignment and path clearing. The shared seam is a per-finish
AfterReplacement callback over a copied Completion/binding and the last inserted
control-thread vertex alias. The existing PointListMembership service still owns
all range mutation and history; the callback adds no fitter or storage loop.
Guide's default empty hook retains its established source route. The Wave caller
uses its already captured SurfaceEditEffects event and input receipt; it does not
begin a successor event inside the callback or store a parent callback bundle.

The shared owner copies completion facts and callback before callouts, fences
history-scope construction, commit and callback return by retained owner/capture
identity, and clears its path only after a current accepted continuation. A quiet
committing-membership fact distinguishes its own forward interactive ReplaceRange from
an external membership replay. During the own write the parent retires numeric
cache/context aliases without abandoning the executing stroke. External replay
must revoke the old input, including a replay from a source observer after the
replacement has committed. The callback validates storage membership of any
returned last-inserted alias before assigning it; stale aliases cannot resume.

The last inserted alias is not an owning render product. It remains confined to
checked control-thread completion, like the existing append result; published
paint stays owning. Preserve the original sticky hit indices and storage order
rather than sorting or manufacturing a new hit. Exact callback-time path/indices/
paint facts are directly frozen by the original recorder before this seam is applied.
No new preparation counter or source-family branch is needed.

Membership's interactive write also needs a synchronous per-invocation quiet
admission predicate. A scope factory or quiet Before callback can retire a Create
without clearing durable history or starting a successor; merely checking the
capture after replaceRange returns would reject completion after a late write.
The stroke supplies its existing retained capture check, and the service checks
it after scope construction and after Before, before storage mutation. The
predicate is never stored in a durable action or applied to replay. Later commit
retirement follows the existing rollback/history policy for already applied
numeric state. The old-API retire-only test first fails on late storage/history writes. The narrow
admission fix then passes all seven shared lifetime cases (524 assertions), and
56 established Guide/membership/history cases pass (43,069 assertions). No
Action/replay body changed. RED/GREEN receipts are under
`pencil/point-list-pencil-draft/membership-admission`.

## Waveshaper-specific facts to characterize first

Original flat Create has distinct current/callback ordering. PointListMutationAction
clears selection/current and synchronously prepares the actual resource and
selection frames for a replacement. Interactor2D::commitPath then assigns the last
inserted vertex as current. Generic mouse-up refresh follows. Guide's parent
currently clears current on membership completion. Reusing its stroke does not
license copying that parent decision to Waveshaper. Freeze original values,
ordered membership, current/four frame packs, selection/focus callbacks, owning
paint and raw/transfer products around the actual release and action drain.

Waveshaper remains editable while disabled. Its existing graphic source prepares
the real FX rasterizer; the effect updates its 2,048-value transfer only while
enabled, retaining that table while disabled. SurfaceEditEffects continues to own
local/canonical/detail cadence and inverse publication. Do not substitute Guide's
table or infer numeric preparation counts from updater hooks alone. Original
Create may perform both its synchronous replacement completion and generic
release preparation; characterize the actual phases before deciding which work
can be coalesced without changing observable callbacks or source settlement.

The fitter's default RNG seed is wall-clock time. AutoModeller(seed) already
provides a same-seed authoritative numeric test boundary; Guide's current Create
coverage explicitly qualifies that boundary. A strict full original/native
Create comparison must use an honest recorded deterministic fitter contract, or a
genuine path whose fit has no randomized interior optimization, with the broader
shared same-seed proof retained. Do not normalize fitted values, replace the
fitter, inject synthetic mesh/DSP data or claim independent wall-clock fits are
byte-equivalent. Record the selected proof boundary before freezing fixtures.

The verified bounded recipe is a genuine horizontal Create stroke: down at
(42,130), movements at (300,130) and (557,130), using the unchanged original
600x260 viewport and zoom[.0625,.0625,.875,.875]. It produces exactly two fitted
endpoints at Phase .123750001192093 and .87405800819397, both Amp .5/Curve
.800000011920929. AutoModeller::fit has no interior iteration for two points and
therefore consumes no random draws. Actual storage retains three old points and
appends those two new points: old Phase .125 is removed and .875 retained.
First/repeat files match byte-for-byte. This supplies a bounded original oracle for native parity, with shared same-seed
tests retained for randomized interiors.

The first proposed (75,130)→(300,130)→(525,130) recipe assumed a full-domain
viewport. Its observed first run rejected Phase .171875==.125 after confirming a
two-point fit; the real interval removed no old point. Complete rejected source,
compiler/build/run receipts, log and passing Edit output remain under
`pencil/rejected-create-viewport`. Only physical input positions and the endpoint
expectation were corrected; no zoom, numeric, fitter or storage behavior changed.
No controller seed injection, synthetic point data or value normalization is used.


## Composition review before parent growth

The committed group parent is 802 cpp/97 header lines. Its paint owner has
already been extracted; the bounded extraction removes source/scalar and
literal drag/handle source facts before Pencil routing. Its patch is preserved at
`build/qt-waveshaper-points-integrated/group/next-source-extraction.patch`.
It reduces the parent to 703/94 and introduces a 157/93 source owner. Debug
CycleQt, CycleNativeViewModel_tests and CycleNativeView_tests compile successfully.
Existing Wave/shared point, membership, group and gesture-lifetime contracts pass
18 cases / 996,931 assertions with no skips. Build and run receipts are
`pencil/source-extraction-build.log` and `pencil/source-extraction-regressions.json`.
This verifies the bounded extraction, not Pencil behavior.

WaveshaperEditSource borrows the parent's one PreparedMeshSelection and collider
slot. It owns the existing graphic facade, scalar publisher, source epoch,
preparation/publication counters and one external changed observer. Its returned
SurfaceEditEffects packet delegates the original current/active/raw/detail/publish
facts. Parent input owner/serial/token, frames/down pivots/corners, transaction
composition and authored view stay separate. Source binding/activity has one
authoritative boundary. No second cache, collider, current/selection product,
coordinator or frontend-family branch is introduced.

The parent supplies the existing packet's local hook per capture, retaining its
input-owner cell and the packet's checked current predicate before adopt(). This
hook publishes owning view metadata with the current token before scalar observers.
The source stores no parent callback bundle or parent pointer. Scalar preparation
receives an already checked effect packet; the parent checks input receipts before
and after observers. Literal point/group context facts move unchanged, with world
pointer and original down pivots/corners passed explicitly. Shared math remains
in the existing cores, following TimeEditSource's dependency direction.

Advance the source epoch at the exact previous source-admission boundaries,
including immediate withdrawal when the parent destructor nulls its input owner.
Keep scalar retirement at its original later phase. Membership retires only its
scalar context and preserves source epoch, so coordinate/membership replay retains
its existing ownership. The source destructor nulls its own cell before cleanup.
A source extraction is accepted by removed responsibilities and unchanged complete
semantic/cost/lifetime proof, not by moving identical callbacks to a switchboard.

The final routing parent measures 839/99, a net increase of 37 cpp lines over the
committed 802/97 group owner after removing its source policy. The refactor pass
centralizes five identical quiet capture-retirement sequences in abandonCaptures.
This crosses the 800-line review trigger: its responsibilities remain checked input
receipts, delegation to point/Curve/group/Pencil owners, and orchestration of the
original frame/source/notification phases. Stable collaborators own numeric edits
(VertexCoordinateEdits), ordered mutation (PointListMembership), stroke/fitting
(PointListPencil), paint (WaveshaperAuthoredView), source admission/scalars
(WaveshaperEditSource), and effect cadence (SurfaceEditEffects). No second source
policy or numeric algorithm is added to the parent. The complete production diff,
largest files, new branches and mature-source overlap were reviewed after parity
passed; sizes and policy owners are recorded in tidy-review/architecture-style-review.json.

## Complexity and verification

Create movement retains original O(1) append plus required O(p) owning path paint
for p stroke points. Release performs one existing sort/1,024-sample fit and local
ordered membership work; do not claim fitting is free. Edit movement retains the
original O(n) scan of current points plus k touched writes/local FX preparation.
Native inverse capture covers only touched fields. Unrelated Guide layers,
history, audio resources and other panels must not increase those phase counts.
Navigation reprojects owning path products without another fit or raw preparation.

Freeze the next original fixture/compiler/executable closure after the group
commit. Preserve all twelve established point/membership/Curve/group receipt files
in separate fresh-process tag runs because copy counters are process-wide.
Use a small pair of cohesive Edit/Create cases with two movements, sparse up,
actual enabled/disabled source behavior and prior real Delay inverse/replay.
Include touched→miss release, reverse/repeated-X or zero-span behavior where it
changes the shared contract, avoiding a preference/source/path cross-product.

Establish actual Main RED through existing tool/input owners before production.
Final proof includes owning path paint and full source/numeric parity, quiet
Edit-retain/Create-discard, fitting/membership/replay callback retirement and
same-source successor safety, existing Guide/shared regressions, DPR 1/2 at normal
and minimum sizes, operation counters, refactor/style review and original post-gates.
The complete visible workflow and named deletion targets are verified. Independent
reviews caught scope-construction and rejection cleanup gaps: checked owner/capture
identity now precedes borrowed owner access, and a rejected scope clears only its
matching old input. The old-API parent test reproduces both a stuck press token and
a completing latch after Create, then proves a fresh two-move Edit and exact
source/mesh Undo/Redo after correction. Shared retire-only tests also prevent a
late fitted storage write while retaining the unrelated Time inverse.

The first native comparison preserved one failing exact tail-pixel assertion:
120 versus 119.999992371. Original Panel::drawPencilPath routes both world tail
endpoints through CommonGfx's scalar sx/sy; the body uses Buffer projection. The
new test had buffer-projected both tail endpoints, while the shared frame mixed
a buffer-projected start with a scalar end. The bounded correction scalar-projects
both original world tail endpoints, retaining Buffer projection for the body.
World coordinates, colors, widths and pixel equality remain exact; no tolerance
or fitted-value normalization was introduced. The corrected comparison passes.


## Original proof checkpoint

`build/qt-waveshaper-points-integrated/pencil/enriched-callbacks/original-gates-receipt.json` records
the accepted source/compiler/executable closure and all fresh-process commands.
The closure has1,083 inputs/5,858,037 bytes at `3d6ed637`; fixture SHA is
`89aa53a85b2ba5181269aa6e48b39fa55982f8ed3d8d6e71ba8b0b138d43ebb4`.
The accepted Debug Cycle_tests build and all runs exit normally. First passes
2 cases/544 assertions; repeat2/550. Both new files are exact (9,355,476 bytes),
covering 18 enabled Edit RT0 and 18 disabled Create RT1 phases. Separate old point,
membership, Curve and group tags preserve all twelve files exactly. The accepted
executable SHA is `bdde244c2c2feae76e7a16e83221090707b0e51f188ef89babc393588bb0d499`.
The earlier accepted gate set remains unchanged at its original top-level Pencil
paths. All previously captured observation values match exactly; only the three
explicitly added callback fields are new. The earlier enabled Edit file also
matched the rejected first-run recipe.

Edit's first segment changes the real .875 point; its second smoothed segment
misses. The last raw drag endpoint reaches the actual stored Phase .9375 point,
whose Amp changes at physical release. Sparse up contributes no new coordinates.
Only Amp changes, one Transform Vertices inverse restores exact storage/transfer,
and the prior real two-update Delay inverse remains separate.

For disabled Create, both moves retain all original storage/rawFX/transfer,
while actual Panel::drawPencilPath records the blue two-point raw tail, smoothing
state and orange path (two then three points). The third selection callback sees
five stored vertices, cleared current (-1), empty selected frames, already prepared
new rawFX arrays matching final release, and the retained original transfer.
After mouseUp, current is the last appended index4, path/paint are cleared and the
indices remain sticky[1,-1,2,-1]. Release-ui changes none of these facts.
Release-action increases only the wave/FX updater hooks0→1; other stages and
Reduce/Restore remain unchanged. Undo/redo clear current, retain those indices,
append selection callbacks4/5 and restore/reapply the exact numeric source.

The enriched third callback directly records indices[1,-1,2,-1] and the endpoint-
inclusive four-point path: Phase .1237500012, .5, .5749583244 and .8747916818 at
Amp .5. Actual Panel::drawPencilPath commands retain line width1: a degenerate blue
raw tail at the last endpoint, smoothing, and the orange four-point strip. This
occurs with cleared current and newly prepared FX before event return. Final
release instead has current 4 and empty path/paint. These observations are saved
separately in `enriched-callbacks/create-release-observations.json`; no source-order
inference is needed for callback-time path visibility. Updater hooks still do not
directly count synchronous raw preparation invocations, and no counter is added.

Actual Main RED remains sealed at `pencil/qt-main-red-receipt.json`: setup/cleanup
pass and four missing-domain failures follow two movements/sparse up at normal and
minimum sizes. The final same workflows pass at both DPRs, with unchanged numeric
assertions, in `pencil/gui-receipt-final-green.json`.

The first integrated Create images visibly contained the thin path but failed
fully-covered-pixel hue thresholds. Preserve that failed run at
`pencil/native-dpr1/integration-first`. The final test toggles only the owning paint
item, requires a measurable pixel delta, and checks source-over compositing against
the original gold/blue palette at measured antialias coverage, allowing only bounded
eight-bit rounding. Exact model colors/world coordinates/pixel projections are
unchanged, and production line width/paint is unchanged. Final captures include
both source states, sizes and DPRs; effect title labels retain their darker recipe.

Native indices not exposed by owning paint are not claimed as directly read.
Sticky-index paint is exact, while actual post-Create current 4 is separately proved
by the next cached Selector press without hover, before trailing locate.
