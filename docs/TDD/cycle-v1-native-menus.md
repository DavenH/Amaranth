# Cycle v1 native application menus

Status: implemented and verified for the complete original Transport menu. Supported File New/Open/Save/Save As/Revert/Exit and Edit Undo/Redo with live names are implemented; the rest of Edit/View/Audio/Help remains incomplete. The supported Playback strip/toolbar is committed separately in 2b731f26.

## First complete visible slice

Restore the original Transport menu using six actions and two separators. All actions already have actual native owners; no audio, preset, history or global-command backend is a prerequisite. The native bar now inserts Transport before View, and Preset Browser has moved from File to its original Transport owner.

| Row | Original command label | Existing native owner | Original default key |
| --- | --- | --- | --- |
| 1 | Toggle playback | `PlaybackModel::togglePlayback()` | Space and Return |
| 2 | Separator | Presentation only | |
| 3 | Start | `PlaybackModel::rewind()` | Home |
| 4 | End | `PlaybackModel::toEnd()` | End |
| 5 | Separator | Presentation only | |
| 6 | Previous preset | `PresetBrowserModel::previous()` | JUCE rewind/media key |
| 7 | Next preset | `PresetBrowserModel::next()` | JUCE fast-forward/media key |
| 8 | Preset browser | Existing `browserWindow.openBrowser()` | P |

Keep the original menu labels: the toolbar's Rewind help and Play/Pause icons are separately authored facts. Toggle playback is not a checkable original menu row and its label does not change to Stop. Ordinary original transport rows are enabled; reaching a catalog edge delegates the existing no-op navigation behavior rather than inventing another catalog search. Native unsupported DrawWave/sample and unavailable-owner admission continue through existing owners; do not substitute a synth or advertise unsupported sample playback.

## Authority and source receipt

- `cycle/src/UI/Panels/SynthMenuBarModel.cpp`: `getMenuBarNames`, eight ordered Transport rows in `getMenuForIndex`; command items are dispatched by the JUCE command manager.
- `cycle/src/App/KeyboardInputHandler.cpp`: six `getCommandInfo` cases own exact names, descriptions, categories and keys; `performCommand` owns existing action routing. Start means `resetPlayback(true)`, while End means `setProgress(1)`.
- `GeneralControlsPresentation` already shares toolbar icon/help/layout facts. It does not own Transport menu labels or command ordering.
- `PopupMenuPresentation`, `PopupMenuBackgroundItem` and `PopupMenuRowItem` already own the corrected original opaque black/striped treatment and standard row geometry. User-directed black backgrounds take precedence over the old white/translucent artifact. Text follows the accepted native legibility exception.
- `CycleTransport` owns transport semantics; `PresetBrowserModel::navigate` uses the shared catalog and existing guarded open controller. Existing load/unsaved-change policy must remain in those owners.

The pre-menu-extraction archive is `build/qt-transport-menu-integrated/c1-source-before/receipt.json`: 15 source files, individual SHA256 hashes, recorded HEAD `07be927b4ccc16fa7ea24f1e930d5e6eaf8f1861`. It covers the original menu/command, toolbar, preset-navigation and popup authorities plus the existing automation menu walker. Copied/source hashes were checked for equality during capture. The separate original fixture is now sealed: first 1 case/242 assertions, repeat 1/245, `transport-menu-v1.json` byte exact (SHA256 `62bb35482c7543422fd05f60dbf998a41369f24361eb2ac6d1ab345be11e2bfd`). Logs and immutable `c1-before` are recorded in `build/qt-transport-menu-integrated/manifest.json`. Retain it before changing any authoritative metadata.

The existing `CycleAutomation::listMenus` walker is reusable for names, action IDs, active/ticked flags and command paths, but it deliberately omits separator rows and shortcut metadata. A bounded original query must supplement those facts by walking the actual `PopupMenu` items and reading the real six `ApplicationCommandInfo` objects. Do not claim its current JSON already proves separator positions or keys.

