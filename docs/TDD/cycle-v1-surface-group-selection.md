# Original 3D marquee and selection handles

Status: bounded marquee/five-handle slice verified for Waveform3D (Time/Red)
and Magnitude/Phase Spectrum3D. Point dragging is committed in 2d1f257b. Preserve the Guide/Time/Envelope
implementations and source-effect qualifications; do not restart those panels.

## Authority and boundaries

C1 Interactor3D overrides neither doBoxSelect nor doDragCorner. Interactor owns
selector action priority, down frame/focus/trailing-hit order, cumulative marquee,
corner start/pivot capture and physical completion. PointListInteraction owns
button/modifier dispatch. MeshSelectionGeometry/Mesh2DSelection own closest
corners, alias/frame ordering and pivots. SelectionTransform owns marquee merge,
handle affine geometry and pixel corner transforms. MeshSelectionTransform owns
limits, ordered writes and collision rollback. Reuse these unchanged.

The existing native SelectionGesture and SelectionOverlayItem already supply
marquee/handle lifecycle and GPU presentation. SurfaceSelectionFrames owns a
long-lived SelectionGesture. SurfacePointSelection will own one stable
VertexCoordinateEdits shared by its point and group gestures, replacing their
two independent inverse owners. Keep that owner alive across gestures/axes:
destroying it clears shared session history. Toolkit
input translates events and capture; source/domain collaborators own policy.
No hidden JUCE panel, copied marquee algorithm or second affine implementation.

One missing shared query is C1's 3D pair-box loop. Extract it into
MeshSurfaceSelection::interceptsInBox and adopt it in C1 before Qt uses it:
project BOTH pair coordinates, preserve pair/cube order and duplicate hits,
restore wrapped Y+1 for closestCorner, and use the existing adjusted interaction
morph and checked cube admission. The 2D intercept query is not equivalent.
Remove the C1 loop after extraction rather than retain two implementations.

SelectionGesture::HandleCapture currently owns a copied frame vector. A surface
handle needs the actual selectedFrame vector so lastValid changes remain visible
to its original owner. Add an explicit optional borrowed-frame contract, keeping
existing callers' ownership/defaults unchanged. Borrowed frames retire before
storage/frame replacement. Do not copy back reconstructed frames after a move.
Seal movement before physical completion replaces selected frames or calls
foreign focus observers. Retain the old box until the source has performed its
selected-frame/focus/bounds phase, then commit through the quiet gesture core.

## Literal original phases

Down prepares current and logical selected frames, captures cornersStart and
pivots, emits selectionChanged before choosing the action, then focuses and
locates at the trailing pointer. Left handle priority precedes Command. Marquee
uses Shift with the non-selection button (normally Shift-right); Command removes.
Do not turn unsupported Reshape/create/topology actions into a point or group drag.

Marquee movement scans prepared pairs, merges cumulatively and refreshes bounds.
It does not refresh frames/pivots/inspector or prepare DSP during movement. Shrink
retains previously added selection; Command removes the current hit set. Nonempty
up rebuilds selected frames only, focuses while old corners remain visible, then
refreshes bounds. Selection-only work creates no inverse or dirty edit.

Handle movement transforms retained selectedFrame with the captured pivot and
origin, clamps through the original source limits, and performs one existing
collider validation. C1 does not seed a new collider here: characterize both
fresh and real point/scalar-warmed collider state. Do not import point dragging's
0.001 opposing-pole constraint, iterative refinement, grid snap or phase
normalization. Preserve its current collider and lastValid rollback semantics.
Wave Y is [0,1.9999]; spectral Y is the real frequency-margin range; primary X
is [0,1]. Preserve the original pivot wrapping quirk without a visual correction.

Four edges transform cornersStart while finalSelection bounds stay cached; Move
recomputes bounds. No unconditional handle selectionChanged is added. Up performs
the original selected-frame/focus/bounds phase, commits, invokes unconditional
3D audio enablement, then restore/global effects. A recorded transform has its
own source-update intent. Net inverse fields and cumulative preparation intent
remain distinct, including zero/clamped/net-zero updates.

## Source effects and completion

