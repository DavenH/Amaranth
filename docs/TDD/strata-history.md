# Strata project history

In Progress. Project identity, local snapshot storage, named versions,
variations, automatic and manual recovery, MIDI note review,
the local score edit journal, history tree, isolated audition and explicit
export are implemented. MIDI transfer, conflict resolution and audition are
available through commands and native review. Cycle 2 provides semantic
state reports. Strata captures hosted edits for in-process plug-ins.
Isolated processor edits and detailed plug-in comparisons remain open.

## Capture and recall

Session owns live capture on the existing control thread. Engine reads each
loaded processor once and leaves unavailable processors' saved bytes intact.
Freeze the manifest as text and own the binary blocks before writing. A copied
ValueTree can still share nested note arrays and objects. Keep decoded media,
processors and tree handles out of snapshots. Capture walks document and state bytes once with
logarithmic map insertion per captured slot. Playback and gesture updates
do no snapshot work.

Keep the version 1 ZIP and slot paths. In the manifest only, use the reserved
slot property `state` for a SHA-256 reference to its binary entry. Old readers
already discard this field and read the same entries, so their next save
naturally drops the references. Legacy files without references are readable
but unverifiable. A declared block must exist and match, including zero-byte
captures. Fail before publishing the replacement project. Keep the existing
temporary-file replacement and enforce reader size limits before writing.
Remove the old direct live-tree archive writer. Verify nested edits after
capture, unavailable plug-ins, missing and substituted bytes and legacy reads.

This proves byte integrity against accidental loss, not successful capture
inside a plug-in or audible equivalence. Report pending and failed writes
separately from retained and missing plug-in bytes. A missing
external recording can still prevent recall.

The Strata playback suite covers capture isolation, tampered and absent
blocks, empty captures, older projects and unavailable instruments. Verification
does not cover corrupt manifests that lose the reference itself. Protecting
the local manifest is handled by the revision store.

## Architecture and remaining work

1. Give projects a lineage and events IDs within their pattern or automation
   owner. Preserve IDs through edit, undo and branching. Migrate linked copies
   once per track and pattern after validating equality. Independent imports
   remap IDs and routing together. Never infer identity from note position.
2. Store immutable manifests referencing deduplicated blocks and collected
   recordings. Write objects before revisions and atomically advance a
   variation only after verification. Keep named versions pinned. Separate
   automatic recovery retention from save and undo. Restore by creating a
   new head after protecting current work. Test interrupted writes and missing
   assets before offering restore. Keep portable .amr export.
3. Index only committed snapshots for browsing. Resolve linked placements,
   shared instruments, outputs, effects, automation and media as a dependency
   set. Default imports to independent copies. Pin any explicit links.
4. Compare by identity against a common ancestor. Report changes once per
   owner and enumerate affected placements. Bind optional semantic reports to
   exact state digest, plug-in identity and schema. Cycle v2 owns interpreting
   its patch graph, assignments and host parameter values. Strata must not
   parse a VST3 wrapper or assume a parameter list is complete. Unknown schemas
   fall back to whole state. Keep complete bytes authoritative.
5. Preview isolated proposals. Apply validated choices through Session as one
   undo transaction with a recovery revision. Record accepted source deltas,
   scope and destination so a partial transfer cannot consume unrelated work.
   Require an explicit choice when both sides changed an opaque state. Allow
   per-field imports only through a provider supporting validated recomposition.

## History interaction

Keep the variation beside the project title. Use the full workspace for
edit history. For a direct version comparison, keep the arrangement above
the lower editor split, with a compact pattern list on
the left, affected musical material taking the remaining width and actions
along the bottom. Align bar marks and notes to one grid. Browsing never
switches the active variation. Separate choosing a row from including it.
Show linked scope beside the selection, preserve the source on transfer and
keep undo visible. At narrow widths stack detail below the list.

