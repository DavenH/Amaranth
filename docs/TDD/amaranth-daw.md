# Amaranth DAW

In Progress

## Contract

An external agent and a human edit one linear beat-based MIDI project. Both use the
same command dispatcher on the JUCE message thread. A headless session must be
able to compose and export without an audio device or editor. The first proof
loads two real Cycle VST3 instances, schedules notes and CC, restores state and
checks a stereo float WAV. Do not add chat, audio recording, sends or a graph canvas.

## Boundaries and gates

1. Build an opt-in standalone JUCE host with consistent module flags. Follow
   AudioPluginHost for isolated discovery, asynchronous instances and window
   ownership. A failed scan cannot crash the parent. Verify editor, MIDI and state.
2. Move Cycle 2 JSON-lines transport to lib. Retain request IDs, response limits,
   dispatcher affinity, disconnect and shutdown tests. Give the Python coordinator
   a DAW profile. Remove the product-owned server implementation.
3. Project owns durable IDs, tempo, non-overlapping clips and plugin descriptions.
   Prepare per-track MIDI on edits. Graph owns processors. Connect instrument,
   stereo inserts, gain/pan, master and output. No document access, construction
   or allocation on the audio thread. Live and offline use the same engine with
   independent instances. Check seeks, wraps, trim, latency, rates and tails.
4. Extract the Cycle 2 roll, minimap, event deltas, scheduling and 200 Hz CC to lib.
   Preserve Cycle draft saves and seconds. Bind DAW beats at the editor edge.
   Delete superseded code. Verify existing MIDI, transport and gesture tests.
5. Single window with 40–44 px transport, no footer, track-coloured clips,
   docked roll with velocity and CC, selected and master strips and expanded mix.
   Prefer one label or icon per action. Drag locally and commit one undoable edit.
6. Save versioned ZIP with readable manifest and binary states by atomic replacement.
   Keep missing slots and their state. Verify close, reopen and rerender.
7. Isolate each plugin fixture in a disposable process. Collect machine-readable
   metrics, hangs and crashes. Verify the next case still runs.

## Native workflow checkpoint

Low Orbit exercises the socket against the visible host. The five tracks use
two Cycle VST3 instances, three Apple DLS instruments (drums on MIDI channel
10), stereo AU inserts and a master limiter. Verified editor reuse, live meter
output, save, and a nine-second loop export. The disposable headless fixture
also checks undo, batch rollback and reopening a two-Cycle project at a
different render rate. See daw/README.md for reproduction.

Keep the compact transport and reserve the bottom edge for MIDI and mixer
content. Use one visible affordance per action. The remaining verification
includes timeline boundary cases, deterministic processor alignment, failure
recovery, and Cycle program selection.
