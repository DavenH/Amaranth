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
Use the arrangement ruler's upper strip to draw a loop or adjust either
end, with the same grid and Option bypass as clip edits. Preserve scrubbing
below it. Preview locally and commit one undoable setLoop on release.
Check both drag directions, undo, clip offsets and the hosted PWM Lead
project. Keep ruler input and painting together outside Arrangement.cpp,
which already mixes timeline drawing, roll navigation and drag routing.
