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
