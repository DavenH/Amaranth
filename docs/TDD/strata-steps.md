# Strata Steps

Steps is a per-track view of a selected MIDI clip. Workspace owns selection,
transport, editor visibility and commands. Use the same source notes as the
roll, with one bar of sixteenths per page and the kit map in Project. Preserve
unmapped, off-grid and trimmed notes. Stage a gesture locally and publish one
setNotes on release through the linked clip and undo path. No second pattern
store, scheduler or document format.

Track mute and solo masks filter scheduled kit notes. Share swing between
linked clips and warp note time only during schedule preparation. Leave CCs
and the source grid untouched. A track entering Steps without an instrument
gets an internal one-shot kit in the normal instrument position. Keep its
sound when returning to the roll. A hosted instrument takes precedence.
Generate voices at preparation, mix preallocated samples on the audio thread.

Verify switching clips and views, linked edits and detachment, undo, paging,
trim offsets, velocity and paint gestures, scheduling, audio and archive
recovery. Inspect Fold and Mesa at dock size including the inactive pad grain.

Keep Duplicate and Make Unique in the arrangement clip menu and keyboard
shortcuts. Reserve the Steps header for the view switch, clip name and timing.
Only show page controls and a bar count for patterns longer than one bar.

## Timing and samples

Apply Humanize after swing during schedule preparation. Index a deterministic
Gaussian draw by pattern seed, MIDI pitch and source sixteenth. Scale by the
chosen standard deviation in ms. Keep events inside the clip, preserve their
duration where possible and share timing across linked placements. Verify
simultaneous hits, stable draws after unrelated edits, reroll, undo and reload.

Store each custom sample as a kitSample child of the track, referencing a file
and source frame window like an audio clip. Reuse the browser, AudioAsset and
AudioPreview. Prepare rate conversions before publishing to StudioKit. Swap
changed buffers under the engine lock without replacing the live graph.
Hosted instruments retain ownership of their sounds. Test playback, undo,
missing files, archive recovery and both themes. No separate browser or decoder.
