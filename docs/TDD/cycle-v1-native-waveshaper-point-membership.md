# Cycle v1 native Waveshaper point creation and deletion

Status: implemented and verified for the visible scope below. Curve reshape is
verified separately in its design; group/Pencil and chooser/model/deconvolve remain incomplete. Authored point dragging is committed as `f38acb8b`; the intervening
completed-frame/paint work is now committed through `dcfeb061`. Freeze the new
original source/compiler closure at that post-performance base before changing
membership production. Earlier point-drag archives remain immutable.

The actual Main RED is sealed against the established frontend: eight real
Create/Delete/Backspace/Edit→Erase cases at1920x1016 and880x540 fail only their
expected storage mutation (4 points stay4 instead of5/3). Setup/cleanup pass and
the process exits normally. No missing future API/component is the failure.
Evidence: `build/qt-waveshaper-points-integrated/membership/qt-main-red-receipt.json`.
Original membership first/repeat each pass2 cases/1,366 assertions; the four full
receipts are byte-identical. The prior four point-drag receipts remain byte-exact
on the final original binary (2/1,034). Frozen compiler/source closure968 files/
5,544,658 bytes and executable hash are retained without library/binary copies.
Evidence: membership/original-characterization-report.json and
original-phase-analysis.json under that same package. All140 phase snapshots have
finite2,048-lookup tables and no foreign aliases. Rejected fixture-only attempts
are retained separately: real box selection requires Shift+opposite button, and
a second empty Erase is correctly disabled. Neither was a production defect.

## Verified checkpoint

Opposite-button creation, two held moves/sparse release, focused Delete/Backspace/
Edit→Erase, separate coordinate/membership/prior Delay inverses and genuine empty
first/second-point recovery work through real owning sources. Enabled and disabled
curves remain editable. Shared PointListMembership replaces and deletes the Guide
pair; both Guide callers use it. The existing SurfacePointDrag completion prepares
held Erase once after the structural write. Inspector Erase capability and key
transport reuse existing owners, with unhandled keys propagated to parent shortcuts.

Debug new membership/lifetime4 cases/388,505 assertions pass, including138 strict
original phase comparisons (the two box-selected setup phases use equivalent real
Shift-click input instead). Existing Waveshaper/Guide/shared drag44/1,334,066 pass;
rendering9/297 plus one optional frozen-selection reference skip and the legacy
boundary pass. Actual Main membership10, existing Waveshaper10 and focused Guide
membership/Pencil5 phases pass normally at the supported sizes. Space propagation
has a focused failing-before/passing-after assertion. Source/DTO tests explicitly
distinguish a fresh absent numeric packet from an exactly retained null packet;
empty paint remains empty, and nonempty samples/old four gates remain strict.

All9 LLVM18 units exit0 with zero new advisories. Fourteen unchanged sites are
independently reproduced against baseline sources. The refactor/style/size/hot-loop
and architecture checks pass; architecture size advisories belong to unrelated
existing Cycle V2 files. Production ownership stays separated: ordered delta with
PointListMutation; admission/history with the272cpp/70h service; gesture completion
with SurfacePointDrag; source/inspector orchestration with613cpp Wave editor;
Qt capture/publication with229cpp model. Guide parent975cpp has only mechanical
replacement. No family switch, duplicate algorithm or canonical coordinator is added.

Debug and Release CycleQt build. The actual Release Cello app starts audio,
captures1920x1016/DPR1 and exits normally. Normal/minimum workflow captures and the
Release scene are reviewed. Evidence: `build/qt-waveshaper-points-integrated/membership/manifest.json`. The executables embed the preceding commit normally;
no compiler/version wrapper was used.

Post-extraction original gates pass separately in fresh processes: old2/1,034 and
membership2/1,366, all eight sealed files byte-exact. A combined4-case invocation
fails receipt byte lengths; those lengths match the process-global vertex-copy
counter arithmetic. This attribution is still qualified without a combined actual
JSON capture. Preserve the failed combined run and the passing isolated recipes;
do not claim the combined run passed or change the oracle to absorb the difference.

## Complete visible scope