## Shared ownership and deletion boundary

Add one small `TransportMenuPresentation` descriptor owner under `cycle/src/UI/Presentation/`, linked through the existing `CycleFrontendPresentation` target. It owns six semantic actions, exact label/description/category/default-key facts and the eight-row order. Its public product is owning/static numeric and text data, not a Component, command manager, menu session or domain service.

Keep translation from semantic action to the existing JUCE `KeyboardInputHandler::Command` IDs at the C1 boundary. Use one six-entry mapping, consumed by both original menu construction and command-info lookup; preserve every existing numeric command ID. Qt must not import or instantiate `KeyboardInputHandler`, copy numeric IDs or duplicate the command metadata. No full application command registry or rewrite of unrelated keyboard commands is required.

C1 `SynthMenuBarModel::getMenuForIndex(TransportMenu)` iterates the shared rows, translating separators and the existing command IDs. Its six command-info cases consume shared descriptor facts. The original `performCommand` behavior remains authoritative and unchanged. The shared metadata owner contains no timer, MIDI, catalog, load, undo or input state machine.

Qt uses a thin menu projection/component that reads those same descriptors and translates activation to the existing owners in the table. Existing source retirement, unavailable-device reporting and unsaved-change admission stay in their current services. Reuse Qt Menu/MenuItem's mature popup, focus, keyboard selection and dismissal machinery and the existing shared popup paint items. A global menu does not capture a mesh target or acquire an authoring gesture. Check owner availability when routing, and do not retain raw service pointers in delayed popup callbacks.

Concrete deletion targets:

1. Replace C1's eight literal Transport construction statements with shared-row translation.
2. Delete the corresponding six literal label/description/default-key bodies from `KeyboardInputHandler::getCommandInfo`; consume shared facts while retaining original command registration and dispatch.
3. Move the existing native Preset Browser row from File into Transport; remove its old File copy and retain its stable automation object name.
4. Remove any local Qt copies of those six labels, key facts or menu-order decisions. Existing toolbar routing can remain literal delegation to the same owners.
5. Update `tst_preset_browser.qml::openThroughMenu`, which currently assumes File contains the browser. Find the Transport action semantically rather than assuming a transient bar index while other menu families remain unfinished.

`PopupMenuRowItem` does not currently expose shortcut text, although shared `PopupMenuPresentation::paintRow` already accepts it. If required for the visible original shortcut column, add that narrow text/property translation to the existing row item; do not create a second row painter or implement menu layout/input anew. Use native text metrics consistently rather than shrinking individual words to fit.

## Shared extraction checkpoint

`TransportMenuPresentation.{h,cpp}` now owns `title`, six `Action`/`Command` descriptors with symbolic `Key` values, and eight optional-action rows (`nullopt` denotes each separator). Its header depends only on standard array/optional types. Labels, descriptions, categories, key facts and order have one owner; it has no JUCE IDs, widget, scheduler or domain behavior.

`KeyboardInputHandler.cpp` retains exactly one six-entry semantic-action/JUCE-ID mapping. Both directions consume that table: `transportCommand(Action)` serves original menu construction and the private reverse lookup serves command metadata. A small symbolic-key switch translates to actual JUCE key constants. `getCommandInfo` now consumes the shared descriptor and the six literal metadata bodies are deleted. `SynthMenuBarModel` consumes the shared title/rows and its literal Transport construction is deleted. Original registration and both mature dispatch tails (`performCommand` and `menuItemSelected`) are byte-identical to the archived sources.

The independent `TestTransportMenus.cpp` and sealed receipt are unchanged. Re-run `[original-transport-menu]` with `CYCLE_TRANSPORT_MENU_ORIGINAL_DIR` pointing at `build/qt-transport-menu-integrated/c1-before` after the root adds `TransportMenuPresentation.cpp` to the existing frontend-presentation source list. No post-extraction test result is claimed yet. Native menu routing, shortcut display/focus, moving Browser from File and updating its routed fixture remain required deletion/acceptance targets.

