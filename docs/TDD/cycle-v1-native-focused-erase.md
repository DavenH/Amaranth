# Cycle v1 native focused Erase menu

Status: implemented and verified focused Erase slice. Continue the partial
[Edit menu](cycle-v1-native-edit-menu.md), not a new command framework.

## Visible behavior

Add the original Erase selected row after Undo/Redo and its separator. It uses
Time, Guide, Envelope and Spectrum2D's existing real deletion/inverse/preparation
services. Preserve Delete/Backspace hints and existing scoped canvas key owners.
A 3D source with the same Mesh must not borrow a 2D erase capability; 3D topology,
Extrude and Settings remain unfinished. No placeholder commands count as progress.

## Original authority and explicit qualification

KeyboardInputHandler command0x2006 queries retained currentInteractor plus logical
selection and dispatches that interactor's eraseSelected. Actual topology and
source effects already have mature shared/native owners. The sealed Edit fixture
proves explicitly assigned keyboard focus; source review found ordinary pointer
focus reaching VertexPropertiesPanel but no production caller of the keyboard
setter. Do not claim that test proves normal focus wiring or silently copy an
unwired default 3D target into Qt.

Before production, TestFocusedEraseMenus exercises actual ordinary Time/Guide
pointer input followed by the registered menu command, without a setter; assigned
focus controls remain separate. It also characterizes a real held scalar drag and
release around Erase. Freeze source and literal first/repeat receipts. The frozen runtime confirms the ordinary C1 wiring defect: after Guide down,
inspectorSource is GuideCurvePanel while keyboardSource remains WaveformInter3D;
Erase removes the retained Time cube (48→40 vertices,6→5 cubes), leaving the six
Guide vertices and selected Guide point unchanged. Correct this by forwarding
VertexPropertiesPanel's existing focusGained interactor to the existing keyboard
setter. Preserve command, eligibility predicates and deletion algorithms. The
setter's isMeshInteractor flag is currently only stored, not consumed; this is an
existing vertex-interactor boundary, not a new source-kind policy. Native Inspector already owns actual semantic source focus.

## One existing focused publisher and an opaque receipt

Use an optional available/perform capability on VertexScalarSourceSlot, installed
once by the existing publisher owner. Do not put callbacks into immutable scalar,
geometry or rendering products. The four 2D owners provide their mature method;
3D leaves it absent. Availability reuses each owner's exact quiet admission and
logical-selection predicate. No history-idle, scalar-applicability, nonempty-frame
or new active-layer policy is added. Envelope keeps its typed topology admission.

VertexInspector captures a private receipt: weak inspector lifetime,
existing semantic serial, exact weak focused Slot and original owning context
with its layer target/load identity and admission pin. Capture at popup opening;
EditMenuModel keeps one optional opening receipt and activates that receipt,
not whichever source happens to be focused on release. Expose only a small captured command value with quiet available/perform
closures, in a neutral std::functional header. Session/ViewModel forward it;
concrete Inspector/editor headers do not leak into the large Session interface.
No public epoch getter, request registry, document revision or second focus owner
is needed. Let Qt own
physical menu close/key/mouse cancellation; add press machinery only for a proved
remaining toolkit gap. Existing menu scopes retain the originating model.

Do not retain history.operation across popup lifetime: it holds a publication
Scope. Create that operation only during command activation. Quiet receipt capture
and eligibility share existing products, copy no arrays, prepare no DSP and do not
finish gestures. Source/layer/refocus/retirement changes must invalidate the held
receipt before any write.

## Finish only owned inspector input, then delegate

Activation retains lifetime/history operation, serial and the original context,
finishes scalar and Guide inspector input, checks the same target again, then
copies/invokes its source callback. VertexInspector::finishInput must check the
existing semantic serial BETWEEN editor calls. Also use existing Product gesture
and menu tokens to prevent a scalar completion callback from finishing successor
Guide/scalar input on the same source. No new generation getter is required.

