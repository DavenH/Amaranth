# Cycle v1 native Audio menu

Status: implemented and verified supported original Audio menu. The wider
frontend remains incomplete; continue the View/settings and authoring criteria.

## Visible delivery and exact original behavior

Complete the original supported Audio menu using its two preset options and the
already-working Modulation Matrix window. Reuse OriginalMenu/Item/Separator,
the existing row painter and Qt's submenu/input/dismissal behavior.

`SynthMenuBarModel::getMenuForIndex(AudioMenu)` is the authority:

| Ordered row | Original label | Existing ID | State |
| --- | --- | --- | --- |
| 1 | Declick | Declick = 2 | Checked when document Declick is 1 |
| 2 | Separator | | |
| 3 | Pitch Bend Range | Submenu | Always enabled |
| 3.1 | +- 2 | BendRange2 = 3 | Checked when stored range is 2 |
| 3.2 | +- 6 | BendRange6 = 4 | Checked when stored range is 6 |
| 3.3 | +- 12 | BendRange12 = 5 | Checked when stored range is 12 |
| 4 | Modulation Matrix... | ModMatrix = 1 | Opens the real matrix window |

These are ordinary menu items, not registered keyboard commands. There are no
default shortcuts to add. Preserve the original labels and ordering, including
the three literal range choices. Dynamic Envelopes is commented out in the
original menu and is outside this slice.

`SynthMenuBarModel::menuItemSelected(AudioMenu)` owns the exact edit policy:

- Declick XORs the existing document integer with true and marks edited without
  undo. Retain raw values: a loaded3 becomes2, while both menu ticks are false.
- A range choice assigns 2, 6 or 12. Only a different value marks edited.
  Choosing the already-selected range is a no-op.
- Neither operation creates an inverse, clears existing Undo/Redo, prepares
  graphics, changes source selection, restarts audio or stops playback.
- Modulation opens Dialogs::showModMatrix; native Main already opens its actual
  ModulationWindow. Opening that window is not a document edit.

Do not improve these into undoable parameter edits. Native SessionHistory already
has markModified and PresetSession::markModified supplies the existing guarded
publication. An option change must survive an older Delay edit's Undo/Redo and
remain dirty until the normal save/load boundary clears untracked modification.

## Existing state, persistence and audio consumers

Settings remains the sole storage and preset codec. CycleEngineConfiguration
registers Declick with startup default true and PitchBendRange with default 2.
Settings::read/writeJSON and read/writeXML already persist both document keys.
Neither key registers resetWhenMissing: missing JSON/XML fields retain the current
integer, rather than resetting startup defaults. Do not normalize restored Declick
or a loaded range merely because it is not one of the three menu choices. Menu
Declick is ticked only at1; the existing voice consumer treats nonzero as enabled.

The mature audio implementation is already present:

- SynthesizerVoice::stopNote/renderNextBlock reads Declick for the original
  attack/release path.
- SynthesizerVoice::pitchWheelMoved reads PitchBendRange and performs the original
  bend calculation. A range selection must not synthesize a MIDI bend event or
  replace that calculation; the next real event uses the new stored range.

Menu commands run on the serialized control/UI lifecycle. Preserve the existing
Settings access and audio callback ownership. No new audio-thread allocation,
parallel option store, device configuration, render graph or DSP invalidation
protocol is needed. Any unrelated audio-thread issue discovered during checks
belongs in audio-bugs.md unless it blocks normal operation of this slice.

## Narrow shared extraction and Qt boundary

Reuse search found no existing semantic setter for these two options. Settings
provides storage/raw access, not command intent. CycleOscillatorDocument owns
Volume/Octave/Speed parameter delivery; extending it with unrelated menu settings
would mix responsibilities. WaveformViewState is a useful small state-view
pattern, but its global presentation flags are a different domain.

Extract a small Cycle audio-document-options state view over Settings, tentatively
CycleAudioOptions, from the existing Audio dispatch. It needs only current facts,
the original Declick toggle and the original supported range assignment, returning
whether a persistent change occurred. It owns no widget, timer, history, audio
device, mesh or publication callback. C1 and Qt must use that same mutation owner;
do not leave copied setting-write branches in QML or the native projection.

C1 retains EditWatcher::setHaveEditedWithoutUndo for an accepted change. Native
retains SessionHistory::markModified through the existing Session publication
boundary. These hosts translate the shared change result into their established
dirty notification; the shared state view must not depend on CycleQt history.