Keep Main (or the active variation), Overlay and New in fixed left, centre
and right positions. Carry blue outlines and solid mint marks into the
editors and align parameter values and differences under those positions.
Retain the chosen view across rows. Keep optional explanations in concise
tooltips. Keep transfer scope and consequences visible.

Use one viewport with an overview strip and previous and next change
navigation for long MIDI sequences. Show short fills whole. Start with a
64-note display budget across both sides, counting shared notes once.
Trim unchanged context before splitting dense passages. Keep every change
reachable and keep transfer selection independent of navigation.

## Event identity

Implemented in the project, command and fixed-clip editor paths. Event keys
are local to their owner, so a detached clip can retain local keys while
subsequent edits evolve independently. Generate new keys on note paste.
Migration checks linked payloads before assigning keys to the shared array.
Only a resave persists the first migration. Validation checks uniqueness in
expected linear time per validated lane.

### Verification

Cover both indexed edits and the piano roll's visible lane replacements.
Carry identities through the editor round trip and preserve offscreen events.
An unlabelled replacement cannot establish continuity from pitch or index.
Test coincident notes, linked edits, detach, undo, legacy migration and
save/reopen. Keep existing scripting commands usable.

## Local revision storage

Use a local library keyed by project lineage, separate from portable
ZIP saves. Explicit history commands capture on the session control thread.
Keep ordinary saves independent. Source bytes are collected for audio clips
and kit samples. Preserve existing archive decoding, migration, validation
and preparation for both recall paths. Store manifests, state blocks and
recordings by digest. Resolve only validated object names inside the library.
History metadata is committed last by temporary replacement under a per-project
writer lock. Treat unreferenced objects after an interruption as harmless.
Never publish a partial restore or advance a head on failed preparation.

An explicit version pins a snapshot. Creating a variation checkpoints the
current work and starts at the same snapshot. Switching checkpoints the
departing variation. Restoring records a recovery point and appends a new
revision referencing the requested snapshot. Keep the active file association
and mark recalled work unsaved. Test restart, reuse, collisions, corrupt data,
missing sources, branch isolation, and restoration of displaced edits.

## Variation selector

Use the existing 30-point toolbar row. Reserve 112 points after the title
when the gap before transport allows the selector and a six-point gap.
Keep transport fixed and the undo pair together. Fall back to File at narrow
widths. A single menu offers creation, switching, named versions and recovery
points. Follow the existing themed rename prompt and reject stale callbacks
after project changes. Verify both palettes, narrow and wide positions,
keyboard dismissal, recovery and normal file save after a switch.

## Recovery without an archive

The File menu can list local projects and reopen the active variation
as an unsaved document. Store the active revision separately from the
last checkpoint because a switch protects the departing state last.
Read only history metadata for discovery. Do not
load plug-ins or media until the user selects a project. Unreadable indexes
are reported separately and must never be replaced by an empty history.
Explicit checkpoints protect user-initiated history operations. Automatic
recovery points are also available from the same menus.

## Read-only note review

Compare explicit stored revisions to the live score by event ID. Read the
verified manifest without preparing plug-ins or decoding audio. Match clips
by their persistent IDs and group shared source patterns with the same two
owners. Use source beats for pattern review so trims and placement changes
do not masquerade as note edits. Include newly added and removed clips.

Use a read-only lower editor with a scrollable list of changed patterns,
three fixed view controls, a source-bar ruler and passage navigation. Keep
shared notes neutral and align old and incoming marks on one grid. Group
adjacent changed bars and include quiet neighbours within the 64-mark
budget. Split even a single dense chord if needed. Keep both versions of
a velocity edit legible. Close the review on live edits and restore the
existing editor on Escape. Leave selection, transport and undo intact.