Support Selector opposite-button creation, two held coordinate updates and sparse
physical release; Delete/Backspace and the existing focused Edit → Erase route;
and deletion to empty followed by genuine first/second-point recovery. Enabled and
disabled Waveshaper curves remain editable. Retain the darker effect title and
the existing owning curve, intercept, current and selected-point paint.

Creation records one membership inverse at down. Actual held movement records a
separate coordinate inverse. Deletion during a held drag completes that coordinate
gesture before detaching points; the old physical release cannot affect a
successor. Preserve older coordinate and Delay inverses across membership replay.
Do not add Pencil, reshape, marquee/handles, chooser/model/deconvolution, IR
authoring, a universal Select All command or unrelated keyboard bindings.

## Original authority and preparation phases

`cycle/src/UI/VertexPanels/EffectPanel.cpp::doCreateVertex` calls
`addNewCube(0, currentMouse.x, currentMouse.y, 0)`. Despite its inherited name, the
latter appends one `Vertex(x,y)` with Curve zero through
`PointListMutation::prepareAppend` and `PointListMutationAction`. The mesh remains
a flat Phase/Amp point list: no cube allocation, collision recipe, normalization
or durable sorting belongs here. Preserve pointer coordinates through the existing
view conversion; do not introduce a new creation clamp or snap algorithm.

`lib/src/Inter/Interactor.cpp::mouseDown` prepares moving frames before selecting
the action, then creation, extra-down, focus, refresh and trailing locate. Its
CreatingVertex held transition enters DraggingVertex and re-admits current when
needed. Reuse `PointListInteraction` for actual Selector/button intent, including
saved SelectWithRight, and the existing shared movement/frame policies.

`Interactor::eraseSelected` captures its target, commits a pending transform and
applies the existing release/detail decision before the no-hidden
`PointListMutation::prepareErase` branch. There is no minimum-point guard in that
delta. `cycle/src/App/KeyboardInputHandler.cpp::CommandEraseSelected` is the real
keyboard route; its `finishSelectionEdit` also sets an untracked dirty latch.
Capture that C1 bookkeeping separately from native semantic inverse history.

`lib/src/Inter/PointListMutationAction.cpp` is the source/preparation authority:
append initially queues preparation, erase prepares immediately, and inverse/
replay clears current/selection as required before completion. Its existing
`VertexTransformReplay` now uses target-qualified `WaveshaperGraphicSource` for
the corrected real FX/transfer preparation. Preserve queued graph cadence and
record down-sync, UI drain and actual action drain separately. EffectPanel also
sets DidMeshChange and Interactor::mouseDown refreshes the real FX/transfer before
returning, so do not assume down-sync is storage-only or stale. Let the owning
products and direct-versus-observed work establish each preparation phase.

Empty needs observation before policy. `Waveshaper::setMeshAndUpdate(empty)`
explicitly clears the table, whereas membership completion uses
`updateDspSync`: it updates the existing FX role and, when enabled, calls
`WaveshaperTransfer::rasterizeFrom` on its sampler. Those are different entry
paths. Record actual empty FX, sampleability and all transfer values; do not
assume that they produce the same table or bypass preparation to obtain an
expected result. Disabled editing retains the established owner table policy.

Enabled empty and first-point membership completion are now observed: zero/one
intercepts, no wave samples and sampleable=false, with the literal finite transfer
range±0.1666666716 in both phases. The second point restores sampleability (two
intercepts/96 wave samples). Disabled editing keeps its established transfer table
through all three states. Preserve these real updateDspSync values rather than
substituting setMeshAndUpdate(empty)'s zero table. C1's command dirty latch remains
set after undoing held Erase history; native semantic inverse history remains
separate from that independently captured untracked bookkeeping.

Held erase has one synchronous raw update on the post-write three-point mesh and
none on the pre-write four-point mesh. Late physical release adds none. Enabled
RT0's UI restore, membership action and older coordinate callback retain their
observed queued work; disabled RT1 has no UI restore. Append has one down-sync raw
update, none at UI drain and two at actual append-action drain (direct preparation
plus graph update). These are separate raw owner/graph observations, not inferred
transfer counts or a requirement to add redundant native preparation.