A small AudioMenuPresentation owns title, exact ordered rows/submenu labels,
semantic actions and range facts. C1 translates its existing numeric menu IDs,
with static assertions if IDs are baked into shared metadata. No full command
registry or new key dispatcher is justified.

Qt AudioMenuModel translates these facts once into owning row metadata. It reads
current checked state from the one Settings owner and refreshes cached maps only
when facts change. Main composes AudioMenu and retains its existing real matrix
window route; it must contain no option mutation or source-family switch.

Capture the originating model at root Audio popup opening, following File/Edit/
Transport. Persistent option activation also checks the existing captured
Document::FileContext through Session/CyclePresetFileCommands; this identity
already distinguishes load/save replacement, including same-path replacement.
It deliberately admits unrelated edits in the same context and unnamed presets;
do not add a nonempty-path, revision or history-idle requirement.
Do not invent another epoch, target registry or history scope. The range submenu
uses the root opening context rather than recapturing a newer document when the
submenu opens. A held release after replacement/owner destruction must reject.

Use QPointer/owning request values at toolkit boundaries. A delegated change can
publish listeners that destroy the projection or load another preset; copy the
required command facts before dispatch and do not access a deleted facade after
the callback. Qt remains responsible for physical menu cancellation, Escape,
outside dismissal and submenu keyboard traversal.

Reuse Session's existing context/markModified APIs without header growth. A valid
repeat range activation is handled but has no persistent change/publication; do
not conflate the core changed result with command validity. Tick presentation must
remain authoritative from the model, including after an already-selected choice;
avoid an automatic local toggle which survives a quiet no-op on reopen.

## Cost and negative boundaries

Construction translates a fixed number of rows once. Open/query/activation add
only fixed-size settings/identity reads, one integer write when changed and the
existing dirty publication. They must not scale with mesh vertices, Guide layers,
audio samples, preset catalog size or history depth.

There is no movement gesture, DSP pass, texture upload, document snapshot, mesh
copy, XML/JSON serialization or history scan in the menu path. Serialization is
allowed only in the existing explicit Save/load workflow used to verify persistence.
Opening and dismissal remain completely quiet. Reusing an existing range is
also quiet and must preserve the current redo branch.

This slice excludes Settings/device UI, Quality/resampling, Dynamic Envelopes,
sample loading/playback, new MIDI controls, View options, tutorials and hosting.
No disabled placeholder row counts as functionality. Existing Modulation routing
must remain the same visible window and owner, not a replacement shell.

## Original gate and native acceptance

Before production, freeze the original menu/dispatch, Settings configuration and
codec, EditWatcher policy and relevant voice consumers. A bounded original fixture
must walk the real menu and invoke its actual menu callbacks. Capture first/repeat
literal receipts for IDs/order/labels/ticked/enabled states, absent shortcuts,
Declick changes, all range choices and the repeated-range no-op.

Use one real prior two-update Delay transaction to characterize no-undo behavior:
change an Audio option, Undo/Redo the Delay entry, and observe that the Audio value
and edited-without-undo state persist. Preserve manager descriptions/availability
and the redo branch. Reuse existing Settings codec/audio consumer tests rather
than creating another large waveform/grid capsule family or copied expected DSP.

Establish actual-Main RED on the missing Declick/range controls before changing
production. Green scope at normal 1920x1016 and minimum 880x540, DPR1/2:

1. Real Audio popup and range submenu show exact rows/ticks. Toggle Declick and
   choose 2/6/12 through physical clicks; the already-selected value stays quiet.
2. The real persistent values and dirty state change, while history entries,
   source preparation/copy counters and unrelated authored content stay unchanged.
   Earlier real Delay Undo/Redo remains intact.
3. Actual Save As and reopen retain both keys through the existing preset codec.
   Do not add another file writer or a test-only setting mutator.
4. Modulation still opens/closes/reopens its real window without dirty/history
   changes. Keyboard submenu traversal, Escape/outside dismissal, text/modal
   isolation and stale held release retain their existing owners.

Use existing operation counters and a compact unrelated-data check if necessary;
do not make this small visible slice depend on new proof infrastructure. Retain
the original gate unchanged after extraction, except for an explicitly recorded
fixture calibration that precedes a new accepted first/repeat gate.

## Deletion targets and completion

- Delete C1's literal Audio row/range metadata and local option-write branches
  once both callers consume the shared owners. Retain mature Modulation dispatch.
- Replace Main's one-off Audio menu body and Unicode-ellipsis label copy with
  the shared original metadata and thin AudioMenu composition.