Use the shared piano roll pitch geometry and VectorKeyPainter for the
read-only keyboard. Reserve the editor's 80-point key strip at the left of
the grid. Align the overview and bar ruler with the start of the note lanes.
Keep one row per semitone, including silent pitches, across the union of
both sides. Fit at least one octave, add lanes to respect the editor's
22-point zoom limit and clamp to MIDI 0–127. Only black
keys receive darker lanes. Omit pitch tints so colour still identifies
the two sides. Fill the pitch lane with at most 1.5 points of padding per
edge. In Overlay, split the lane only where Main and New notes overlap
in time at the same pitch. Keep Main above New and use the same bounds
for hover hints. Use the editor's rounded note faces, fine edges and
fit-tested pitch names. Give changed velocities priority over pitch names.
Keep shared fills muted, Main outlined and New filled. Keep the controls,
passage budget and review gestures intact.

The first viewer compares two score states. Overlay is a combined view of
the same pair. It does not infer conflicts or resolve ancestry. Use the
arrangement order, followed by incoming-only clips. Show up to four bars
whole if they fit. Limit longer passages to eight adjacent changed bars
plus up to one neighbouring bar on either side. Keep all source bars in
the overview. Building the comparison sorts marks per changed pattern
on demand. The grid draws only the active passage.

The history UI tests open the real File submenu at both theme settings,
navigate, change patterns, resize, dismiss, and verify that undo still
reaches the previous edit. Check that a live command invalidates the review.
Set `STRATA_REVIEW` to an absolute PNG path for a pair of native snapshots.

## Current priorities

1. Implemented automatic recovery for desktop projects, including unsaved work.
   Keep explicit versions, saved files, variation heads and undo independent.
2. Implemented play-by-play review of the active variation and saved branches.
   Reuse the comparison widgets to inspect one edit,
   compare arbitrary endpoints and scrub without changing the live project.
   Group a drag or batch as one edit. Keep navigation independent of the
   undo cursor and test a new edit after undo. Selective retrieval belongs
   with the same dependency and conflict checks as variation transfers.
3. Implemented selective MIDI transfer in the history and saved comparison views.
4. Capture Cycle 2 provider reports with saved revisions, including the
   isolated host path. Expose detached comparisons and retain whole-state
   fallback for unavailable providers or incompatible schemas.

### Current-project edit journal

Record the accepted score mutations in Session::apply, after validation
and audio preparation, before publication. Use the same boundary for undo
and redo. The roll and mixer already commit on release. A batch has one
outer transaction. Drop rejected edits and transactions with no score
mutations. Leave previews, transport, selection, raw processor changes,
automatic recovery and file saves out of the journal.

Start with one detached score from describe, excluding decoded audio and
plug-in bytes. Capture only changed properties and inserted subtrees,
with ordered child insertions, removals and moves. Tree positions refer
only to the immediately preceding state. Keep event IDs authoritative
when comparing scores. Keep disk access off the edit and audio paths.

Keep a keyframe every 32 transactions, sooner after a MiB of changes.
Share frozen property arrays when building a frame. Start reads from the
nearest preceding keyframe or a closer cached result. Never replay more
than 31 transactions. Retain details for 30 distinct local editing dates
per variation, compact older days to their final state and bound changes
and frames to an estimated 32 MiB plus the base. Always retain the newest
transaction and its before state. Remove the former 256-entry limit.
Named versions and automatic recovery keep independent retention rules.

Store a verified, atomically replaced journal per project ID and variation
in the local library. Flush at saves, history boundaries, idle recovery and
orderly shutdown. Never add private edits to ordinary archives. Refuse to
overwrite corrupt or concurrently advanced history. Validate all recorded
paths before replay. A different opened score starts a fresh frame in
the same history, never an implicit change to the opened file. Keep the
abandoned endpoint on a new edit after undo. Promote retained scores as
new variations through Session and normal project validation. Persist the
source edit ID and parent checkpoint in the new revision. Use exact retained processor state for the matching slot and digest.
When state is absent, require explicit opt-in
to reuse state from the same slot, type and plug-in in the current score.

