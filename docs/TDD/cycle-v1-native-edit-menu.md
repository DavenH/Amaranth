# Cycle v1 native Edit menu

Status: PARTIAL. The original Undo/Redo section is implemented and verified.
Focused Erase, Extrude and Settings remain unfinished; the full Edit menu and
frontend are not complete.

## Visible delivery

Restore the real Edit menu between File and Transport, beginning with its working
Undo/Redo section and live original transaction names. Follow with inspector-
focused Erase selected once its narrow command boundary is present. This does
not complete the original menu: 3D Extrude and Settings remain separate work.
Use existing OriginalMenu/Item/Separator and the corrected compact bar geometry.
Do not build another menu painter, command registry or history implementation.

## Actual original authority

`SynthMenuBarModel::getMenuForIndex(EditMenu)` builds seven ordered rows:
Undo, Redo, separator, Erase selected, Extrude selected, separator, Settings... .
Undo/Redo append `" (" + UndoManager description + ")"` whenever available;
unavailable rows contain only Undo/Redo. These are not fixed labels or tooltips.

`KeyboardInputHandler::getCommandInfo` owns the first four command descriptors:

| Action | Stable command ID | Default key | Original eligibility |
| --- | --- | --- | --- |
| Undo | 0x2004 | Command-Z | EditWatcher UndoManager canUndo |
| Redo | 0x2005 | Command-Shift-Z | EditWatcher UndoManager canRedo |
| Erase selected | 0x2006 | Delete, Backspace | currentInteractor has logical selection |
| Extrude selected | 0x2007 | E | currentInteractor is 3D |

The actual first four menu rows are command-manager items. Their mature dispatch
is `KeyboardInputHandler::performCommand`, not the similarly named small integer
EditItem fallback in `SynthMenuBarModel::menuItemSelected`. Undo/Redo delegate to
EditWatcher; Erase delegates to the keyboard's retained currentInteractor;
Extrude calls the actual 3D interactor. `setFocusedInteractor` retains that source
and invalidates command status independently of popup keyboard focus.

Settings... is the ordinary menu item routed to Dialogs::showSettingsDialog.
Its real host is the inline CycleSettingsComponent in Dialogs.cpp: Audio device
selection; Visual editing/input preferences; sample tracking; and Quality.
Displaying a dummy Settings window would not implement this workflow.

## Existing native capability and gaps

- PresetViewModel already exposes canUndo/canRedo and undo/redo. PresetSession's
  replay owns checked inverse execution and each affected editor's preparation.
  Existing Main shortcuts already invoke these owners; do not add another handler.
- SessionHistory already uses JUCE UndoManager. It currently commits unnamed
  Transaction objects and has no description queries. Add metadata to that path,
  not a mirrored undo list, source reconstruction, or changed inverse policy.
- Time, Guide, Envelope and Spectrum 2D have real eraseSelected services, including
  held-edit completion, topology retirement and inverse/source preparation.
- VertexInspector retains the semantic focused weak publisher and checked context,
  but exposes no global erase command. Menu focus cannot replace semantic focus.
  3D surfaces have selection/movement but no native Erase/Extrude topology owner.
- There is no native host for the complete original Settings workflow.

## Smallest shared boundary and deletion targets

Share original Edit title/row order, command labels/descriptions/categories/key
facts, and Undo/Redo name formatting in one small EditMenuPresentation owner.
Keep numeric JUCE command translation at the C1 boundary, as with Transport.
C1 consumes the descriptor; its command dispatch and undo behavior stay unchanged.
Delete migrated literal menu construction and command metadata, not their handlers.
Qt translates the same facts to existing semantic owners and toolkit menu rows.

Supply an immutable description from each existing native history Action at
commit; pass it to the existing UndoManager perform overload and expose that
manager's undo/redo descriptions through Session/ViewModel. The five concrete
native Action families are ParameterEdits, VertexCoordinateEdits, VertexGuideEdits,
GuidePointMembership and MeshPointMembership. No movement-time label generation
or new graph/type switch belongs in the menu projection.

Share names with the existing C1 owners, after actual characterization:
Slider adjustment, Transform Vertices, Guide curve assignment, and the original
point/cube mutation descriptions. PointListMutationAction formats Add/Remove
counts or Pencil Draw. CubeMembershipActions records VertexPreparation followed
by CubePreparation in one transaction; JUCE's named perform sets the current
transaction name, so the final cube description is important. Do not guess its
visible name from a native delta's size or substitute an action index.

The next Erase seam must carry a checked semantic callback from the focused
publisher to its already-existing editor service. Reuse VertexInspector's weak
source/admission boundary; avoid a second focus registry, QQuickItem pointer
history, or panel-kind switch in Main/Session. Resolve current eligibility on
activation and characterize original focus changes while a menu is open. 3D
focus must not silently invoke a 2D deletion on the same mesh. Leave unsupported
Extrude/Settings explicit; disabled rows are not completed functionality.

