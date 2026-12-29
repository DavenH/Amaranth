# Shared Strata instruments

Implemented and verified on macOS with FL Studio 2026. A standalone JUCE
probe exposed 16 stereo buses. In a copy of Glass Steps, three Sytrus
generators using Glass fed FL mixer inserts 1–3, disconnected from master
and assigned to outputs 2–4. MIDI 1–3 peaked at 0.632, 0.677 and 0.857 on
those pairs. The FL master stayed silent.

## Ownership and routing

Keep inline slots for ordinary projects. On explicit routing, move the
existing slot into a project instruments collection without changing its
ID. Tracks reference that ID, a MIDI channel and a unique one-based return
pair. The last detach removes the instance. Either form puts the slot at
the same archive depth, so capture and recall still visit one state per ID.
Replacing a track's instrument detaches only that track. Relinking a slot
changes the plugin for every reference.

Session detaches the graph under the device lock before editing its nodes
on the message thread. Matching instrument nodes survive routing edits.
JUCE merges each track's SequenceNode into one MIDI input. Initial and
low-latency routes apply the stereo offset only on the first edge of each
insert chain. Each return has its own Level. Plugin parameters belong to
the shared processor, while mixer and CC curves belong to tracks.

The app bounces shared or multi-output instruments in a new Strata process
using a snapshot and the original working directory. Two seconds of
message-loop time before processing is an empirical allowance. A general
live plugin sandbox and per-plugin readiness policy remain separate work
in [plugin hosting](strata-plugin-hosting.md).

## Verification

- Run the DAW playback suite. The multi case covers MIDI 1, 2 and 16,
  disabled buses, invalid and duplicate routes, node identity, independent
  inserts, pan, volume automation, mute, solo, gain, deletion, undo and recall.
- Open Three Glass in a fresh Strata process. All three tracks resolved to
  the same slot, with one state in the archive. In separate fresh launches,
  clear the notes on two tracks before playback. Peak readings on the
  remaining tracks were 0.04855, 0.02122 and 0.01809 respectively. Both
  unplayed returns measured zero in every run.
- Render at 48 kHz, 512 frames with a two-second tail. The 19.14 s mix
  began at 11 ms with no clipping or non-finite samples. Soloing Glass 2
  and panning it hard left gave zero right-channel peak. The legacy
  single-part file also started at 11 ms. Cancelling preserved a pre-existing
  destination. FL still requires the private resource layout at launch.