Expose metadata, detached endpoint scores and MIDI comparisons by stable
ID. A read copies the base node structure, replays retained changes with
frozen event arrays and detaches the final score. Linked lane changes
share one frozen copy of the event array per publication.
Never replay commands or touch live undo, selection, playback or dirty
state. Compare using NoteComparison. Reject expired IDs. Verify structural
and linked edits, nested arrays, failed batches, no-ops, branching,
retention and project boundaries before wiring the timeline UI.

### Explicit export

Export one project into a new library folder on request. Include the
current score, all retained revision records, their referenced objects
and each variation's journal. Verify objects as they are copied, stage
beside the requested destination and publish the complete folder at once.
Preserve IDs for reopening. Never include another project or unattached
objects, merge into an existing folder or advance the live version list.
Journal-only audio paths can still depend on external files.

### Automatic recovery

Use the existing workspace timer on the message thread. Wait for
15 seconds of quiet and leave a minute between attempts. Defer while
playing, loading or dragging. Capture plug-in state only on the control
thread. Preserve unavailable slots' retained bytes, surface missing state,
and reject failed helpers. An open editor can change state outside the
command stream, so check it periodically and suppress identical snapshots.

Reuse ProjectSnapshot to freeze the score and own the state blocks. Pass
file metadata to a single writer for media collection, verification and
atomic publication. A writer owns its detached data through shutdown.
Check the observed history generation before committing so an older
capture cannot roll back a manual switch. Report failures and retry.
A failed capture must leave the previous recovery point available.

Keep up to 12 automatic points per lineage within 512 MiB of unique
score and state objects. Always keep the newest complete snapshot and
protect sources of explicit restores outside that budget. Isolate
automatic objects for safe reclamation after index publication. Retain
shared media because an archive may reference its managed path. Use the
existing recovery menu and history commands. Test rapid edits, playback
deferral, failure, restart, retention, restore, pinning and stale writes.

### Docked edit history

Reserve a third 30-point toolbar cell after Redo. Keep the pitch offset
visible and move its label and units into the tooltip.
Toggle with Shift Command H. Use the existing editor dock below the
arrangement. Preserve the splitter and the live editor underneath. Dismiss
on Escape, Close or opening another project. Opening starts on After
with the latest effective edit and its predecessor, even if a checkpoint
was saved between transactions. Browsing must not issue editing commands.