Expected first production scope: shared Edit metadata, its C1 menu/keyboard
consumers, existing history metadata/action owners, Session/ViewModel queries,
and a thin native EditMenu component/Main composition. Focused Erase is its own
small continuation if it would otherwise obscure this visible delivery.

## Gate and meaningful verification

Before production changes, freeze the original authorities and a bounded actual
C1 fixture. Record all seven rows, IDs, separators, keys, flags and names while
empty, after a real two-update slider gesture, after Undo and after Redo. Exercise
the actual command manager and observe real parameter values and history, rather
than only creating a menu. Characterize a vertex transform, Guide assignment and
point/cube mutation's real final transaction names before sharing their metadata.

For Erase, distinguish logical selection from inspector frames: focus one actual
editor, select another source, and prove the original command's target/eligibility.
Then test native focused-source dispatch through existing 2D erase services,
including source/layer replacement, held gestures and stale popup activation.
Preserve unrelated mesh/history state and never synthesize missing 3D topology.

Native actual-Main tests click Undo/Redo after two held control updates and commit,
compare the real displayed label, model value, one inverse and downstream product,
then Redo. Check disabled states, existing text/modal shortcut handling, Escape
and menu dismissal at normal/minimum sizes and DPR1/2. Menu opening/dismissal must
not prepare DSP, copy meshes, serialize, scan history/deltas or change focus/history.
Names and availability are O(1) manager facts; commit adds only affected metadata.

Rerun existing inverse/editor, application-menu and keyboard regressions. Inspect
production responsibilities, largest files, deleted decision sites, style and
screenshots. Commit the verified visible section and leave the inventory explicit
about remaining Erase/Extrude/Settings boundaries.

## Agreed metadata seam before production

Pass an optional `const std::string& description = {}` at the existing
SessionHistory::commit boundary; the existing UndoManager::perform(transaction,
name) owns it. Keep Action/Gesture interfaces, storage, tokens, replay and dirty
semantics unchanged. Add two manager-backed string queries and literal
Session/ViewModel conversions, using existing editStateChanged notification.
No second history list, stored label in each inverse, scan or new revision is needed.

A small library UndoHistoryPresentation owns the exact original fixed action
names, PointListMutation kind/count formatting and line-change captions. The
five native commit owners supply the corresponding facts once. C1 action
constructors consume the same functions and delete their local name formatting.
Keep generic library naming below Cycle menu descriptors; no Cycle-owned types
or services enter the library. The original CubePreparation's removal fact and
UpdateCubeVectorAction's before/after count fact remain explicit inputs. Preserve
actual final transaction naming, including a hidden fitted replacement's last
named cube action overwriting the requested Pencil Draw name. Characterize
before choosing its expected caption; do not infer a new name from UI intent.

Expected cost: no change at pointer-down or movement. Commit adds O(label length
plus decimal count digits), using existing affected/count facts; no topology or
history scan. Queries use the existing manager's O(1) current entry plus string
copy. Menu enable/label changes use cached facts; ordinary move/publication events
that leave these facts unchanged must not rebuild static row metadata.

First-production ownership is bounded to shared names, five existing history
commit owners, neutral history facts and small menu projections. Existing Session
is oversized but receives only two literal delegates; no name/format, gesture,
focus, codec or replay policy moves into it. Reuse its current history publication
and PresetViewModel notification instead of adding another observer framework.
Actual Main RED is established before production: the two normal/minimum rows
fail only on missing editMenu (`build/edit-menu-view-red-missing-menu.log`,
2 lifecycle checks pass, 2 workflows fail, no skips). An initial command selected
a nonexistent test function and is retained as a rejected invocation only.
The original gate source receipt freezes 117 files /954,756 bytes at9512a3ec,
including real fixture/support/producer dependencies and the actual JUCE manager.
Before production, first passes3cases/889assertions and repeat3/898; all three
JSON files /42,345bytes repeat exactly. Frozen binary SHA256:
b2c86b4117a3de07bb6919a522f0838ef28878d68bca7bc1138f225393ec7406,
retained in build/qt-edit-menu-integrated/c1-executable/Cycle_tests. The actual
registered commands produce Slider adjustment, Transform Vertices, Guide curve
assignment, Add/Remove1vertex and Line addition/deletion, including real Undo/Redo
model/history effects. Menu IDs, flags, keys and retained semantic focus are
captured. Production may now proceed against these immutable receipts; no native
Edit implementation or passing integration is claimed yet.


The original fixture supplies a live Texture object only where the Guide panel's
headless renderer has no grip object. The exercised Interactor path sets its
position but reads no image/dimensions; menu/history/model receipts contain no
painting, grip-hit or handle claim. Preserve the sealed fixture; any later visual
reuse must initialize the original CPU grip asset through the normal resource path.