- Do not leave a second Settings store, Audio history action, shortcut owner,
  source switchboard or per-publication row reconstruction.

Review changed responsibilities, diff/file sizes, hot loops, style and applicable
static checks. Verify the bounded original/native/UI gates and persistence before
committing. Then continue View/settings/help and remaining authoring parity;
completing Audio does not complete the frontend.

## Current checkpoint

The original262line fixture has two bounded cases and is frozen before production.
Its SHA256 is a7c40af843be549948fd77bdadf29d7815368087a2165c1ee3efd3b51e8787fb.
Original source/compile dependencies173files/645,459bytes are frozen at d6f434c7 in
build/qt-audio-menu-integrated/c1-source-before. The configured C1 build passes;
the earlier no-config build did not discover the new globbed test and is excluded.
First2cases/1,518assertions and repeat2/1,524 pass; both JSON files/34,528bytes match
exactly. Frozen binary SHA256:
73d5ce3af33cfef8a1a54aa0084e62b40679c268333b0c1fe4fc327b020db097.

Actual Main normal/minimum RED fails solely on missing declickAudioAction:
two lifecycle checks pass, two data rows fail, zero skips. It reaches the actual
Audio popup before trying to read the future nativeAudioMenuModel. The frozen
369line fixture covers8 eventual workflows across the two sizes. Log:
build/audio-menu-view-red.log. Source freeze, first/repeat driver and subsequent
evidence remain together in build/qt-audio-menu-integrated.

## Production review before integration

CycleAudioOptions29cpp/27h owns only the original setting reads/XOR and supported
range assignment. Settings remains the canonical store/codec and both hosts keep
their existing dirty publication. AudioMenuPresentation52cpp/34h owns the exact
rows/ranges/labels and tick predicate; range values reference the core's one
constant array. C1 replaces its literal menu and setting-write branches with
shared calls, retaining Modulation and its separate hidden DynamicEnvs branch.
SynthMenuBarModel448→460cpp is toolkit composition, not a new domain algorithm.

AudioMenuModel124cpp/70h owns fixed metadata, cached facts and one captured existing
FileContext, with safe signal/trigger continuation. Session is unchanged. QML
Main756→753lines delegates to the79line AudioMenu; Qt owns submenu wrappers and
physical input. The checkable assertion from the369line RED fixture was removed:
it constrained a toolkit mechanism rather than ticks/quiet repeated activation.
The original RED fixture is preserved; observable assertions remain intact.

The three250line native cases use real Session/Delay models and existing counters;
no fake Actions or second metadata harness. The diff removes duplicate option/
tick decisions and adds no DSP math, sample loop, history scope, source switch or
unrelated invalidation. V2 audit remains22existing triggers/560files with no V2
production touched. Refactor and style checks are complete; implementation remains
within those narrow boundaries.

## Integrated verification

Ubuntu Standalone Debug, GCC11, Qt6.5.3, explicit parallel6: app/view/model/C1
targets build. The unchanged original fixture passes2/1,524 after extraction;
both files/34,528bytes remain exactly the preproduction first/repeat payloads.
No original fixture adjustment or approximate numeric expectation was needed.

Native3cases/461assertions pass with no skips; related history/Erase/file/Transport
42cases/11,914assertions pass. Actual Main passes10checks each DPR1/2 (eight
normal/minimum workflows plus lifecycle). Popup/menu ticks, quiet repeat and
dismissal, keyboard traversal, prior Delay undo/redo, actual Save As/reopen, real
Modulation reopen/close and held-release replacement protection all pass.

GUI regressions pass application menus5 each DPR1/2, Edit8, Erase16, File12,
Save7 and browser9. Default Transport4pass/1explicit opt-in audio skip; the prior
audible Stop timing observation remains open. All11 no-legacy checks pass in the
final67.24second run. An earlier run ended with status143 after10passing
checks; retain its incomplete log separately, without treating it as completion.
Three relevant clang-tidy units have no diagnostics; whitespace and modified
hot-loop checks pass. Actual packaged app starts audio, captures1920x1016 and
exits0. Normal/minimum and DPR1/2 root/submenu captures are visually reviewed.

Detailed logs, source hashes and comparisons are in
build/qt-audio-menu-integrated/manifest.json. Completion does not include Settings
device UI, sample playback or inactive Dynamic Envelopes. Next visible slice is
the original View Time Surface Colour submenu over the existing shared styles;
no new audio or rendering framework is needed.