The tree joins inspectEditHistory (active variation only) with inspectHistory
(manual revisions). Keep recovery snapshots in recovery. Skip neutral
journal transactions in a single forward pass over deltas at review open.
Preserve all journal IDs for recall. Do not materialize a score per edit.
Reject redundant mixer resets before they enter undo. Compare saved
versions to their parent versions. Give each variation a named lane even
before its first edit. Use the active journal baseline for its starting
point. Fork at sourceEdit when retained or at the recorded parent and
give lanes subtle background tints and right-aligned names. Label retained
tips by cause (Undone edit or Prior score) and number them within each
cause. Keep reload tips hidden until Prior scores is enabled. Skip hidden
tips in navigation, comparisons and the time strip without dropping their
journal IDs. Preserve deliberate variations and undo branches.
Show both endpoint summaries and compact rounded ages. Right-align ages
in muted text in the tree and the history menus. A keyframe alone is not
a user checkpoint.
Retain the two endpoints in checkpoint mode.
Collapse four or more consecutive changes to one property of one stable
element. Linked note and automation edits use the pattern ID. Placement
edits use the clip ID. Infer the same identity across storage keyframes
during the cached review pass without changing the journal format. Keep
fork sources, retained tips, undo, redo, loads and versions accessible.
Show the count just right of the normal icon, inside the same lane and
hit target. Compare the score before the run with its last score. Expand
in place to inspect individual edits, keeping exact IDs for pinning,
audition and recall. Keep all dates in the activity strip. Test hundreds
of edits across linked clips and distinct tracks, then revisit variations,
audition, filter, restore a checkpoint and verify the working score.
Use at least 34 points per event and 28 per lane in a scrollable viewport.
Keep nodes evenly spaced. Draw a fixed 20-point time strip below the tree,
from the earliest to the latest dated point in the filter. Count events
in four-point bins on layout. Hover connects a node to its exact time
without loading scores or changing selection. Keep undated baselines off
the strip. Draw a centred 16-point edit icon inside each 32 by 30 target,
including the selected comparison marks. Use operation and single-property
metadata for keys, knobs, sliders, automation, clip moves and undo or redo.
Distinguish mute, solo, effect bypass and loaded scores in the edit tree.
Draw both clip placements on a common beat scale. Use a pencil
for mixed or unknown edits. Keep checkpoint shapes distinct.
Group the filter and navigation on the tree canvas.
Put close at the opposite corner. Use 30 by 28 point controls with a
centred 20-point icon canvas, 5 and 4 point margins, and 14 to 16 points
of live ink. Keep the pin distinct from the mirrored navigation chevrons
and the diagonal cross. Give Before and After equal width above the
comparison. Keep Overlay only for the File menu’s MIDI comparison.
In history, 1 and 2 choose the displayed and auditioned side. Moving a
marker selects that side.
Reserve 24 points above the first row for the Branch and Restore icons.
Keep the icons above the selected endpoint while scrolling, including
for a pinned Before. Hide Restore for the live edit. Confirm the side,
source, active variation and undo reset. Reject stale confirmations.
Restore the entire score to the active variation or branch into a new
one, preserving the departing state through the same Session checkpoint
path as the menu.
Saved versions carry their own plug-in state. For journal targets with
plug-ins, request explicit consent to reuse current matching state.
Keep individual change selection independent of these whole-score actions.
Match endpoint shapes to their tabs. Keep a stable changes sidebar,
including for one item. Browse consecutive edits by default. Pin Before
explicitly or by Shift-clicking or dragging it. Keep the two markers
distinct whenever there are multiple points. Use the existing NoteReview
renderer and NoteComparison for both version and edit
comparisons. Resolve only changed endpoints by ID, cache the current pair
and clear the previous display if either score is unavailable.

Refresh the open tree after committed edits, undo, redo and version changes.
Follow the latest edit, retaining the checkpoint filter and a pinned Before
by ID while available. Return from audition to live playback on an edit.
Keep the File comparison tied to the score revision it opened on.
Edits and saved revisions are separate ordered streams interleaved by
creation time. Left and right step through
events, up and down select the nearest event in the adjacent lane. Hold
Shift to move Before. A fresh project has a selectable baseline. Test both
palettes at 980 and 1392 points, history beyond the viewport, checkpoint
filtering, live updates and preservation of undo. Set STRATA_TREE to
an absolute PNG path for native workspace captures.

### Comparing score edits

Match detached score nodes by identity. Compare the actual endpoints,
including defaults for previously unset controls. Combine read-only
setting changes with the existing linked MIDI comparisons in a single
list. Name the track and control in the sidebar. Show which clip placements
share edits. Keep the two values aligned below their tabs.
Use the mixer gain dial and the shared fader thumb, with no listeners
or editable controls. Draw automation with the arrangement preview on
a shared time scale and resolve channel references in each score. Keep
comparison and audition independent from the undo cursor. Verify a
first gain drag, mixed edits, branch navigation, keyboard switching
and empty results. Do not infer parameters from opaque plug-in state.

### History audition

Keep browsing silent until the headphones control is enabled. Let Before
and After select the sounding side. Follow the marker moved, initially
After. Use Space and the existing transport. Show the sounding side
while enabled and return to live playback on dismissal or failure.

