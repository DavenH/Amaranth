# Cycle 2 document edit history

**Implemented · 29 December 2026**

## Contract

A committed gesture advances a session event sequence. Undo and redo advance
it again while revisiting immutable document points. A divergent edit clears
normal redo and preserves abandoned points until eviction. Comparing endpoints
answers a different question from listing events. Two edits can cancel in a
comparison. A drag back to the starting value produces no event.

The baseline is State Provider 1.0 at `aaa25055`. There is no Cycle 1 journal
to port. Strata's EditJournal establishes bounded checkpoints and consumer
gaps. Cycle retains its own typed graph deltas and graph serializer. No
ValueTree translation, duplicate comparison algorithm, editor-driven replay, extra
document listener or host polling is needed.

## Ownership and cost

| Owner | Responsibility |
| --- | --- |
| GraphCommandDispatcher | Existing capture, live overlay and outer compound boundary. No journal work during pointer movement. |
| GraphDocument | Own the journal alongside 64-entry graph undo. Commit before the existing listener sees a change. |
| GraphDelta and ExplanationEdit | One implementation of forward and inverse application for live and detached use. Preserve group insertion order, cable probes and guide indices. |
| DocumentHistory | Retained endpoint index, chronology, direction, original sequence, frozen presentation, replay, checkpoint scheduling and eviction. |
| JournalDelta | Compare captured fields, estimate storage and produce small scalar summaries using the serializer's parameter types. |
| PatchDiff | One graph comparison for full states, detached documents and non-scalar event summaries. Full-state composition stays separate. |
| DocumentReport | Page and validate the same JSON requests for standalone automation and VST3. |
| Processor | Publish graph JSON and its position under the preparation lock. Capture that pair with ordinary save bytes. Editor destruction has no effect. |

Graph editing stages one snapshot, shared immutable delta or explanation in
the existing undo entry. Undo and redo share one direction-aware path. Old
snapshot entries swap their graph with the live graph. On this existing
structural path the journal freezes the new endpoint. Different collection
sizes prove a change immediately. Equal-size structural snapshots can still
require two graph encodings for the no-op check. Parameter commits do neither.
The ordinary processor listener still serializes the whole patch separately.

The chronological sequence determines replay order even on forks. Each
retained occurrence has a cursor and an immutable presentation pointer. The
point index selects the newest retained occurrence of an ID. Returning to an
undo target reuses its ID only when the presentation also matches. If a
prior transaction expired, undo can still refer to its sequence and publish
a fresh point. A successful non-undoable load resets the epoch and undo
stacks. An undoable load records a replacement. Rejected loads do nothing.

Presentation-only changes retain the existing graph revision and undo policy.
An outer compound stages presentation until commit or cancellation. Preview
save writes the candidate before publishing it. Preview and pack synchronization
can advance point identity silently. The old temporary preview and rollback
publication pair was removed.

## Retention

Every 32 chronological events or 1 MiB of estimated new storage, schedule a
checkpoint from an owned prior frame and ordered actions on a single worker.
A structural snapshot is already a frame. Reads may wait for an outstanding
frame and execute at most 31 actions. A third queued frame waits for the
oldest task. Worker inputs never reference the editing graph or overlay.
No journal path runs in audio processing.

Default storage is 32 MiB beyond the baseline. Evict a prefix ending at a
frame, or schedule a new baseline immediately before the newest event before
dropping older data. Preserve both newest endpoints even over budget.
The byte counter estimates container overhead, editor trees, metadata, graph
copies and mesh geometry. Shared delta, model, sample and heatmap addresses
are charged once across retained entries. This is a retention estimate.
Allocator overhead, temporary worker memory and undo-only storage are outside
the estimate. Future model types without a sizing rule use a fallback charge.

## Verification

The [1.1 specification and branch fixture](../../sdk/state-provider/v1.1/README.md)
describe discovery, retry, polling, gaps and save identity. Reproduce from the
repository root.

