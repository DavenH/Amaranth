# Cycle v1 native File New and Revert

Status: IMPLEMENTED AND VERIFIED for supported File New/Revert/Exit workflows.
The frontend and wider original menus remain incomplete; broader incidental
regression qualifications below are retained explicitly.

## Visible scope

Add the original File New and Revert to saved workflows around the existing
Open/Save/Save As owners. Restore the supported File row order and New key hint.
This is one file-lifecycle slice, not an application command framework or another
preset codec/load/audio project. Transport, Save, browser navigation, waterfall,
Modulation and the popup geometry/background correction are already implemented.

## Authorities and source facts

- `SynthMenuBarModel.cpp::getMenuForIndex(FileMenu)` owns New, Open, separator,
  Save, Save as..., separator, Revert to saved, then the sample and Exit rows.
  Revert is an ordinary enabled row; its handler does nothing when clean or when
  no current path exists. Do not silently reinterpret it as Save/Discard.
- `KeyboardInputHandler::getCommandInfo(CommandNewFile)` owns New's description,
  File category and Command-N binding; its dispatch reaches the original menu.
- `Dialogs::promptForSaveApplicably(LoadEmptyPreset)` asks Save/Don't Save/Cancel
  when dirty. Save continues only after successful Save/Save As; Cancel or failed
  saving cancels the pending action. `performPostModalAction` opens factory Empty.
- `FileManager::findFactoryPresetFile` searches the configured preset directories
  in order for `name + "." + DocumentExt`; `openFactoryPreset` reports a missing
  file instead of substituting another preset or constructing a blank mesh.
- `FileManager::revertCurrentPreset` requires dirty state and a nonempty current
  path, then asks "Revert Current Preset" / "Please confirm you'd like to revert"
  with Cancel/Revert. Its callback reloads the current preset.
- `CyclePresetFileCommands` already owns file-context checks, current path,
  factory-Empty Save As policy, and the one checked Document writer.
- `PresetOpenController` already freezes a requested target, prevents overlapping
  requests, owns Save/Discard/Cancel continuation and guards synchronous deletion.
  `PresetSession::open` reads detached input, admits it, then applies the accepted
  document; its load callbacks own history, source and audio retirement/resume.

The original configured-directory gate confirms a Linux factory-case defect:
New asks for `Empty`, exact lookup returns no file, but repository `empty.cyc`
exists. The actual command reaches `FileManager.cpp:178`'s assertion and preserves
the old document identity. Shared lookup now retains the original exact pass over
all directories, then permits the reserved `Empty` → `empty` fallback only when
no exact match exists. This preserves working user overrides and keeps O(dirs)
work; it does not introduce a directory scan or general case-insensitive lookup.

Original positive New workflows explicitly install the real bundled bytes as
private configured `Empty.cyc` before invoking the real command. The fixture also
registers the existing CycleEffectsDocument savable omitted by the general test
harness (the actual application already registers it). Neither is an asset or
production-state workaround. These qualifications are part of the gate receipt.

## Ownership and supported routes

Move the existing factory locator into the existing shared file-command service;
keep directory order, extension and missing-file policy in one owner. C1 delegates
its old locator to that service. Native New requests the semantic factory Empty
target from that owner, then enters the existing guarded replacement pipeline.
QML translates activation and displays a prompt; it does not choose files.

Extend the existing native controller with semantic New/Revert admission rather
than creating a second pending-load controller. Revert captures the accepted
current file and uses a dedicated Cancel/Revert prompt. New uses the existing
unsaved-change prompt and Save As continuation. Successful New retains the real
factory document/path semantics; existing `canSaveOverCurrent()` sends Empty to
Save As. Do not invent a separate anonymous document or reset its audio by hand.

Keep `PresetSession::open` as the sole native read/admit/apply path. Cancelling,
missing factory files, corrupt presets, unsupported sample content and refused
audio replacement preserve the live document, history, dirty state and audio.
Original `FileManager::revertCallback` resets history before trying the read;
do not copy that failure-path ordering into the already-transactional native
pipeline. Accepted loading remains the history-clearing boundary.

## Frozen prompt identity and continuation

Capture `Document::FileContext` when accepting New/Revert, not merely a filename.
Revert always reloads that captured file; another document loaded at the same path
still retires the old prompt. Reject stale confirmation before any file read or
history mutation. A pending request cannot be replaced by another menu command.
Cancel/dismissal retires its receipt, and held callbacks cannot dismiss or execute
a successor request. Use the existing request generation and QPointer guards.