Normal scalar/gain completion republishes Slot.current in the same epoch.
Validate originalContext.admitted; do not compare context pointers or rebase onto
another context. Topology, binding/load retirement, unavailable sources and source
destruction revoke admission. After successful deletion the old context retires
intentionally: safe return uses retained lifetime/operation, not post-command
context admission. The selected editor owns all point/group/Pencil quiet finish,
storage detachment, inverse and source preparation; Inspector must not copy them.

Once-installed callbacks must be revoked before owner member teardown. Reuse
publisher.retireQuiet at the beginning of Time/Guide teardown if necessary;
Envelope/Spectrum use their existing weak lifetime/close sequencing. Do not add a
second lifetime registry or leak callable raw-this callbacks through a public API.

## Cost and verification

Query/capture is O(1) existing facts/reference ownership, with no mesh/sample copy,
serialization, preparation or selection scan. Activation adds bounded identity
checks and existing owned-input completion; actual removal/replay retains each
mature editor's cost in changed objects and required local render products.
Count operations while scaling unrelated source/mesh data, not just elapsed time.

Test all four real 2D roles: selection→menu Erase→one inverse→Undo/Redo, compared
with the existing local Delete outcome. Cover exact 3D same-Mesh focus rejection,
popup-open source/layer/load replacement, logical selection versus frames,
scalar/Guide held input, reentrant same/different-source successor, destruction
and no-op refusal. A late release must not erase an eligible successor target.
Check existing notifications publish menu availability without new observers.
Actual Main normal/minimum DPR1/2 verifies visible control, quiet menus and
filename/modal isolation; use existing real UI setup and read-only fixture facts.

Deletion targets: no global source/NodeKind switch in Main/Session; no duplicate
erase/topology state machine; no copied admission predicate; no callback field in
immutable products; no new focus/epoch registry or unqualified latest-target
activation. Review diff, sizes, hot loops and lifecycle before tests/commit, then
continue the remaining original frontend workflows.


## Current checkpoint

Original revised fixture335lines and149source dependencies/1,124,320bytes are
frozen at94a3f0cf. The first valid run passes3cases/180assertions; repeat3/195,
all5JSONfiles/204,645bytes exact. Frozen binary SHA256:
d0e3d82f0ea7cc1c69123c1763b8a87d3f50b3a15dfd5e5c787fa58553c81012.
Retain this original source/binary and receipts unchanged in the evidence package.
Ordinary buggy routes are observations, not desired regressions. The current C1
ordinary-route tests will instead assert correct clicked-source behavior with
explicit v2 receipts; the three API/held control v1 payloads remain compared
exactly. Do not claim all five legacy receipts survive the deliberate focus fix.

Actual Main RED is established for all four editors×normal/minimum: eight sole
failures on missing eraseSelectedAction, two lifecycle checks pass, no skips;
`build/focused-erase-view-red-final.log`. Guide setup uses actual toolbar/tab and
two mapped interior clicks (second Shift). Its earlier reader was cached box
paint, which deliberately omits inactive-box single selections; no production
selection was changed to satisfy that reader. Rejected fixtures are retained.
The four existing 2D publishers expose their retained eraser through the neutral
capability. Inspector captures the checked opening receipt and the Edit projection
holds it. Integrated behavior, original controls and actual GUI now pass below.

Notification projection reuses the existing Session Listener::vertexInspectorChanged
channel, which ViewModel did not previously project. Ordinary focus also emits
EditStateChanged, but the independent channel must remain precise for availability;
no additional observer or source-specific Qt subscriptions are required.


The rejected first original run wrote no JSON and failed all three cases at its Time
selection precondition: a zero-move creation/up cleared the selected set. The
rejected fixture, source receipt, logs and binary are preserved separately. The
revised recipe performs the established two real held moves before release;
it neither forces selection nor changes any Erase expectation. The later valid source gate above establishes actual normal focus/held-input
behavior and repeats it; this failed setup is not counted as evidence.