Prepare a detached project and Engine on the control thread. Recall
verified versions with their own state. Journal points can borrow state
from matching live slots into isolated instances. Reject missing sources.
Keep the live loop in beats and use the selected score's tempo. Transfer
play state and render beat at the block boundary. Keep the last two
graphs for A/B switches. Reuse an inactive journal graph only after
matching track routing, ordered slots and captured state. Rebind native
edges and refresh schedules off the audio thread. Rebuild for saved
versions, incompatible state and hosted parameter automation. Keep
the clip layer on existing arrangement lanes aligned with the sounding
score. Drawing a detached clip must never edit a hidden live placement.
Cancel superseded loads, release graphs away
from the callback and never install preview trees into the document.
Stop audition on revision change, replacement or hiding the review.

Throttle pointer scrubbing to one request every 80 ms and resolve the
final marker immediately on release. Keep the transport tempo and pitch
read-only during audition. Map the audible beat through each side's clip
placements and trim offsets to draw the cursor in the active passage.

The playback suite checks output across loops, seeks, pauses, device
changes, cached switches, failed loads and return. A hosted test instrument
checks MIDI chase, independent state and cancellation. Workspace coverage
exercises both palettes and preservation of selection, journal and undo.
Large recordings can still take time to decode on the control thread.
Switches seek the destination graph without crossfading processor tails.

### Selective MIDI retrieval

Prepare a proposal for one MIDI pattern from two explicit history points.
Apply the difference from the first to the second against the current score.
Reversing the pair retrieves a removed passage. Allow restoring a selected
set of events directly from a point. Keep placement trim, offset, tempo,
other lanes and routing local. Use clip and track identity to locate the
owner and enumerate every linked destination before accepting a change.

Match events by ID in pattern time. Merge beat, duration, pitch and velocity
independently. Treat omitted velocity as 100. A delete against an edit or
different additions with the same ID need a whole-note decision. Reject
unknown selections and stale decisions. Coalesce identical changes. Index
each array once and preserve destination order followed by source additions.

Bind one immutable proposal to a session revision. Expose detached notes,
conflicts, accepted fields and placement scope for review. Audition only
resolved proposals through the existing detached history engine. Reject
stale requests and require acknowledgement of linked destinations. Save
a recovery checkpoint and the resulting revision with explicit provenance
in one publication. Apply through normal validation and undo as a single
transaction. Never advance the source branch. No writes during preview.

For automatic branch comparisons walk the two parent chains to a common
revision, stopping at a journal fork whose recorded parent may be a
displaced score. Replay only accepted fields from matching source ancestry
and destination placement, in destination revision order. Store accepted
values in the resulting revision so later source edits can advance a field
without consuming any other note. Explicit endpoints always win.

A beat range uses pattern coordinates and includes a move if either onset
is in the half-open interval. Keep whole notes. To retrieve a deleted clip,
create an independent placement on the original or explicitly chosen MIDI
track. Carry the selected notes, name, trim and timing settings. Validate
overlap before offering a proposal. Leave plug-ins, automation and routing
alone. Do not link the new clip to a source pattern.

Verify audition with a hosted probe and isolate its current state. Test
repeated partial merges, undo, competing writers, missing lineage, a failed
publication and sparse changes in a long pattern. The UI study keeps the
two-way browser intact and adds Main, Overlay and Result only during transfer.

### Native transfer view

Open Retrieve on the selected MIDI row in the history dock or saved
comparison. Use the selected side as the incoming endpoint and the other
as the base. When the selected side is the current journal tip, offer the
opposite endpoint. Direct comparisons to another variation use ancestry.
Same-variation snapshots restore chosen events. An absent live clip can
return as an independent copy when its original placement is available.

Keep NoteReview's roll, passage navigation, keyboard, linked indicator
and note painting. Show Main (or active variation), Overlay and Result in
fixed thirds. Use font weight for the selected tab. Keep check targets
centred under changed onsets, address them by event ID across pages and
offer individual decisions on conflicting notes and in one bottom bar.
The link tooltip lists the live placement bars. Apply is the only commit.
Stop preview on dismissal or invalidation and return to the same browser.

### State provider 1.0