## Shared ownership and deletion targets

`lib/src/Curve/Mesh/PointListMutation` (205 cpp /70 header lines at design) already
owns flat append/erase/range replacement, exact ordered identities and absent
vertices. Reuse it unchanged. The hidden-cube `MeshPointMembership` service is
not this storage policy and must not acquire a flat-point family branch.

Extract `cycle-qt/src/domain/GuidePointMembership` (142 cpp /59 header lines) into
`PointListMembership`. Its single family restriction is the GroupGuideCurve check
in `resolve`; supply that group as a constructor fact instead. Keep its captured
Binding, append/erase/replaceRange, history action, selection clearing and replay
target in one owner. Migrate GuidePointEditor and GuidePencil mechanically and
delete the old pair; retain Guide's original source/table completion with Guide.
Do not copy the service or the large Guide editor into a Waveshaper sibling.

WaveshaperPointEditor (511 cpp /111 header lines at design) remains the source,
input and inspector owner. Add named create/erase/replay orchestration around the
shared membership service. Keep one PreparedMeshSelection, stable
VertexCoordinateEdits and source lifetime resolver. `SurfacePointDrag::capture`
already accepts `MeshPointDrag::Origin::Created`; use that continuation instead
of recreating its first-update, coordinate inverse or release machine.
`SurfaceEditEffects::prepareTargetReplay` already accepts a membership target
without a fabricated vertex. Membership replay is consumed before coordinate
replay, followed by the existing real source completion.

Structural writes must retire scalar/current/frame borrows before detach and
reindex the existing prepared cache after successful storage mutation. Do not
advance a durable layer target merely to invalidate interaction aliases: older
coordinate inverses must work after membership undo restores their indices.
The shared Before hook is quiet alias retirement; revalidate the retained history
operation, target and owner after it. Finish/observer/source callbacks remain outside
its numeric write scopes. Quiet writes use audio → storage exclusion. If shared replay needs a retirement
hook, place it at this single membership boundary and migrate both callers;
do not add a second resolver or a callback switchboard to WaveshaperPointEditor.

Prepare FX/transfer through the existing facade and SurfaceEditEffects once,
then adopt fresh owning geometry before publishing. Retain the existing
SourceLayerRefresh route, disabled/RT eligibility and pending-effect settlement.
No Guide table bake, new rasterizer or whole-mesh/table history snapshot is needed.
Extend the existing publisher's once-installed Erase capability, using the same
quiet canErase predicate as the command. Reuse AuthoredPointInputItem's erase-key
transport and the current Inspector opening receipt; no panel-kind dispatch in
Session, EditMenuModel or QML. Revoke capabilities before owner teardown.

### Concrete shared write contract

The shared service takes one group fact and one optional
Before(binding, mutationKind, forward, interactive) callback. This hook may revoke
scalar admission quietly and retire pointer/frame/cache borrows; it must not finish
input, notify observers, prepare/publish sources or destroy the engine/audio owner.
Session replay already holds the audio gate around history actions, so invocation
is outside the service's own locks, not necessarily its caller's audio scope. Normal
prepareReplay/adopt delivers scalar retirement after that outer scope ends.

The service retains a small
lifetime cell before acquiring a history operation (whose scope factory can also
call out); destructor entry nulls the owner before history.clear. Actions retain
that cell, binding and delta instead of a raw service reference. Copy the callback
before invocation and re-resolve operation, live owner, target and the editor's
existing successor receipt afterward. Preserve Guide's established replay-refusal
semantics; do not import the hidden-mesh service's different refusal policy.

Shared numeric admission/planning/write uses audio → MeshLibrary exclusion only
around quiet target checks, PointListMutation and selection bookkeeping. End both
scopes before history/publication, notifying scalar retirement or source callbacks.
Waveshaper keeps its own resourceMutex/FX preparation. No family-specific lock
callback or second storage-policy owner is introduced. The Before callback carries
the existing kind/forward facts so initial Append can retain its pre-action moving
basis while detach/inverse clears current/scalar/frame aliases. Reindex the existing
prepared storage cache once after structural success; keep durable layer identity
stable so older coordinate inverses remain usable after membership restoration.