```sh
cmake --preset tests -DBUILD_DAW=ON
cmake --build --preset tests --target CycleV2_tests CycleAutomation_tests --parallel 10
build/tests/cycle-v2/CycleV2_tests '[document-history],[complexity],[plugin-workspace],[host-automation],[.state-library]'
cmake --preset plugin-debug -DCYCLE_V2_HISTORY_TEST=ON
cmake --build --preset plugin-debug --target CycleV2 --parallel 10
DAW_PLUGIN="$PWD/build/plugin-debug/cycle-v2/CycleV2.vst3" build/tests/daw/tests/CycleAutomation_tests '[plugin-host]'
cmake --preset plugin-debug -DCYCLE_V2_HISTORY_TEST=OFF
cmake --build --preset plugin-debug --target CycleV2 --parallel 10
cmake --preset standalone-debug
python3 scripts/cycle_automation.py exec --product cycle-v2 --clean -- python3 scripts/test_cycle_v2_document_history.py
python3 scripts/cycle_v2_architecture_audit.py
python3 scripts/check_code_map.py
git diff --check
```

The opt-in Debug fixture exposes a separate test IID and uses 16 KiB to
exercise eviction quickly. The independent host opens the real VST3 editor,
drives two transient dispatcher updates and release, closes the editor,
reopens it for undo, redo, undo and a divergent drag, then closes it for
review. It does not simulate OS pointer coordinates. The provider remains
read-only throughout. The fixture is absent in default builds.

The Ooh Aah test runs 65 committed wet edits, measures dispatcher time and
separately times the same `toJson()` used by processor publication. It checks
retained replay against live serialized endpoints. Scaled gesture tests vary
unrelated graph, envelope and sample data while checking copy and lookup counters.

One macOS arm64 Debug run retained an estimated 119,140 bytes beyond the
baseline for 65 edits on Ooh Aah. Maximum replay was 31 actions. Total time
was 26.9 ms inside the 65 dispatcher calls and 6,462 ms in the separate
publication serialization measurement during concurrent builds. Use these
as observations under load. They exclude audio preparation, host callbacks
and file I/O. Reproduce with `CycleV2_tests 'Factory document*' -s`.

The combined run passed 79 cases, including the factory library. A focused
rerun after adding an unrelated envelope and guarding empty change labels
passed 78 cases with the library excluded. Four real VST3 host cases passed
with the fixture enabled. The default build passed the other three and
skipped the fixture case. Two standalone socket clients verified discovery,
five events, pagination across a concurrent edit, and comparison with an
abandoned branch. This run used the tests preset's CycleV2 app with
`BUILD_TESTING` undefined for Main.cpp to enable the standalone entry point.
The command above uses the standard standalone preset.

## Size and responsibility review

GraphDocument grew from 226 to 271 lines. GraphCommandDispatcher went from
867 to 869 and owns only gesture lifecycle for this change. The journal store
owns retention and replay together so pruning cannot detach a lookup from
its frame. JournalDelta isolates traversal of private delta payloads.
PatchDiff moved out of the plug-in and no longer depends on host controls.
GraphSerializer retains the same parameter codec. NodeGraph adds friend
access for freezing editor trees and applying explanations. The canvas,
authoring service and automation router only delegate. NodeCanvas shrank by
five lines. No timeline, UI restore, host persistence, automation sampling,
DSP reporting or cross-session recovery belongs in this work.

## Limits

Session snapshots omit transport, MIDI performance, host values, hover,
selection, preview-only motion and uncommitted changes. Mesh and envelope
content compare as whole models. Groups and preset presentation use the
existing aggregate comparison rows. Complex event summaries are computed
from detached endpoints when requested, so large reads can occupy the
control thread. An expired cursor requires a new baseline. Historical host
recall requires ordinary saved bytes.

## Preset selection follow-up

The VST3 browser replaced the document like host recall, dropping the undo
stack. Keep the compiled preset in the existing document and exchange the
processor's associated control state at the same snapshot boundary on
load, undo and redo. Only actual host recall starts a new epoch. Exercise
this through the independent host fixture.

The real VST3 host selected 30-bmi after a divergent edit. It verified the
replacement event in the same epoch, then compared the complete provider
state on undo and redo. GraphDocument owns the reversible snapshot and
the processor exchanges controls under the existing publication lock.
The initial validated compile result is reused. GraphDocument is 288 lines
and the plug-in translation unit is 441 lines.