Expose the [public state protocol](../../sdk/state-provider/README.md) on
Cycle 2's VST3 processor. No Cycle 1 counterpart exists. Keep a JUCE-independent
header, independent schema IDs, and a single VST3 adapter. Cycle's existing
processor owns capture. Extract the version 1 snapshot and assignment codec
from its save and restore methods. Resolve assignments with PatchControls,
validate with GraphSerializer and GraphCompiler, and keep normal recall
compatible. Never interpret the host wrapper.

Use a single change walk for comparing and composing detached snapshots.
Work on the control thread scales with the two saved graphs and their validation,
with no new audio-block or gesture work. Exercise actual VST3 discovery without
an editor, independent third-party host compilation, saved versus live captures,
selective composition, failed dependencies, incompatible versions and unchanged
live state. Keep host storage, apply, isolation forwarding, UI and Cycle document
history for separate work.

The processor keeps one saved capture. StateProvider owns VST3 discovery,
lifetime and transport. PatchState owns the snapshot schema and checks.
PatchDiff keeps the two directions of each change together in one traversal,
so composing a subset cannot diverge from the IDs offered by comparison.
It builds ordered indexes per collection and clones one candidate for
composition. Graph validation and compilation remain in Cycle. The host
contract test uses only the public header and the actual JUCE VST3 runtime.
The factory test replays complete selections between consecutive presets.

## Reopen and hosted edits

An ordinary Open resumes undo and redo at the matching local journal
tip. Stop at an unmatched load, compacted day or unavailable endpoint.
Preserve JUCE incremental transactions for live score edits. Validate detached
scores before fallback travel and preserve matching processors for mixer
edits. Show the next operation and owner on each toolbar action. Explicit
version restores retain their reset boundary.

Capture a hosted edit at the program command, parameter gesture end or
processor dirty notification. The audio callback may only flag pending work.
Keep exact before/after state outside score JSON and ordinary project files.
Use the existing journal for ordering, branching and labels. Validate saved
state identity before applying to a slot. Never manufacture historical
settings for legacy entries. Cycle preset selection belongs to the existing
document undo transaction, including host assignments, values and title.
Host state restoration remains a document reset.

EditJournal reconstructs the logical stacks once on Open. A divergent
load records its matching source ID if the last 64 earlier entries include
the saved score. Ignore variation spelling and build provenance during
matching. JUCE owns new edits. At the boundary Session holds the exact
tree referenced by outstanding live redo actions until the user returns
to it or branches. Retained travel rebuilds and validates a detached
endpoint, publishes a keyframe and refreshes the engine. Structural
changes reload routing. Missing plug-in state prevents unsafe travel.

PluginEdits observes in-process editor notifications. Only an atomic flag
and parameter index cross the audio boundary. Strata consumes notifications
on its UI timer and before commands. This coalesces bursts between polls.
The local journal counts encoded pairs toward its budget and omits the
pair above 24 MiB raw. Public score data carries the setting label and
digest. The provider can name a Cycle edit or preset. A normal archive
retains its existing current state bytes. Earlier unobserved changes,
isolated editor activity and changes without notifications remain gaps.

Verification used a copied archive and private journal with three later
unsaved edits. The saved endpoint resumed at Solo. Two undos cleared solo
and restored the lead gain from −4.25 dB to −2.5 dB. Redo restored both.
The in-process VST3 test verified a Cycle parameter before and after
reopening. Each of the six Amaranth effects restored its parameter list
on program undo and redo. Workspace delegates descriptions to Session
and keeps toolbar layout unchanged.

## History cursor

Draw authored edits once. Undo and redo move the current marker across
the existing points, keeping future edits on the same lane until a new
edit forks from the cursor. Draw the entire abandoned suffix on a separate
lane. Compare a fork's first edit against its actual parent. The journal
keeps chronological events for replay, persistent redo and stable external
IDs. Resolve navigation targets using the same stack links as Open.
