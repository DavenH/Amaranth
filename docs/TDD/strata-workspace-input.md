# Strata menus, keys and shortcuts

Workspace owns Fold and Mesa colours. Apply them on each theme change and
pass the workspace look and feel to detached JUCE menus. Combo boxes inherit
the same style. Keep native menus under macOS control.

The shared MIDI editor draws seven equal white keys per octave. Keep black
keys and note events on the chromatic grid. Remove the neighbour-dependent
white key extensions. Carry the pitch stripe under the rounded tips in
both palettes. Check rendered seams at fractional row heights.

Share the mixer thumb with the vertical automation fader. Replace the idle
30 Hz poll with the cursor's display frames and clip-local audible time.
Preserve fractional curve values for presentation. Keep MIDI output and
recording quantized and retain the render clock for the active touch timer.
Check movement between adjacent MIDI values and touch ownership during playback.

Workspace owns project transport regardless of roll focus. Forward note-only
shortcuts to the visible MIDI clip through the existing editor handler. Keep
shared editing operations scoped to their target and let text fields and
modal controls handle input first. Remove the focus guard that loses Return.
Check selection, transpose, empty selections and seek during playback.

## Repeated attacks, clip ends and loop range

Keep the shared pattern scheduler and clip cache. Replace Strata's suppression
of repeated attacks with a release and new attack at the new onset. Retain
the last release across overlaps and verify adjacent notes at 140 BPM.
All preparation stays off the audio thread.

Reuse resizeClip for a placement-only trim to the last visible note. Leave
rests, automation and linked placements alone on ordinary note deletion.
Use the arrangement ruler's lower strip to draw a loop or adjust either
end, with the same grid and Option bypass as clip edits. Preserve scrubbing
below it. Preview locally and commit one undoable setLoop on release.
Check both drag directions, undo, clip offsets and the hosted PWM Lead
project. Keep ruler input and painting together outside Arrangement.cpp,
which already mixes timeline drawing, roll navigation and drag routing.

## Project prompts and arrangement density

Use the current project folder for Open and Save As. Derive the title marker
from session dirtiness and keep it out of file names. Replace discard-only
navigation with a revision-checked continuation after discard or successful
save. Confirm the current roll target before clearing. Keep JUCE modal and
keyboard behaviour and give Strata prompts compact themed fields and buttons.

Share the add target inset between axes and the MIDI header height between
painting and navigation. Indent automation rows and group zoom at the bottom.
Check both palettes, stale prompts, cancellation, saved contents and undo.

## Track automation

Reserve lanes 128 and 129 for volume and pan in Strata. Reuse clip storage,
curve editing and touch recording. Exclude both from MIDI scheduling and
apply the curves at the track Level for live and offline audio. Preserve
static mixer settings and MIDI CC 7 and 10. Verify silence, balance, seeks,
touch release, persistence and absence of spurious MIDI.

## Verification of project prompts and track automation

Checked Fold and Mesa save prompts, the focused rename field and an app
snapshot with both mix lanes. The DAW suite covers stale discard, saving
before continuation, clear cancellation and undo, roll navigation and zoom
position. A CC-blind instrument exercises live and offline mix ramps at a
clip boundary, seeks and touch release. Audio tests cover save, undo and
reload. Mix-only changes refresh Level without rebuilding note schedules
or decoded audio. Arrangement and Workspace retain their existing geometry
and routing responsibilities. The new prompt workflow lives in Actions.

## Global pitch

Keep the signed semitone offset on the project, defaulting to zero. The
header previews whole semitones through Engine and commits one undoable
setPitchOffset per drag. Apply the offset at SequenceNode output for
melodic notes, including chase and audition. Preserve clip data, CC values,
kit mappings and audio clips. Reuse the same clock and note path for export.
Check sustained notes, seeks, MIDI limits, undo, save and the smallest window.

Verified a two-step live drag and one undo at 980 px, double-click reset,
archive recall, held notes on a controller-blind instrument, Steps exclusion,
audition and offline playback. Only committed pitch changes invalidate
melodic channel and master history. Initial graph loading preserves the
existing waveform revision. Workspace routes the header control, Surface
paints the shared fader thumb and Actions commits the project edit.

## Notices, add targets and automation length

Measure transient notices in their display font and use themed edges and a
shadow. Size the arrangement add target from a four-beat bar with a pixel
floor. Keep the actual append beat independent of presentation. Paint time
and value guides under cached automation curves using visible ticks only.

Keep the automation editor's navigation limit separate from clip duration.
Strata supplies the next same-lane boundary or project limit to the shared
editor. Remove the fixed end clamp for that view only. A point beyond the
end commits resizeClip and setCCLane in one batch, preserving offsets and
linked placement lengths. Keep navigation local and MIDI overlays bounded.
Check zoom, edge dragging, growth, neighbouring clips and one-step undo.

Verified a four-bar clip growing to ten bars after two horizontal scrolls,
a linked neighbour limiting a point drag, edge resizing and single undo.
Checked the save notice and grid in a Retina snapshot and ran the DAW suite.
Workspace and Arrangement retain overlay painting and hit testing. The
shared editor keeps its navigation methods, with lane limits supplied by
Strata. Grid drawing and the resize transaction stay in Automation.cpp.
