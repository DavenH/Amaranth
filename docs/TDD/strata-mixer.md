# Strata arrangement and mixer

Place the mixer controls in each left track header on one continuous surface.
Keep the compact header 336 points wide with a 50-point minimum clip row.
Stack mute and solo beside the name and instrument. Place automation just
before the signal control. Reserve the lower row for named inserts and the
right edge for a rotary gain control with a numeric readout. Share geometry
for painting and input in TrackHeader. Use broader lettering only here.

Take the maximum of the two existing peak taps, preserving hard-panned
signals without summing audio. Repaint just the two-point top edge when
the level changes. Drag vertically for relative gain, Shift for fine movement
and double-click for unity. Preview through the engine and commit once.
Use the right edge of the header for the ruler origin and all beat mapping.
Use the arrangement's row geometry for clips, spectra, CC readouts and hit testing.
Reserve a pinned master above the tracks. Reuse SpectrumLane and the live Level clock
for post-master history. Keep the offline graph free of spectrum capture.
The common transport clock, tempo and revision rules apply to all taps.

Compact and expanded strips share five insert cells, bypass, editor, add and
remove actions. Click an occupied slot to open the editor, including while
bypassed. The inline power button toggles bypass on release. Dim bypassed inserts.
Keep empty targets quiet until dragging. Each gesture stays with its
original target. A power press cannot reorder inserts or open an editor.
Expanded headers use half the window with a 620 px minimum.
A drag previews a destination locally and dispatches one undoable edit on
release. Existing long chains stay accessible. Gain previews use the existing
engine path.
Controller rows use AutomationLane interpolation at the playhead only.
Pointer hover cannot change the displayed value.

Use Fold and Mesa in the arrangement and an opt-in shared MIDI editor palette.
Keep other editor clients unchanged. Preserve readable selection and omit
labels where notes are too small. Verify both themes, row boundaries, gain,
effect order and undo, spectrum toggles and the existing DAW test suite.

## Track deletion

Offer Delete Track at the end of the track header menu. Reject the master
and missing tracks in the shared command. Remove the whole track with a
single undoable tree edit. Keep removed nodes in the command scope so the
live engine can capture their plugin settings before routing changes.
Clear invalid clip selection on removal, including redo. Verify order,
automation, instrument and insert state on undo, and deleting the last track.

## Verification

The standalone app rendered the same four-track arrangement with a CC lane
in Fold and Mesa. DAW tests cover theme persistence, stationary automation
readouts on hover, gain at minimum width, master and track spectrum toggles,
post-fader history, sparse insert positions across save and reopen, and drag
cancellation, reordering and undo below a controller lane.
The old vertical mixer and its paging controls are removed.

## Pinned master and signal history

Pin a 60-point master below the ruler. Keep its controls and signal visible
when tracks scroll. Use the bottom of that row as the origin for layout,
selection and clip edits. Keep the cursor at its true beat and allow its tab
into the ruler margin. Invalidate only the existing old and new cursor strips.

Use the live master Level tap for both views. Keep one bounded FIFO and one
message-thread consumer. Feed the central hop of each stereo analysis window
to the crossing-density calculation extracted from Cycle 2. Retain absolute
post-fader amplitude and combine channel densities to preserve opposite-phase
signals. Share interval replacement, stale revisions, eviction and incremental
raster updates with the spectrogram. Keep both histories across view toggles,
rasterizing only the selected view. No offline tap, graph edits or session state.

Use Cycle 2's log crossing density per hop. On Fold, use a fourth-power
curve to sample 35–90% of Burnt Alum. Lift sparse shadows toward red and keep
dense detail below the white tip. On Mesa, map dense crossings through red
into plum and lighten the outside row without changing the trace coverage.
Keep every nonzero waveform level opaque before edit dimming. Fold uses
a dark backing and lighter dense passages. Mesa uses a light backing and
darker dense passages for both master views. Recolour retained data on a
theme switch without clearing the captured intervals.

Check origin tab coverage, scrolling, mixer gestures, clip editing, stereo,
silence, revision changes, zoom, mode switching and both palettes. Remove the
bottom master layout and Cycle 2's private density loop.

## Channel signal selector

Use one fixed signal button per channel. Click to cycle from Off through
waveform and spectrum. Shift-click to reverse the sequence so either plot
can be selected without crossing Off and clearing captured data.
Distinguish Off with a muted waveform and active plots with full ink.

Keep the master on waveform and other tracks off at startup. Retain both
histories when switching directly between plots. Off releases the tap and
history, and collapses a track's extra lane. Keep the master pinned.

Separate coverage from colour as in Cycle 2. Keep log heat stable per hop,
retain compact sample positions for the outline, and resolve coverage at
physical pixel width. Repaint changed logical strips only. Verify narrow
attacks, unaligned replay, 1× and 2×, hidden tracks, mode switches while
stopped and both palettes. Remove the binary master and track toggles.

### Arrangement hierarchy

Treat a track, its audio history and its automation as one group. Alternate
quiet canvas bands by track, carry one identity rail through its rows and
indent controller labels. Keep clip and audio history contiguous. Reserve
hairlines for sibling lanes and full rules for track boundaries. Mark the
current header and selected objects locally so changing focus cannot recolour
the timeline. Use full contrast on active signal controls. Compare both themes
with adjacent groups, automation, plots and a selection change at 1× and 2×.

## Piano roll viewport

Keep the time and pitch view in each live clip preview for the current
project. A first visit inherits the last MIDI row height and centres on the
new notes. Revisiting restores both axes, constrained to the current duration
and editor size. Keep navigation out of the project, undo and audio state.

Map the visible time and pitch intervals into the active MIDI clip using
the same bounds and pitch range as its note preview. Dim only the outside,
leave the title and editing targets intact, and omit the overlay for a full
view or hidden roll. Invalidate the bound clip on navigation. Check both
axes, scrolling, clip changes, automation and the two palettes.

Use the same projection for pointer input. Drag inside the outline to pan
from the grabbed point. Press in the shade to centre both axes and continue
dragging. Hold the pitch scale steady for the gesture and clamp to the map.
Preserve title moves, edge trims, group moves and modified gestures.

Position button tips from the target edges, using the left side of the
vertical tool rail. Check pointer entry from both edges and preserve the
manual track-header targets.