### One final source preparation for held Erase

SurfacePointDrag.finishMembership uses its existing coordinate completion and
physical-up hook. It commits the coordinate inverse first; the hook records the
quiet membership delta and reindexes once. The existing SurfaceEditEffects.finish
then prepares the resulting source once, using its existing Completion release
state, restore/detail and queued refresh policy. The helper rejects missing capture
or callback. It adds no release math or family switch. A normal creation capture
uses Origin::Created and therefore keeps its separate first-movement coordinate
inverse. Quiet Before must preserve the effects event once coordinate completion
has released the point capture; scalar/current/frame retirement is independent of
that source epoch. Nonheld Erase captures the existing effects source, checks its
receipt after old pending callbacks, writes membership and uses prepareCaptured
once. No finish-before-delete plus second preparation is allowed.

The original kind/direction reset predicate is now shared by
PointListInteraction.resetsSelectionBeforeMembership. C1's action and the Qt owner
supply those facts instead of deciding the rule twice. Guide's separate established
post-write selection clear is preserved. PointListMutation storage algorithms remain
unchanged; no family branch or new preparation owner is added.

## Phase complexity and observable costs

Append storage is amortized O(1); erase planning and stable compaction are
O(n+k) for n points and k selected points. Replay validates affected identities
and performs the delta's required insertion/compaction. A structural index rebuild
may occur once at the membership boundary, not during each held update or hover.

C1 begins coordinate capture on first held movement and compares the mesh once
at commit. The native stable inverse remains O(touched points), with no deep Mesh
copy, serialization or unrelated history traversal. Each update retains the
existing selected-point work plus the required local FX/fixed-size transfer
render. Release applies existing detail/RT effects; topology does not justify an
extra canonical pass. Scale unrelated Guide layers/history while holding the
edited points fixed and count actual preparations, copies and index work.

## Independent gates before production

Extend `cycle/src/App/tests/TestWaveshaperPointInteraction.cpp` with a separate
membership tag and separate `CYCLE_WAVESHAPER_MEMBERSHIP_ORIGINAL_DIR` /
`CYCLE_WAVESHAPER_MEMBERSHIP_EVIDENCE_DIR` read/write arguments. Reuse its real
Cello owner, host Red → Time setup, event transport, recorder and owning factual
writer. Preserve the existing four point-drag receipt files and field order
exactly; retain their original and corrected replay archives unchanged. Do not
inject raw seeds, use the native canonical coordinator for C1 setup, force cached
current or fabricate source flags. Freeze source/compiler closure, executable and
first/repeat bytes in a new membership evidence directory.

Use two cohesive cases rather than a broad cross-product: opposite-button create
with two moves/up and separate coordinate/membership/prior-Delay replay; and
selected/held deletion with late-up safety, inverse ordering and delete-all →
first/second-point recovery. Include enabled RT0 and disabled RT1 coverage, plus a
small saved-button-mapping control if the first gate exposes a distinct boundary.
Capture all-six vertex values/order/owners, current/selected/four frames, actual
point paint, FX samples/intercepts, all 2,048 transfer lookups, real detail/graph
callbacks, dirty/latch and actual action names. Empty failures are observations
for a bounded policy decision, never a fixture repair or an invented minimum.

The actual Main RED runs against the completed point-drag frontend. Its existing
input/paint items must be present; failures must be actual absent Create or Erase
membership changes at representative/minimum sizes. Reuse the real point facts,
physical opposite press, two moves, sparse up and Delete/Backspace/menu Erase;
do not make missing new components or private model methods the RED criterion.

Completion requires sealed first/repeat original evidence before production,
strict defined geometry/source/paint and history replay, real empty recovery,
checked load/tool/capture/source retirement and successor safety, bounded operation
counts, unchanged Guide gates after extraction, actual Main normal/minimum proof,
and refactor/style/tidy review. Record explicit exceptions only for independently
observed original defects. Keep this TDD incomplete until its shared ownership and
deletion targets, semantic proofs and visible workflow are finished.