Save is an explicit part of New's owning request. `Document::commitSave` increments
FileContext identity on both Save and Save As, so blindly retaining the old context
would reject a valid continuation. Carry the existing save operation's checked
source/result context into the same request before rebasing its receipt. A bare
success boolean must not authorize whichever document happens to be current.
Failed/cancelled Save As ends the request; external load/save does not retarget it.
Reuse existing save forms and completion ownership rather than adding another
writer, metadata form or document revision scheme.

## Deletion targets and bounded files

1. Replace `FileManager::findFactoryPresetFile`'s locator body with delegation;
   remove any native factory-directory/name lookup copies.
2. Add the semantic requests and checked prompt facts to `PresetOpenController`;
   retain its one frozen-request lifecycle and existing Open/Close behavior.
3. Reuse `CyclePresetFileCommands`, Document FileContext and the existing save
   completion boundary; add only the narrow query/context translation required.
4. Compose the supported File menu in Main or a thin FileMenu component using
   OriginalMenu/Item/Separator. Delete the current reversed Save-first ordering
   and local command-label/key copies when shared metadata is extracted.
5. Keep sample import/multisample/unload unavailable. Do not count disabled rows
   as progress, add a sample substitute, or bundle Edit/Settings/Help work.

Expected production scope is shared file commands/FileManager, the existing
controller and its composition/save-completion boundary, plus File menu metadata
if needed by both toolkits. No new command registry, shadow producer, JUCE dialog
host, topology operation or generic menu switchboard is required.

## Verification and acceptance

Before production changes, freeze actual C1 File rows, New command metadata,
configured factory resolution and real New/Revert confirmation outcomes. Repeat
literal non-clock facts; record any observed case failure separately. Exercise
the actual shared services, not a test-side copy of their policy.

Extend `TestCyclePresetFileCommands` for ordered factory resolution/missing files
and `TestPresetOpenController` for clean New; dirty Cancel/Discard/Save/Save As;
Revert Cancel/accept/clean no-op; failed read/audio admission; stale same-path
document replacement; owned-save receipt rollover; successor/destruction reentry.
Observe real document identity, mesh values, history and audio ownership.

Use actual Main menu clicks and Command-N at normal/minimum sizes and DPR1/2.
Verify New loads factory Empty, editing then Save requests the existing Save As,
Revert restores saved values, and modal/text focus does not double-dispatch.
Opening/dismissing menus must not read files, clone meshes, prepare DSP or touch
history. Accepted replacement retains existing required local load costs.
Rerun focused Open/Save/browser/Transport regressions, inspect the production diff,
sizes/style and screenshots, then update the inventory and commit this slice.

## Agreed continuation boundary before implementation

The existing shared Result gains an optional SavedReceipt containing the checked
source FileContext and the committed FileContext, populated at the single writer
after commitSave. PresetFileModel retains one C++ completion alongside its actual
Save/SaveAs/overwrite form; an owned save also receives the expected source
context before any callback. Terminal outcomes consume that completion once.
PresetOpenController receives a narrow Save starter; the closure captures its
request generation and source identity. Existing saved/error/cancel QML signals
remain UI notifications and no longer authorize a pending replacement by boolean.
The controller rebases only through its own exact saved receipt and only while
that committed document is still current and clean.

Confirmation UI captures a string request token at opening. Save/Don't Save/
Cancel and Revert buttons use existing ScopedTextButton behavior, and every
asynchronous action/dismissal supplies that captured token. New/Revert/Close
prompts belong to Main even when an unrelated browser is visible. Preserve the
existing browser-owned Open behavior. Recheck file identity after stateChanged
callouts before reading; consume Close approval synchronously at the actual close
event rather than leaving an unqualified queued close.

Keep PresetSession's existing read/admit/apply owner: add only file-context facts
and a lazy factory-file query delegating to the shared service and the existing
engine directory initializer. Its large orchestration file receives no locator,
save, confirmation, codec or history policy. Shared File presentation follows the
already-established Transport pattern, with the original File order and metadata;
sample rows stay excluded from native capability. Exit can reuse the existing
checked Close route without adding an unoriginal shortcut.

## Frozen original gate and implementation review

`build/qt-file-new-revert-integrated/c1-source-before/receipt.json` freezes 47
original/harness/asset files (268,682 bytes) at d61acb1d before production changes.
The frozen C1 executable is retained separately. Three cases pass 301 assertions
on the first run and 310 on repeat; all three JSON files (4,057 bytes) repeat
exactly. Original menu command IDs, labels, keys, Cancel/Don't Save/Save New and
Cancel/Revert effects/history outcomes remain the comparator. Only the observed
broken configured-case resolution is intentionally corrected in both callers.
Actual Main RED fails both normal/minimum rows on the absent New action before
implementation; `build/file-new-revert-view-red.log` records the boundary.

