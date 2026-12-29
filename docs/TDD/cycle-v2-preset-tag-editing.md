# Cycle V2 preset tag editing

Status: Complete (2026-10-04).

## Design

`PresetPresentationCodec` owns tag encoding, and `PresetLibraryIndex` reads
metadata for search. A narrow `PresetTagStore` updates the `tags` property
in the existing preset JSON and writes it atomically. It preserves the graph,
preview, pattern reference, and unknown JSON properties. The expanded browser
offers Edit Tags for its selected card, normalizes comma-separated input,
saves it, and refreshes that record in both the expanded and sidebar indexes.
When the file is the loaded preset, `GraphCommandDispatcher` updates the current
document tags so a later preset save does not restore the old tags. The edit
does not change the graph revision or audio plan.

The curated taxonomy puts every shipped filename containing `sax` in Brass;
Kicker and Stomper are Bass. The tagging script and saved files must agree.

## Completion criteria

- The nine specified preset files and the tagging script agree on family tags.
- The expanded browser can edit and persist a selected preset's tags.
- Save preserves unrelated preset JSON and refreshes visible metadata/search.
- Focused semantic test, app build, UI check, architecture/style audit, commit.

## Verification and review

All seven current sax presets have Brass as their primary tag; Kicker and
Stomper have Bass. The five legacy files under `presets/old` do not have Cycle V2
presentation metadata and are not indexed by the browser. The tagging script
reports nine updated current presets.

The standalone-debug app and tests build. Focused browser and tag tests pass
198 assertions in 14 test cases. They cover tag persistence, preservation of
unrelated JSON fields, the nine saved taxonomy corrections, per-record search
refresh, and the loaded-document metadata command. A real Cycle V2 window
screenshot at `/tmp/cycle-v2-expanded-tag-edit.png` confirms the Edit Tags
button is visible and aligned beside Load Preset. The agent fixture opened
Kicker and the expanded browser successfully. `git diff --check` passes.

`PresetTagStore` owns on-disk normalization and atomic writes;
`PresetLibraryIndex` alone re-reads one changed record and rebuilds search
results. Both browsers consume index callbacks. `MainWindow` only routes the
changed file and tags to the workspace; the dispatcher owns the in-memory
metadata change. `NodeCanvas.cpp` remains a large existing orchestration file
(2,841 lines), but this change adds only a narrow command call and record
refresh forwarder. The architecture audit reports the same 21 existing size
triggers, with no new trigger.

## Distorted tag audit (2026-10-04)

The original `Distorted` filename regex also matched Crash, Noisy Flute, Noisy
Saw, Spank You, and Violence. It inferred audible distortion from names alone.
The curated factory list now contains Fuzz Bass, Fuzz Square, and both Thrash
Guitar presets. This keeps the tag specific to sounds whose fuzz/thrash
character is central. The other five retain their family and other trait tags.
The factory metadata test checks the exact Distorted set.

The shared chip cloud now requires every selected tag. Selecting Distorted
while Bass is still selected therefore narrows to Fuzz Bass, rather than adding
every bass preset to the results. The focused sidebar test checks four results
for Distorted alone and one result for Distorted plus Bass. The same shared
matcher is used by the pattern browser.

## Vocal tag audit (2026-10-04)

Satisfaction is Vocal and Sustained. The current Cycle 2 `i` preset is Vocal.
The older `eye` file lives only under `presets/old`, has no Cycle 2 presentation
metadata, and is not indexed by the current browser. The saved files and
curation script agree, and the factory metadata test covers both current files.
The same audit found ten saved Pluck or Sustained tags duplicated by the
curation rule. The rule now checks for an existing tag before adding it; all
current preset metadata is deduplicated. The test checks raw JSON tag arrays,
since the presentation reader silently deduplicates them.

## Metadata store rename (2026-10-05)

`PresetTagStore` became `PresetMetadataStore` when the same atomic JSON edit
boundary gained display-title persistence. The expanded browser and inline
sidebar now share `PresetMetadataEditor` for the tag prompt.

