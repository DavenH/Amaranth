# Strata piano tools

Strata uses the fixed-clip PresetMidiEditor. Keep note creation, selection,
ruler seeking, clipboard beat conversion, audition and commit there. Enable the
new tools for Strata note clips only. Leave Cycle's budget and CC editor intact.

- Store optional normalized pitch curves on each note. Keep source
  timing through clip trims. Evaluate the same curve for drawing and playback.
  Prepare wheel samples off the audio thread. Give overlapping expression notes
  independent channels, chase on seek and centre on release. Match the receiver's
  bend range (Cycle defaults to two semitones).
- Replace workspace-owned note clipboard with app lifetime. Keep clip copying,
  fresh event IDs, fixed clip limits and tempo conversion.
- Draw by default, Shift to extend selection, V for marquee, B for pitch,
  R for brush. Escape restores Draw. Hide tools below 240 px. Use the same
  pitch and time mapping for hit tests and drawing. No copy/paste buttons.
- Drag from original note values. Group edits scale selected notes around the
  first onset, length keeps starts fixed. Brush uses strongest contact once
  per stroke. Publish once on release through the existing setNotes command.
- Check project round trip, chords, chase, gestures, compact layout, shortcuts,
  clipboard, undo and full app build. Remove the old per-workspace clipboard.

## Implementation and verification

The 34 px strip collapses below 240 px high or 550 px wide. NoteTools owns
gesture state and selection baselines. NoteToolsView owns layout, painting
and shared hit geometry. PresetMidiEditor keeps focus, existing gestures,
viewport and commit. The note tools use fixed-clip mode and skip CC-only rolls.
Group updates visit the selection. A brush stroke visits the visible candidates
after a bounds check and keeps original velocities only for touched notes.
The editor rebuilds chord offsets at commit, outside live drags.

NoteExpression owns interpolation. Project validates and persists the optional
shape. SequenceNode schedules member channels off the callback and restores
held notes and wheel positions from checkpoints. The main track channel handles
unshaped notes and overflow after 15 simultaneous shaped notes. A receiver
must support independent channel bends and match the chosen wheel range.

Run the Strata tests with [expression] for cross-project copy, undo, archive,
trim, scheduling, gestures and compact mode. DAW_ROLL_REVIEW accepts a folder
for Fold and Mesa snapshots at both heights. The shared editor and its view
remain large, so new tool policy, gesture state and rendering live separately.

## Unified Pitch revision

Replace separate Bend and Slide modes with Pitch (B). Store one ordered
curve including editable endpoint pitches and the outgoing ControlBend at
each knot. Shift snaps pitch only. Reuse the automation segment path, grip,
hit testing, curvature and sharpness gestures, marker style and subdivision.
Preserve old projects by converting the previous smooth curves at import.
Use the same contour for the full note bar, hover, selection, brush, preview
and playback. Keep controls hidden until hover or drag. Verify shape edits,
cancellation, wheel changes, serialization, old data, snapshots and compact mode.

NoteToolsPitch owns note-local hit resolution, endpoint constraints and
pitch snapping. The automation and pitch adapters share the drag threshold,
sharpness wheel filter, grip geometry, segment interpolation, path, markers
and subdivision. A pitch drag captures one expression and publishes once.
The old slide state survives only in the project reader. It approximates
the earlier smoothstep shapes with editable quadratic segments, checking
quarter points to a tolerance of 0.002 semitones before subdivision.
The combined slide and bend fixture checks 1,001 positions against the
earlier contour. No changes to the MIDI channel allocator are needed.

Draw and Select reuse Pitch gestures on visible points and grips. Resolve
points before grips and both before note resizing or movement. Only Pitch
offers endpoints on flat notes, insertion and whole-segment dragging.
Keep the group intact when editing one of its members. Returning a point
to its origin with Shift held preserves fractional pitch without a commit.
Test the same gestures with the toolbar visible and collapsed.