Refactor/style review: shared cpp/header are 32/26 lines; original keyboard cpp/header are 556/104 (previous cpp 521), menu cpp 434. The keyboard boundary's small growth is the one bidirectional ID map and literal key translation, replacing metadata policy with shared facts; its mature command behavior did not grow. No new family dispatch, document/coordinator owner, preparation or graphics algorithm was added. Constant-sized lookup remains O(1). Production whitespace and hot-loop review is clean; no Cycle V2 source is touched. Builds, GUI checks and commit remain root-owned.

## Focus and lifecycle

Space/Return activate playback only after focused controls decline the key and only without modifiers. TextInput/TextEdit, preset search, Save forms and modal confirmations keep their own Space/Return behavior. Native `Main.qml` now handles Space, Return/Enter, Home and End at `Keys.AfterItem`; reuse that routing rather than adding an application-wide duplicate Shortcut. Sharing key-display metadata must not create a second handler that fires the same command twice.

Preset Browser P and media Previous/Next also use text-control-first routing. They must not be placed behind the playback-available guard: preset navigation remains a real operation when transport itself is unavailable. Menu keyboard navigation/type selection consumes its own keys. The original source uses JUCE rewind/fast-forward key constants; translate their actual media-key meaning, not an invented Ctrl/arrow binding.

Menu activation delegates one command once. The current PlaybackModel retains its HostState and defers notifications; CycleTransport fences retired continuations. Preset navigation continues through its existing owning request and unsaved-change workflow. Opening/dismissing a menu does not start or finish authoring history, stop the audio device, trigger a source prepare, or mutate document state. Accepted loading retires transport through the existing playback lifecycle, not a duplicate menu-level stop routine.

## Complexity and review

Original Transport construction and command metadata are constant sized: eight rows and six commands. Shared descriptors are built once or read without domain traversal. Menu opening is O(1), excluding the toolkit's fixed-row layout/text work; it must not enumerate preset files, prepare navigation, visit mesh vertices or copy sample products. Selection dispatch is O(1) before entering the already-authoritative action. Previous/Next retains the existing catalog/open cost, and accepted transport movement retains existing required local graphics work through the one producer. No new DSP preparation, deep Mesh copy, JSON/XML serialization or unrelated Guide work is introduced by displaying or dismissing menus.

Baseline responsibility sizes at design: SynthMenuBarModel.cpp 434 lines, KeyboardInputHandler.cpp 521, shared GeneralControlsPresentation.cpp/header 83/38, native Main.qml 783. The change should remove menu/metadata duplication from the original owners and keep QML focused on composition. A large new application-menu switchboard or extra generic lifecycle layer is evidence to reduce scope. Record final touched-file sizes/diff and inspect the policy/dependency boundary before acceptance. No Cycle V2 production change is planned.

## Focused acceptance

1. Before production changes, capture actual original Transport rows and command metadata with a single bounded non-clock fixture. Pin all eight row positions, exact six labels/IDs/default-key facts, active/ticked states and real action targets. Repeat literal facts exactly. Reuse existing Playback/preset workflow evidence rather than creating a new large capsule family or copying action algorithms.
2. Re-run that metadata gate after C1 consumes shared descriptors. Command IDs and normal availability remain unchanged. Shared descriptor tests prove native semantic-to-C1 mapping, not a parallel menu recipe.
3. Route actual native popup clicks for Play/Stop, Start and End. Observe real AudioHub note ownership, progress/timer/button state and settled graphics through existing Playback assertions. Opening/dismissal alone must preserve product identities, operation counters and history.
4. Route Previous/Next through the real catalog and unsaved-change handling. At least one dirty Cancel preserves document identity; accepted navigation loads the chosen preset through the existing controller. Preset Browser opens the actual window from Transport. Existing browser tests continue to cover catalog behavior.
5. Check Space/Return/Enter/Home/End from the editor and focused text/modal controls, including no duplicate activation. Check P/media-key routes without stealing text entry and without depending on transport availability.
6. Inspect/capture the actual menu at normal and minimum supported sizes and DPR1/2: readable labels/shortcuts, original separators, dark hover, opaque black stripes, sensible anchoring, Escape/outside dismissal and menu keyboard navigation. Reuse existing popup composition checks; the old white background is not the oracle.
7. Run focused menu, Playback and preset/browser regressions; style/refactor/diff checks; update the main checkpoint/inventory and commit the complete visible Transport-menu slice. Broader menu parity remains explicitly in progress.