## Expanded browser revision

The popup replaces its static sidebar, tag prompt and footer with a scrollable
pack tree and grouped tag rows. Row clicks intersect with search, Favorites
and the selected pack subtree. The separate plus/minus hit area changes only
the highlighted record. The preset and pattern browsers share the tag
matcher. Keep low-frequency tags discoverable and retain zero-count tags
for the session. Never rewrite factory taxonomy just to shorten the list.

The index scans pack subdirectories on its worker, excluding archived and
fixture trees. Keep arbitrary recent-file locations shallow. Use relative
paths for duplicate precedence and slash-delimited pack ancestry. Filtering
and metadata publication remain linear in the catalog for fixed tree depth
and filter count. Pointer movement only repaints the sidebar. Verify nested
packs, combined filtering, persistent tag edits, selection, and colour previews.

The popup fits five columns and six full rows at 1180 by 760. The grid uses
the former detail panel space. Hover shows the card's metadata, single-click
selects it for tag edits, and double-click or Return opens it. Empty results
appear directly in the grid.

`PresetBrowserSidebar` owns the row layout, disclosure state, painting and
hit testing together so each action follows the row it displays.
`PresetBrowserPage` combines filters and routes selection. The shared
`PresetMetadataEditor` owns saving, refreshing and notifying the host.
The popup groups tags used by fewer than eight presets under More tags
when there are over twelve tags. The current factory catalog has eight sax
presets and eleven Distorted presets.

The standalone popup was opened and captured with 219 presets. Focused
browser and metadata tests cover the 30-card viewport, nested directories,
explicit pack metadata, intersections, tag writes and asynchronous colour
decoding. The Actions menu keeps Save, Rename and Move to Trash available
in the shared popup without a permanent footer. The plugin also has a Close
button since its embedded browser has no window controls.

## Pack management

Keep one logical pack per preset. Use the existing presetPresentation.pack
property and directory fallback. Never move files or change favorites keys.
The standalone app retains empty packs in Cycle settings. The plugin keeps
empty paths while its editor is open. Occupied paths live in preset metadata.
Factory and User are permanent roots. Create, assign, relocate a subtree,
rename and remove empty leaves through one pack service with one-step Undo.
Reject collisions, cycles and invalid names. Stage batch JSON edits off the
message thread before replacing originals. Retain unrelated JSON on both
edit and undo. Publish saved pack values to the popup index and the matching
standalone document without graph edits or audio work.

The grid sends the selected file and drag intent. The sidebar exposes pack
targets and filter state. The picker and editor own anchored UI only. Pointer
movement changes hover feedback without touching files. Commit scales with
affected file bytes and one catalog filter pass. The workspace rail now
opens the popup directly and no longer owns a separate preset index.
Delete the assumption that all pack paths require a populated preset.
Test persistence, undo, empty paths, nested changes, conflicts, load/save,
menu and drop routing. Verify the popup at native display resolution.

### Implementation review

PresetPacks (238 lines) keeps validation, path changes, catalog storage and
the one-step inverse together. PresetMetadataStore stages the files, checks
for conflicts and attempts to restore earlier replacements if one fails.
PresetPackMenu (310 lines) owns the anchored picker and its forms. They
share focus, target, placement and dismissal, with all edits delegated to
PresetPacks. The page updates results, selection and status after completion.

NodeCanvas.h grew by one line to 495. Its forwarding method follows the
existing title and tag commands. MainWindow checks the saved file against
the active document. GraphCommandDispatcher grew by five lines to 867.
It synchronizes the
saved presentation field without invalidating the graph or clearing other
unsaved work. Pack policy, file operations and UI state stay outside both.

The standalone popup was checked at the display's native 2x scale. Browser
tests exercise the folder affordance, creation, drag target and undo with
temporary files. Service tests cover nested relocation, invalid moves,
preservation of tags and unknown fields, conflicting saves and UTF-8 names.
