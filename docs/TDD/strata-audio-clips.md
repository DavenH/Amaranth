# Strata audio clips

Use dedicated audio tracks. An empty track becomes audio on its first import.
Keep one immutable decoded asset per source path in a project, shared by clips,
undo and render snapshots. Store an external absolute path and file geometry
in the manifest. Reopen unavailable media as silent, visibly missing clips.
First delivery targets resident mono and stereo WAV and AIFF samples. Streaming,
library management, loop boundaries, fades and pitch shifting are outside this slice.

Store placements in beats and trims in integer source frames. Derive the beat
window again at tempo changes. Root note is metadata. Route UI and scripts
through the same validated transactions for import, gain, root note, trim,
split, move, independent duplicates and deletion. Preserve MIDI lane collisions.

Prepare shared output-rate buffers and sorted overlapping intervals off the
callback. Swap the schedule under the existing engine lock. Seek by interval,
sum intersecting spans before inserts, and use the same path for export.
No callback allocation, IO or sample conversion. Never overwrite source files
during export.

Partition connected overlaps into stable rows at refresh. Use the same bounds
for paint and hit testing. Source-aligned tiles reuse WaveformDensity across
moves, trims and copies. Build peak summaries and detail on a worker with bounded
tile memory. Use peaks during zoom and for shallow rows. Keep live history separate.

In the arrangement and clip editor, map detailed crossing density through
the track colour. Sparse values shift toward indigo. Peaks approach ivory on
Fold and dark ink on Mesa. Recolour the cached density tile on a tint or style
change. Keep peak summaries, step lanes and sample browser previews on their
single tint with varying opacity, even when they share an asset with a clip.

Verify undo, reopen, invalid ranges, stereo, sample rates, tempo, overlap, seeking,
transport loops and export. Exercise routed drops, selection, zoom and redraw while
playing. Compare with the budgets in strata-performance.md and document limitations.

## Verification

TestAudioClips covers drop routing, overlapping selection, peak refinement,
stereo summation, gain, cut continuity, undo, archive round trips, missing files,
mono resampling, loop wrap and a sample comparison between live and offline
rendering at different block sizes. The Release app opened a four-track
project referencing installed FL Studio 2026 recordings. Observed advancing
transport and nonzero channel meters with master muted.

Browser decoding and rate conversion run on a worker. Direct file imports,
project loading and device changes can still prepare audio synchronously
outside the audio callback.
Files must fit in memory, with a per-file limit of 10 minutes and 32 million
samples per channel. The manifest records paths and geometry, so moving a recording
requires restoring its path. A replacement with identical geometry is
accepted. See strata-performance.md for the interaction probe.

## Sample browser

Open Samples beside + Track or press B. Replace the lower editor temporarily
and keep the timeline full width. Use a searchable results list between
folder scopes and the selected waveform. Keep favorites and the chosen library
local to the user. Include external recordings already used by the project.
Use the installed FL Studio Packs folder when available. Do not copy its files.

Use JUCE directory iteration and virtual lists. Index paths in the background.
Decode only the selection on a separate worker. Superseded work cannot publish
a stale sound. Reuse AudioAsset and AudioPreview for recordings and density.
Cycle 2 ReferenceLibrary owns pitch analysis and reference edits specific to
Cycle. Strata needs a filesystem index and its existing audio clip loader.

Mix one prepared audition after live graph processing, independently of
master gain, transport, undo and export. Drop through the same transaction as
file imports. Support a source range without copying samples. Verify keyboard
routing, cancellation, folder changes, preview isolation, and exact placement.

Drive the browser cursor from the workspace display callback at the same
60 Hz target as the arrangement, including during stopped transport. Publish
cue segments on an independent output clock with device latency and no graph
delay. Keep the cursor through the final audible frame, reset it on replay
or stop, and repaint only its previous and current strips over cached tiles.
Keep scanning, decoding and tile publication on the browser timer.

### Browser verification

The browser tests exercise recursive folder scopes, natural sorting, saved
favorites, project files, search, keyboard selection, range insertion,
snapped placement and undo. The device callback test checks sample boundaries,
mono expansion, stop and separation from the render path.

The initial scan of FL Studio 2026 Packs found 3,150 WAV-named files and
11 results for 909. Checked Fold and Mesa including
980 × 660. A quiet audition of FX Holo Drone advanced the preview cursor
with the transport at beat zero. Closing the browser stopped the cue.

The browser now checks visible rows with the same JUCE format reader used
for playback. Cache types until refresh and keep all file access off the paint
path. Verify that the display name hides extensions and FL take suffixes, and
retain the original filename in the location bar. Checking the installed files
identified 2,975 Ogg Vorbis streams inside WAV containers, 175 ordinary WAVs
and 221 FLACs. Native Ogg and FLAC import follow the enabled JUCE codecs.

## Inline clip editing

Replace the properties dialog and read-only detail with a single editor on
selection. Keep the browser independent. Use a 42 px header with a cue button,
name, duration and compact start and end fields in smp. Leave 14 px on both
sides of the waveform. The lower strip holds a gain knob and 75 white keys
covering MIDI 0 through 127. Derive key length from key width. Show the pitch
name and explain on assignment that root is a tag and preserves playback pitch.

Keep the timeline start fixed. Dragging inside moves the source window with
constant duration. Each edge changes only that boundary. Use a minimum of
one sample, enlarged edge targets and opposite handles for very short windows.
Use the full source width for coarse travel, Option for one sample per pixel,
and direct entry for exact positions. A gain sweep spans 300 px with a finer
scale near unity, arrow keys and direct entry. Commit once per gesture through
setAudioClip. Preview through the existing cue path. Keep waveform tiles at
source amplitude during gain changes. Verify both themes, end stops, narrow
ranges, entry, undo, cue gain, and the existing browser and arrangement.

## Browser resource limits

Cancel superseded scans and filters cooperatively and invalidate their results
before waiting for workers. Check traversal even across non-audio entries.
Publish complete, immutable pages of 100,000 matches. Continue from the saved
iterator, keeping earlier results usable. Show progress and a Cancel action
in the existing browser header. Keep sorting, filtering, selection lookup
and disposal of large indexes off the message thread. Check stale queries,
page boundaries, directory changes, cancellation, rapid input and shutdown.

Reuse the selected recording and its prepared playback buffers for both drag
and keyboard insertion. Check source identity before reuse. Bound resident
decoded and resampled buffers together, counting each allocation once while
it is live. Check errors before publishing new audio and preserve existing
playback. Verify sharing, limits, release and recovery with small budgets,
then repeat the Release folder and long-source probes.

The shared limit is 1 GiB of float sample data for original and converted
buffers. Each allocation returns its bytes on final release. A pending edit
or project load holds rate conversions through schedule publication, including
asynchronous plugin loads. An over-budget edit rolls back and an over-budget
render fails before writing. Old and new projects can overlap during load.
The limit excludes the library index, waveform caches and plugin allocations.