The controller retains one source context/request generation and receives its
save operation's exact committed receipt. No global `saved` signal authorizes a
replacement. The save model owns the existing Save As/overwrite flow and terminal
completion; superseded callbacks cannot consume a successor completion. Pending
prompts retire on an accepted same-path document replacement, including a held
Save. Close approval exists before its notification callout, is invalidated by
semantic edits/loads, and is consumed only at the matching real close event.

Production size review: PresetOpenController is 294 cpp/126 header lines and owns
only replacement admission/continuation. PresetFileModel is 352/75 and retains one
file-save/form owner. FileMenuModel is 136/60, literal metadata/availability/routing;
FileMenuPresentation is 46/42, shared original descriptors and prompt text. Main
shrinks 775→750 lines by composing the shared scoped dialog and File menu. Existing
PresetSession grows 1,421→1,441 cpp (header 258→262): four literal Document/shared
service queries and the existing engine reference; no new locator, persistence,
history, confirmation or audio policy. This bounded delegation is cohesive; its
other large responsibilities remain outside this menu slice. C1 menu/keyboard/
dialog changes replace metadata bodies; the old factory locator body is deleted.

QML dialog buttons capture the owner plus opening request token using the existing
ScopedTextButton. Immediate fixture cleanup now supplies the explicit current
token; production held UI actions use the token captured at opening. Original
fixture bytes and the pre-adaptation GUI fixture are retained in the package.
The integrated native gate now passes; evidence and remaining qualifications follow.

## Verified checkpoint

Evidence: `build/qt-file-new-revert-integrated/manifest.json`. Ubuntu Standalone
Debug, GCC 11, Qt 6.5.3; all requested targets build with memory-safe parallel 6.
The shared original fixture passes 3 cases/301 assertions after extraction; its
New/Revert JSON remains byte exact against the frozen original, while the menu
receipt changes only upperResolved/configuredNewLoaded/configuredNewPreservedIdentity
for the intended factory-case correction. Shared file-command coverage passes
4/114, including exact override priority, saved receipts and rejected outcomes.

Focused native File/Open/Save/browser/ViewModel/Transport coverage passes 31/1,537
with the sealed Transport reference enabled (no skips). Actual Main's five
workflows each run at normal 1920×1016 and minimum 880×540: 12 QtTest checks at
DPR1 and 12 at DPR2, all passing, including lifecycle setup/cleanup. Menu rows,
Ctrl-N, factory Empty→Save As, dirty Cancel/Don't Save/Save, real persisted values,
dedicated Revert, modal filename isolation and stale held Revert are exercised.
Captures at both sizes were reviewed. Minimal-layout edits first reveal the real
Effects tab. Quiet-count baselines await native bounds and existing width debounce;
late releases use the retained physical main-window position after popup closure.
These are fixture corrections, not weakened counters or production settlement.

Existing Save GUI passes 7 checks, browser 9, preset-load crash regression 3 and
application menus 5 at each DPR1/2. The dynamic File row click waits for popup
content polish and checks positive geometry plus actual form acceptance. Shared
menu/Save rendering passes 3/43; all 11 no-legacy checks pass. The actual app opens
SimpleBass, starts audio, captures 1920×1016 and exits 0.

Two broader observations remain in ui-bugs.md, without being labeled passed:
the old graphical engine-session pointer-identity assertion contradicts the
already-documented CycleGraphicPositioner composition (wider run 38 passed,
1 failed, 1 optional reference skip); and the audible Transport fixture records
finite nonzero stereo output but reaches progress=1 instead of its expected Stop
progress=0 (4 passed, 1 failed). Neither producer/composition is changed by this
File slice. Default Transport UI passes 4 with its one explicit audio opt-in skip.
Follow up the clock observation in matched performance/Transport work.

Refactor/style review: one factory locator remains; saved receipts are produced
at the single callback-free commit boundary; no global saved-boolean continuation
or unscoped product prompt callbacks remain. Main composes the shared scoped
dialog/menu; original sample rows remain in C1 and excluded from Qt capability.
Menu opening/closing changes no history, file reads, raw/guide preparation or
product generation after width settlement. Source-loop self-check finds no scalar
math hot-loop changes. Five applicable clang-tidy runs exit 0, with zero new
diagnostics and eight proved preexisting sites. Architecture audit reports its
unchanged 22 Cycle V2 size triggers/560 files; no V2 production change belongs to
this slice. Whitespace, touched-file sizes and production diff were reviewed.
