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
the closest handle before note resizing or movement. Only Pitch
offers endpoints on flat notes, insertion and whole-segment dragging.
Keep the group intact when editing one of its members. Returning a point
to its origin with Shift held preserves fractional pitch without a commit.
Test the same gestures with the toolbar visible and collapsed.

## Polyphonic expression

Reuse NoteExpression's source interval and quadratic segments for per-note
offsets. Length changes keep fractions, clip trims retain source time. Keep
CC automation and utilities distinct. Ordinary automation never implies voice
scope. Discover voice targets on the message thread via the existing VST3
state provider. Bind stable slots, refresh display names, retain unavailable
curves, and never fall back to writing shared parameters.

The prepared sequence allocates member channels and chases controls. Negotiated
poly-pressure keys 108–127 on the private instrument bus carry utility offsets. Only
opted-in processors consume these events. Use the existing MIDI queue, per-channel
control snapshots and timed events. Add offsets at the assigned constant
modulation source inside voice execution, leaving its host value untouched.

The fixed roll owns an expression panel using existing selection, automation
drawing/hit/drag mechanics, and commit. The active curve alone owns points.
Other curves can take focus. Link edits is opt-in. Capture affected curves on
press, update those curves only on drag, commit once on release. Clipboard
payloads live across projects. The previous state-provider visitor in
PluginEdits is replaced by the common Hosting request adapter.

### Controls and limits

E opens the lower panel. Select a parameter with +. Clicking the note name
chooses the primary voice from the selection. Click a secondary curve to
focus it. Shift-click extends a selection, Option-click selects a single
note. Focus includes matching targets on other voices. Compare uses only
the current target, One note shows its voice, Isolate shows one curve, and
All curves includes every selected voice. The divider adjusts panel height.

Click a curve to split it, double-click empty space to insert, drag a point
or a hollow grip, scroll a grip for sharpness, or right-click to remove a
point or reset a grip. Drag a box for multiple points. Cmd+C copies marked
points or the whole expression including pitch. Shift+Cmd+C copies one
curve. Cmd+V projects selected points at the ruler within the destination
note. Complete curves scale to the visible duration. Link edits applies
relative point changes across the selection.

Track CC is shared and uses the existing automation gestures, including
Shift-drag for point selection. Right-click the Track CC tab to choose an
overlapping controller. Paste addresses the existing region at the cursor.
Track automation stays outside the per-note expression clipboard payload.

The VST3 provider accepts the optional voiceTargets method on API 1.
An explicit amaranth.utility.v1 transport field enables the private bus.
Replies include slot, stable parameter ID and current title for assigned
voice constants. Stored targets 128–147 are utility slots 0–19. The event
value 64 means zero offset. The two ends reach -1 and +1 before adding
to the base and clamping. Other hosts do not enable this mapping.

Targets 1–119 are absolute MIDI CCs on member channels. The receiver must
handle those controllers independently. With 15 overlapping expressive
notes the next note falls back to the track channel. A released channel may
be reused during a release tail. Cycle 2 captures the final utility offsets
at note-off and the boundary in the channel event list. Only earlier utility
events reach that tail, including when reset and reuse share a sample. Keep
ordinary MIDI controllers live. Plug-ins without the negotiated transport
retain the utility data offline. Track and global controls are never used
as a fallback. Cycle 2 receives a two-semitone pitch wheel on each channel.

### Responsibility review

RealtimeGraphRenderer now shares the note, source and hard-stop end path
(856 to 828 lines). It owns voice lifetimes and records the release boundary
during ordered event dispatch. MidiControlState supplies fixed-size snapshots
and filters existing timed events without allocating on the audio thread.
MidiControlState owns channel state, ModulationSource owns offset evaluation,
and PatchControls alone classifies utility scope using the compiled graph.
Workspace (870 to 880 lines) retains binding and command callbacks. Its
header declares the existing automation adapter's new batch paste entry.
PresetMidiEditor (1042 to 1046 lines, header 310 to 314) owns event routing
and keeps the note selection during track edits. The panel separates target
and geometry decisions, rendering, gestures, and clipboard transfer in four
translation units. The existing TestWorkspace and TestPlayback fixtures
retain shared event and project setup. Separate future editor tests into a
dedicated fixture if further gesture families are added.

The hosted fixture connects a named source to a varying mesh dimension.
It checks a rename on the same slot and compares the rendered output for
neutral, different-channel and same-channel offsets. Strata tests cover
round trip, trims, chase, unsupported receivers, gesture cancellation,
linked changes, point and track paste, editor rebinding and both palettes.

## Pitch editing and playback follow-up

Use the same nearest-handle search for hover and press. At a shared boundary prefer the side under the pointer. In Pitch, drag
the last point in time using normal note resize limits and snap. Preserve
normalized curves and publish duration and pitch together. Restore the current
tool and selected IDs on same-clip refresh. Default to notes and velocity,
keep shared CC editing available in Expression and through the lane switch.
Distinguish selected notes, the active point and selection scale controls.

Track controllers must follow member-channel notes from attack through changes
and seek, except where the note supplies its own absolute CC. Keep utility
offsets independent. Cycle 2 accepts the 14-bit pitch wheel on each channel,
combines it with the existing oscillator glide buffer and keeps key tracking and
note-off identity stable.

RealtimeGraphRenderer advances existing
voice pitch spans at wheel events just as it does on legato transitions.
RealtimeMidiEventQueue preserves the two wheel bytes. No second oscillator
or glide path is needed. SequenceNode owns track CC inheritance and releases
pedals on previously used members. The UI reuses the editor's resize math
and keeps the live gesture and its rollback in NoteTools.

Pitch points have a 12 px acquisition radius in Pitch. Scale controls use
one percentage point per pixel across 199 px of relative drag. Shift gives
ten pixels per percentage point. Double-click restores the original factor.

## MIDI channel on hover

After 300 ms at rest over a note or pitch handle, show the playback channel
near the pointer. Keep toolbar tips immediate. Leaving the note or starting
an edit clears the hint.

SequenceNode records the assigned channel for each expressive event in its
live clip cache during schedule preparation. Recompute on cache hits because
a different placement can occupy a voice. Linked clips share event IDs, so
look up the placement first. Workspace labels independent voices and reports
when an expressive note uses the track channel because no voice was free.
Ordinary notes show just the track channel. Hover never schedules playback
or changes the saved note.

## Expression interaction and precision

Keep the note grid and expression plot as separate keyboard destinations.
Entering Expression or pressing the lane routes point deletion and nudging
there until the next grid press. Arrow keys move a marked group by 1% of
visible duration or utility range (Shift for 0.1%) or by one MIDI CC step.
Reuse the same constraints, linked edits and publication path as a drag.
Keep grab offset and choose the nearest point before insertion. A captured
point supplies its own readout. Apply sensitivity changes to new motion only.

Keep normal pitch framing when changing tools. Allow closer vertical zoom
for bends in Pitch. At compact heights give the plot additional room and an
explicit expansion control. Keep the current target visible, expose hidden
ones and anchor menus to the control. Check both themes and keyboard routing
after menu dismissal, undo, drag cancellation and fine adjustment.