## Subsequent menu boundaries

Supported File New/Open/Save/Save As/Revert/Exit now works through shared metadata and checked source/committed receipts; see [File design](cycle-v1-native-file-new-revert.md). Edit Undo/Redo and manager-backed original transaction names now work; global Erase focus, Settings and 3D Extrude remain additional boundaries. Do not turn those into prerequisites for Transport.

View already has a shared Waterfall owner. Scales/hover/point-size/style/stage options need shared settings intent and explicit native presentation/producer invalidation; directly setting fields in QML would duplicate original policy. Audio Modulation already works; Declick and bend-range commands and device Settings remain separate. Original Online Help is displayed but has no matching live handler, so a declared enum or row must not be counted as working functionality. Tutorials/About and their real hosts need their own bounded frontend slice. General reference samples and hosting remain explicitly excluded from this menu work.

## Verified Transport checkpoint

The pre-extraction actual C1 menu passes 1 / 242; repeat passes 1 / 245 and its
single JSON receipt is byte exact. C1 consuming the shared descriptors also
passes 1 / 245 against that immutable receipt. Numeric command IDs, all eight
row positions, flags, labels, descriptions, categories and both Toggle keys stay
exact. Native metadata/routing/lifetime proof passes 3 / 141; shared row, shortcut,
chooser and preset-frame rendering checks pass 6 / 91.

Actual Main menu workflows pass 5 checks at each DPR1/2, zero skips. They verify
six commands and real separators, typed key hints, black opaque stripes/dark hover,
normal 1920 and minimum 880 layouts, Down skipping separators, Escape/outside dismissal,
actual audition 67 Play/Stop, Start/End, finite nonzero stereo output, guarded
Next Cancel/Discard and Previous, editor P/media keys, and search/filename text
focus. Each audio sample contains 4,410 frames per channel at 44.1 kHz. Existing
Browser 9 and Playback 7 regressions pass; both toolkit boundaries pass. Evidence:
build/qt-transport-menu-integrated/manifest.json. Normal/minimum and DPR2 popup
images were inspected. The final actual app capture starts audio without QML
errors. No wider menu or whole-frontend completion is claimed.

Toolkit sizing correction: Qt Basic's old background supplied an implicit width;
replacing it with the original painter initially collapsed the popup to 4px and
left ListView with zero-width rows. OriginalMenu now derives width from actual
row implicit metrics plus padding; Qt retains row placement, focus, keyboard and
popup containment. Width reacts to membership/text metrics, never timer position.
The initial failed GUI logs and geometry dump are retained. The resize-work
assertion waits for the real canonical publication before measuring menu-only
work, since a legitimate window resize deliberately schedules a debounced round.
No timing sleep, source suppression or production settlement change was added.
Keyboard snapshots and Save As field focus are awaited through their actual
notifications before assertions. Native key-cap text stays platform-provided.

Shared descriptors are 32cpp/26h; the Qt projection is 156cpp/49h, with one live
owner-eligibility decision shared by dispatch and enabled-state publication.
Its eight owning row facts are built once; availability changes do not regenerate
them, and normal transport ticks emit no availability notification. The Qt
translation maps JUCE's rewind/fastForward track commands to MediaPrevious/Next;
Enter aliases Return, including the keypad-only modifier. Main dispatches after
focused child controls and registers no application-wide P/Space shortcuts.
C1's six-entry command-ID map is its boundary; mature dispatch remains unchanged.

