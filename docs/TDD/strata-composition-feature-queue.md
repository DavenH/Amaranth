# Strata composition feature queue

Observed while producing *Afterglow* on 2026-12-29 at 128 BPM. These are
workflow requests with checks for future implementation.

## 1. Load and verify a Cycle 2 sound by preset ID

The score uses eight Cycle 2 instances. Strata offers program selection, but
`cycle-v2/Plugin/CycleV2Plugin.cpp` advertises one program and ignores program
changes. Preparing the score required packing the graph into each VST3 state
and reopening the archive. An older binary also silently retained its default
sound for newer graphs. See [audio bugs](audio-bugs.md).

Expose preset enumeration and selection through the hosted instrument and
[Strata session](../../daw/src/Commands/Inspection.cpp). Return the active ID
and report incompatible graphs. Load simple-bass and synpluck independently,
save, reopen and verify both IDs and sounds. A failed switch must leave the
previous sound intact and tell the caller it failed.

## 2. Place a Cycle pattern in musical time

Trancey stores seconds at 140 BPM. To play the same four bars at 128 BPM,
the score converted start times and lengths to beats using the source tempo.
A second conversion using the destination tempo would shift the phrase.

Let Strata import a .cyclepattern as a MIDI clip using its existing pattern
model. Preserve simultaneous notes, velocities, note lengths and controller
events. Check that Trancey spans 16 beats at both tempos and its pickup still
lands on the final sixteenth. Keep intentional off-grid timing on import.

## 3. Automate the master fader

The native mix needed a brief dip before the second drop and a fade across
the ending. A 16-beat createAutomationClip with controller 128 worked on
the keys track but failed on master with “Invalid clip, note or CC point”.
`daw/src/Project/Project.cpp` restricts master clips to hosted parameters.
The ending uses individual volume lanes instead.

Support a master volume lane that fades the whole mix including returns.
Check that reopening, playback, seeking and export follow the same curve.

## 4. Print aligned stems from a single revision (optional export workflow)

The external mix used 13 separate render jobs with isolated tracks.
Strata can mix and master directly with hosted inserts and automation.
The session exposes renderAudio for a mix and has no stem selection in
the render request. Soloing a destination keeps its detector working.

Extend [offline render](../../daw/src/Playback/Render.cpp) with named track
outputs and a shared range and tail. Preserve the kick as a detector input
when printing a ducked pad. Export a shared return once. Confirm the stems
line up from beat zero, sum to the pre-master mix with linear routing, and
leave the live solo, mute and edit history untouched.