Root fact/composition review: Session grows 1,441→1,443 cpp/264 header lines with
only two history string delegates; ViewModel grows197→205 cpp/108 header lines
with two UTF-8 toolkit conversions and existing notification bindings. Main grows
750→756 via one EditMenu composition and model property. No gesture, replay,
format, owner eligibility or focus policy is added to these large orchestrators.

Refactor pass complete: Interactor2D's requested UndoableMeshProcess caption now
consumes the shared pencilDraw constant. The process and final named cube-action
overwrite are unchanged; its translation unit was rebuilt. No second literal
owner or added history policy remains.


Focused-Erase source qualification for the next slice: normal production callers
of KeyboardInputHandler::setFocusedInteractor were not found; the handler defaults
to WaveformInter3D, while ordinary Interactor down notifies VertexPropertiesPanel.
The sealed gate deliberately sets keyboard focus through the public API, so it
proves that routed contract, not automatic normal pointer focus. Record the source
gap in ui-bugs.md and characterize real pointer-down→global Erase separately before
a C1 wiring correction. Native Inspector already owns semantic source focus; do
not introduce a second registry or silently route 3D selection through a 2D alias.


## Verified Undo/Redo section

Evidence: `build/qt-edit-menu-integrated/manifest.json`. Ubuntu Standalone Debug,
GCC11/Qt6.5.3, explicit parallel6. All four requested targets build. The original
fixture passes3/898 after extraction against all three immutable JSON files;
42,345bytes remain exact, including names, rows, keys, flags and model/history
results. Native semantic coverage passes84/74,780 assertions and related menu/
Open/browser/Transport coverage15/1,021. Names are asserted within existing real
edit/undo/redo/clear sequences; no new fake Action or parallel label registry.

Actual Main passes8 QtTest checks at each DPR1/2 (six normal/minimum workflows
plus lifecycle). Real Delay gestures change model and knob paint, one Undo restores
both, Redo restores the committed result, and the menu shows the original live
name. Empty state, quiet menus, filename-local Undo/Redo and modal isolation pass.
Captures at880×540 and1920×1016 are reviewed. The five menu titles fit the compact
bar. Existing File New/Revert12, Save7, browser9, application menus5 at eachDPR,
and load3 GUI checks pass. Default Transport passes4 with its one explicit audio
opt-in skip; the prior audible timing observation remains open, not retested or
claimed resolved. All11 no-legacy checks pass. Actual app capture starts audio,
produces1920×1016 and exits0 without QML/assertion errors.

Final refactor/style evidence: fixed and formatted names have one shared owner;
C1 constructors and requested Pencil caption delegate there. JUCE remains sole
history name storage; null/no-op commits and replay/lifetime policy are unchanged.
Five applicable clang-tidy runs exit0: no new diagnostics, ten exact preexisting
sites documented in tidy JSON. Diff whitespace and modified hot-loop check pass;
no new scalar math or array transforms. Architecture audit retains22 preexisting
CycleV2 triggers/560files, with no V2 production changes in this slice.

Sizes/responsibilities: shared names23cpp/19h; shared Edit metadata54/36;
SessionHistory224/85; EditMenuModel91/48. The menu projection owns only stable row
translation, cached text/eligibility facts and weak replay routing. History keeps
its original manager/gesture/lifetime responsibility and receives one name at
commit. Original Keyboard554→573 and Menu443→448 replace literal metadata/format
bodies; their actual command dispatch stays unchanged. Membership418→432 supplies
only existing typed delta facts, before moving its owner. Larger existing Session
and Guide services gain literal facts/commit arguments, not new orchestration.

## Next focused Erase seam

Use an optional quiet available/perform capability on the existing focused
VertexScalarSourceSlot publisher. Time/Guide/Envelope/Spectrum2D supply their
mature eraseSelected entry; 3D leaves it absent. Inspector retains its exact weak
slot, original context admission, layer target/load identity, lifetime/history
operation and semantic serial. Menu eligibility reads facts without finishing,
preparing or copying anything. Activation finishes inspector scalar/Guide input,
rechecks those same receipts, then copies/delegates the existing source callback.
Never route by Mesh identity alone or use a global panel-kind switch.

Normal own completion replaces Slot.current in the same epoch; it does not revoke
original context admission. Do not compare context pointers or adopt a replacement
context. Retirement/load/refocus must reject. VertexInspector::finishInput needs
its existing semantic serial checked BETWEEN scalar and Guide completion as well
as before the command: a scalar callback must not finish successor Guide input.
After successful deletion the old context intentionally retires; returning safely
must use lifetime/operation, not require post-command context admission.

Before production, characterize the original ordinary pointer-to-global command
wiring separately from the sealed explicit-focus gate. Preserve that gate and
record its source gap; existing native semantic focus remains the native owner.
Add real source-switch/3D-alias, held inspector gesture, reentrant successor,
complete deletion/inverse/preparation and actual-Main menu workflows at bothsizes.
The selected editor owns all topology, quiet finish and source effects. This next
slice must not become another generic focus or command framework.
