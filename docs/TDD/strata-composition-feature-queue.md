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

## 3. Print aligned stems from a single revision (optional export workflow)

The external mix used 13 separate render jobs with isolated tracks.
Strata can mix and master directly with hosted inserts and automation.
The session exposes renderAudio for a mix and has no stem selection in
the render request. Soloing a destination keeps its detector working.

Extend [offline render](../../daw/src/Playback/Render.cpp) with named track
outputs and a shared range and tail. Preserve the kick as a detector input
when printing a ducked pad. Export a shared return once. Confirm the stems
line up from beat zero, sum to the pre-master mix with linear routing, and
leave the live solo, mute and edit history untouched.

## 4. Render independent mixer chains in parallel

The [worker pool](strata-performance.md#parallel-mixer-worker-pool) is
available for prepared batches. Graph integration remains open.
Strata builds one JUCE AudioProcessorGraph. Its render operations execute
serially and reuse scratch buffers. The 128-frame deadline at 44.1 kHz is
2.902 ms for the whole mix. Test a bounded set of persistent realtime
workers in the output device's [audio workgroup](https://developer.apple.com/documentation/audiotoolbox/adding-parallel-real-time-threads-to-audio-workgroups).
Read its parallelism recommendation when the device changes. This Mac's
default output reported six. Start with the callback and two workers.

Prepare dependencies and independent buffers off the audio thread. Schedule
ready chains, keeping each plugin instance and its stereo data together.
Preserve insert order. Run Pulse early so its detector can feed seven
duckers. Sum the five sends to Room in stable order before processing
the return. Run the master once after every contributor finishes.

Compare serial playback with two, three, four and six total render threads.
Measure callback P99, device overloads, worker wake-up time and time waiting
for the last chain. Check the rendered samples, latency compensation, live
MIDI, automation, bypass and graph changes. Keep the callback free of
allocation and blocking locks. Retain serial playback for light sessions.

On the optimized builds a 108-bar Afterglow pass at 44.1 kHz took 1.062 ms
at P99 with no device overloads. Replaying individual timings with eleven
independent instrument and insert chains, longest average first, gave
0.445 ms with three threads and 0.441 ms with six. This is a scheduling
estimate only. It leaves Pulse, native links, returns and master serial
and assumes no synchronization cost or change in processor speed.
