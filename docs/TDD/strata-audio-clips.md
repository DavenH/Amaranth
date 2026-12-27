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

Verify undo, reopen, invalid ranges, stereo, sample rates, tempo, overlap, seeking,
transport loops and export. Exercise routed drops, selection, zoom and redraw while
playing. Compare with the budgets in strata-performance.md and document limitations.