Reuse MeshInteractionRefresh, AsyncUIUpdateIntent, captured source facts,
canonical coordinator and publication routes from the point slice. Factor the
surface source-effect lifecycle into one collaborator used by point and group
callers before adding another copy of reduction/release/history decisions.
SurfaceEditEffects owns checked event receipts, captured source facts and the
pending reduction/restore/refresh lifecycle. Begin each event before the quiet
mutation/commit, retaining the history operation through physical/source hooks.
Queued work is admitted by the captured source epoch, independently of a released
input token. Point/group callers share the effects owner and supply no kind flag.
High-level SurfaceAuthoring remains routing/composition. Domain-specific facts
stay with Time/Spectrum facades; no new family/kind switchboard is permitted.

Preserve source epoch admission through own prepared gaps, stable affected-field
inverses, physical versus quiet completion and checked durable replay on hidden
layers. Quiet pre-detach hooks must not prepare or publish. New source/input
cannot inherit an old release. Owning paint survives projection teardown.
Native History's established live guards and synchronous replay publication
remain explicit reference qualifications. Cold C1 raw Scratch context can retain
the preceding axis by one ULP: use the already proven separate settled-source
reference for equivalent spectral raw inputs, without forcing numeric values.

## Phase complexity

Hover/down keep original pair/corner lookup plus required logical/owner frame
work; no canonical DSP or full mesh snapshot. First C1 transform movement copies
all vertices/owners for old undo; native instead captures the smallest affected
coordinate inverse. Marquee moves cost O(pairs + hit corner queries); handle
moves cost O(ordered selected frames + existing collider validation), independent
of unrelated resources/meshes. No mesh clone, serialization, canonical samples
or durable resource preparation belongs in a held update beyond the explicitly
required original local render/canonical requests. Count each category while
scaling unrelated domain data; timing alone is insufficient.

## Independent gate, then implementation

Archive current C1 authorities/fixture/executable provenance before production
changes. Reuse OriginalSurfaceFixture and the literal shared interaction writer,
with new group-only trace names/directories and additional owning fields for
marquee, action/handle, cornersStart and any missing collider facts. The prior
249 point, 214 click and 108 overlay traces must remain unchanged.

Bound the reference matrix to distinct behaviors: expand→shrink→Command-remove
under both button settings; all five handles with two updates, physical up,
undo/redo and prior Delay; Time/Red Waveform plus Magnitude/Phase; Command-centred
pivots, linked aliases, fresh/warmed collision, zero-first and clamped/net-zero
routes. Use real restored geometry and actual accepted pointer recipes. Preserve
all four ordered frame lists, origins/lastValid, logical/current IDs, pivots,
box/corners, callback order, inspector, raw products, actual stage work, copy
counts and history. Seal exact first/repeat evidence before extracting behavior.

Then implement the shared query/retained-frame boundary with C1 adoption and
repeat the original gate. Connect actual Qt input through the existing overlay;
prove complete held sequences and downstream effects, quiet reentry/retirement,
stale release, source replacement and operation counts. Actual Main must cover
fresh frames, normal/minimum layout and DPR1/2 with production-size screenshots.
Run affected point/click/inspector/Time/Envelope regressions and original GL
primitive checks, refactor/style/audit the production diff, and commit the
coherent visible slice. Continue with remaining original UI after that commit.

## Verification checkpoint

Original cold first/repeat: 301 files /39,517,564 bytes, all exact. First passes
2 /93,362; repeat plus prior point/click/overlay gates passes 13 /292,908. A
separate settled-source first/repeat also matches all 301 files exactly; every
cold/settled mesh, frame, callback, inspector, pair, point-paint, audio and history
fact is identical. Final adopted cold gates pass 13 /292,306 (no output-file
writes). Receipts and hashes: build/qt-surface-group-integrated/manifest.json.

Native group/point/inspector and affected Guide/Time/Envelope interaction checks
pass together: 63 /11,693,176, zero skips. Completion callbacks observe freshly
prepared selected frames with the previous corners, before inverse/audio work.
Quiet capture/tool/load/layer retirement preserves the affected-field inverse
and fences old releases; old-layer replay does not select the displayed layer.
Seven deterministic work categories stay unchanged as unrelated Guide meshes
grow, with no deep mesh/owner/JSON/XML copies during held updates.