The ordinary row painter is 144cpp/76h and translates the original row geometry,
shortcut font and native text metrics. OriginalMenu/Item/Separator wrappers own
Qt styling; TransportMenu creates its eight real controls once from descriptors
and guards the captured opening owner. No popup rebuild/input state machine,
audio device owner, catalog/navigation policy or hidden JUCE UI was introduced.
C1 keyboard cpp/header 556/104 and menu 434 remain below review thresholds; original
metadata/order literals are deleted. Diff/style/hot-loop review passes; there is
no new sample/bin/pixel math loop. Architecture audit retains 22 existing Cycle V2
triggers; no Cycle V2 production source belongs to this slice. clang-tidy was not in that run's PATH; the installed LLVM 18 binary is
available at /usr/lib/llvm-18/bin/clang-tidy. The remaining menu boundary section above stays active.

## Application menu geometry correction — verified

User production-size captures show detached popups and inconsistent row type.
Qt Basic MenuBarItem retains a 40-pixel background/hit height inside the shared
28-pixel bar. Its popup anchor follows that oversized item. File/View/Audio also
retain Basic row padding/fonts while Transport uses OriginalMenuItem and the
shared original row recipe. The focused actual-Main regression fails for both
normal and minimum layouts at the overflowing title hit target:
build/application-menu-geometry-red.log (2 failing data rows).

Reuse Qt's MenuBarItem for hover/keyboard/activation with explicit bar-height
delegates, zero vertical padding and balanced 8-pixel horizontal gutters. Keep
the default native title text. Replace File/View/Audio composition with existing
OriginalMenu/Item/Separator; delete their hardcoded 200-pixel background sizing
and mixed default rows. Popup widths come from their real label/shortcut metrics.
All popups retain the shared opaque black/striped background and original row
geometry. Command targets and menu content remain their existing owners.

Verify that title hit bounds fit the bar, peers do not overlap, all four titles
fit the minimum-width bar, popup borders meet their actual title bounds without
a detached gap, peer rows share height, all popups fit the window, hover switches
menus and Escape dismisses. Capture normal/minimum DPR1/2 and rerun the existing
Transport keyboard/routing and relevant File/View/Audio workflows. This is a
bounded geometry/style fix; broader command parity stays incomplete.

The correction passes 5 Qt phases at each DPR1/2: both normal/minimum geometry
rows, actual File Save As opening/cancellation, setup and cleanup. Opening all
four real menus proves title hit bounds fit the bar, no peer overlap, minimum
width fit, contiguous popup anchors, consistent row heights and screen bounds.
Hover switching and Escape retain toolkit ownership. Normal File popup moves
from y43 to y27, meeting the 28-pixel bar with its one-pixel border overlap.
Reviewed full minimum layout and Transport/Audio crops at DPR1/2.

Existing Transport row/keyboard/dismissal/catalog workflows pass 4 Qt phases;
actual View waterfall/navigation and Audio Modulation open/resize/close/reopen
pass 3 each. Their old fixed bar indices predated Transport insertion; tests now
locate View/Audio semantically, retaining their original outcome assertions.
No command dispatch, shared painter, numeric recipe or C++ production changed.
Main.qml shrinks 783→775 lines; its role remains composition, with one toolkit
delegate and existing popup components. Refactor/style/diff-check pass. The V2
audit retains 22 existing triggers; no V2 production belongs to this fix.
CycleQt and its actual-Main fixture rebuild successfully with --parallel 6.
Evidence: build/qt-application-menu-geometry/manifest.json and linked captures/logs.
Return to the sealed Spectrum group gate after committing this correction.


Current File-slice regression qualification: the former Transport DPR1/2 audible
proof above remains historical evidence. Its new audio-enabled rerun records
actual finite stereo output but fails the post-Stop progress assertion (1 vs0),
while default menu UI passes. Keep that open observation in ui-bugs.md and
`build/file-new-revert-transport-live-final.log`; do not silently claim the newest
audible run passed or alter the clock assertion within File menu work.