Implementation uses a small EraseSelectedCommand value with two std::function
callbacks in a neutral header. Inspector alone captures/validates the private
receipt; direct availability queries and held-command polls do not allocate.
The Edit model holds only one opening command. Session/ViewModel forward it,
projecting the existing inspector notification, and Main adds no source dispatch.
Current source erasers factor their exact O(1) admission/selection predicate for
query and command; no extra eligibility rule belongs in the menu or Inspector.

## Production responsibility review

TimePointEditor1191→1200cpp remains the existing cohesive Time input owner with
selection, pointer/reshape/pencil completion and topology collaborators; this
slice adds only the factored quiet predicate, once-installed capability and early
quiet revocation. No further input behavior or algorithm is added to this file.
GuidePointEditor961→970cpp has the same narrow growth and unchanged mature owners.
SpectrumPointSelection936→945cpp reuses its existing lifetime and topology service.
EnvelopePointSelection147→153cpp installs the capability with its existing Turn
alive guard; close precedes input and source teardown. Typed admission stays in
EnvelopeTopology166→181cpp, factored without running beginTopology during polling.
The two Source classes and SelectionState only forward the installation.

PresetSession1443→1445cpp/264→267h adds two literal delegations; it owns no eligibility,
focus registry or command algorithm. VertexInspector155→224cpp owns the one private
receipt and bounded validation around its existing input editors. Source Slot
checks exact admission ownership, not merely storage equality. Qt ViewModel
projects the existing inspector notification; EditMenuModel91→126cpp keeps one
opening command and shared ordered metadata. Existing role gesture/menu tokens
fence reentrant successor input without a new public stamp or state machine.

The review found no copied topology/DSP/interaction algorithm, immutable-product
callback, source-kind switch or second policy owner. Query/capture adds no loops;
the modified visualization/input code adds no scalar math in hot loops. The V2
audit reports22 preexisting size triggers in560files; this slice touches no V2
production. Four relevant clang-tidy translation units report no diagnostics;
whitespace and modified hot-loop checks pass.

## Integrated verification

Ubuntu Standalone Debug, GCC11, Qt6.5.3, explicit parallel6. App/view/model/C1
targets build. The first model compile rejected one compound Catch assertion;
three ordered assertions corrected that fixture, without production changes.

Native focused7cases/535assertions pass with no skips. Inspector/history/editor
regressions pass74cases/44,380assertions, with8 explicitly missing-reference skips;
the sealed Envelope/Spectrum membership run then covers10cases/2,125,674assertions
with zero skips. It preserves exact original numeric/topology products. The C1
post-fix run passes3/206; combined repeat/prior-Edit6/1,104. Three original control
files/130,590bytes remain exact. All five post-fix files/245,105bytes repeat exactly;
only the two ordinary v2 receipts intentionally supersede the buggy routing. The
prior three Edit receipts/42,345bytes remain exact.

Actual Main passes16checks each DPR1/2, including all four editors at normal and
minimum sizes, local Delete parity/one inverse/replay, filename/modal isolation,
3D same-Mesh rejection and stale held release after replacement. Initial GUI14/2
failed only the 3D fixture's8pixel interior margin: real surface endpoints were
at x3/496 in499pixels. The existing in-bounds endpoint recipe fixes setup while
retaining the real physical click and negative capability assertion. Preserve
that failed fixture/log and diagnostic coordinates; no production change followed.

GUI regressions pass Edit8, File12, Save7, application menus5 each DPR1/2, vertex
scalars6 and Guide5. Surface18/1 initially
exposed its old fixed-delay resize gap; native acknowledgment/width settlement
retains all assertions and all19 then pass. No production preparation changed.
All11 no-legacy checks pass. Actual app starts audio, captures1920x1016 and exits0;
full application, minimum Guide menu and DPR1/2 popup crops are visually reviewed.

Detailed logs, exact counts, source hashes and rejected setup evidence are in
build/qt-focused-erase-integrated/manifest.json. Erase adds no global Delete
shortcut, copied topology, second focus registry or new render/DSP work. Extrude,
Settings and the remaining frontend criteria remain open; next is the original
supported Audio menu, not another Erase framework.