The capture callback regression fails both marquee and point successors without
post-flush receipt checks, then passes 1 /246 with them. Source epoch validity
admits accepted pending refresh; a separate token/serial receipt check admits
new numeric capture. Durable inverse commit precedes current-view eligibility;
only subsequent physical/source hooks require the current source. Toolkit
publication finishes invalid input before taking its new owning product and
checks its QPointer after the callback-producing finish.

Actual Main group workflows pass 14 at DPR1 and DPR2: all five handles, all four
source/axis contexts at normal/minimum layouts, two held events, completion,
exact undo/redo, cumulative marquee shrink/removal and nonempty release. The
initial minimum-size failures were fixture readiness: production intentionally
retains usable paint while a 200ms resize timer is pending. The test now awaits
native content/layout acknowledgment, the actual timer/canonical completion
and a fresh frame before its baseline. No production scheduling policy changed.
Pixel assertions convert logical item coordinates to the grabbed image's actual
pixel dimensions. Original GL primitives pass 4 /61,120 at each DPR. Existing surface workflows
pass 19 at each DPR, zero skips; the actual app captures at 1920×1016, starts
audio and exits normally. These are bounded slice proofs, not whole-frontend
completion. The final explicit owner-retirement check passes 6 cases /1,337,916
assertions; the rebuilt app starts audio, captures and exits with code 0.

Two explicit reference qualifications remain. C1's empty-selection pivot mean
is NaN, represented by JSON null; the native assertion requires NaN. The real
scalar collider warmup restores every coordinate, but the existing native scalar
editor marks accepted writes as untracked dirty state, including a net-zero
stroke. That one fixture carries its actual untracked-scalar baseline through
later comparisons. All coordinates, frames, paint, inverse fields and Undo/Redo
availability stay exact. No scalar undo/dirty policy is invented here. Spectral
raw/paint use the previously proven settled-source inputs; native held-history
availability and synchronous replay/stale-inspector qualifications remain the
same as the point slice.

## Refactor, ownership and style review

SurfacePointSelection (502→620 lines) coordinates receipts, the four retained
frame lists, inspector identity and source facades. SurfaceSelectionFrames
(119→182) owns those frames and its stable SelectionGesture; shared
Mesh2DSelection owns expansion/pivots and MeshSelectionTransform owns affine,
limits and one existing collider validation. The borrowed frame pointer is
released before selected-frame replacement, including quiet parent destruction.
Two old inverse owners become one parent-owned VertexCoordinateEdits, stable across axes and gestures.

SurfacePointDrag shrinks 316→116 lines by removing its source policy. The new
236-line SurfaceEditEffects cohesively owns event/source lifetime, deferred
refresh/detail intent and replay routing for both point and group. Its stable
collaborators are MeshInteractionRefresh, AsyncUIUpdateIntent, SessionHistory
and the real Time/Spectrum facades. It owns no frames, numeric transforms or
point/group kind switch. SelectionGesture remains source-neutral; existing
Guide/Time/Envelope callers retain their owned-frame and completion defaults.

C1 Interactor remains a historical 1,711-line input owner, six lines smaller:
its 3D pair-box algorithm is deleted and delegated to MeshSurfaceSelection.
That shared core owns projected pair admission, wrapped-Y restoration and
closest-corner ordering. No copied query or affine algorithm remains in Qt.
SurfaceOverlayModel remains toolkit routing/owning publication (404 lines),
with no domain math. The old ~300-line point reference reader moves into one
shared test reader rather than being copied into the group suite.

The largest new production implementation is the cohesive effects owner; all
new headers stay below 300 lines. No V2 production changes are included; its
architecture audit reports the existing 22 size triggers. Modified visualization
loops introduce no scalar std math. Clang-tidy's static/preflight and parameter
naming findings are corrected. Final whitespace checks and evidence are retained
alongside the manifest.

## Remaining original work

This is the bounded marquee/five-handle slice. Right-click clear and connected
selection still need their literal Idle/connected completion phases; do not
route them through generic click-up. Connected selection needs extraction of
C1's two existing primary-pole traversal routines before a Qt caller. Topology,
Envelope3D, Spectrum2D editing, effect editors, remaining menus/settings, morph
performance and the text audit remain open. Continue after the verified commit.
