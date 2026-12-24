# Amaranth DAW

Implemented and exercised on macOS in Debug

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
5. Single window with 40–44 px transport, no footer, track-coloured clip headers,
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

Keep the compact transport and reserve the bottom section for the full-width
piano roll. Use one visible affordance per action. The roll constrains edits to
the clip length and lets the project own undo. A drag updates the mixer level
in place and publishes one project change on release.

## Verification and constraints

- A deterministic JUCE instrument and inserts in daw/tests exercise overlapping
  pitches, seek, loop wrap, tempo changes, delay compensation, insert order,
  bypass, pan, solo, mute and non-destructive trim. A mouse drag and the
  equivalent agent command produce the same clip data and byte-identical WAVs.
- Cycle exposed 276 programs from the local factory bank. Selecting a program
  while stopped and while playing opened the intended preset. Cycle now starts
  with OohAah in the plugin build. The VST3 parameter count includes MIDI
  mappings and does not imply that every synth control is automatable.
- An invalid VST3 scan failed before a successful independent Cycle fixture.
  A missing instrument survived save with its original binary state. A live
  plugin runs in process and can still crash its host.
- The GUI and agent share the same archive service and revision history.
  Interactive file replacement warns about unsaved edits. Agent file commands
  are explicit and do not open dialogs. Scanning uses the JUCE known plugin
  list with a child process per requested candidate.
- Real-device testing was limited to this Mac. Stress testing dense MIDI,
  crash and hang injection, and broader third-party plugin compatibility
  remain outside the verified cases. See the bug notes for intermittent
  debug diagnostics in CoreMIDI device enumeration and Cycle visual analysis.

## Editing and recall

The DAW restores the current Cycle program by matching preset name, author
and pack against the loaded document. Serialized edits remain authoritative.
The Low Orbit fixture explicitly selects SimpleBass and Plucked. The two
programs survive project reopen and the live audio device transition.

In fixed-length mode, the piano roll owns note and controller shortcuts.
Command-Up/Down transposes an octave and Shift-Up/Down a semitone. Apply
the interval to selected notes or the whole visible clip, rejecting the
entire move if any pitch would exceed MIDI bounds. Let the workspace take
initial keyboard focus so Space works before the first click.
The workspace handles project commands, clipboard transfer and arrangement
navigation. Playback repaints the cursor without recentering manual pan.
Pitch and time zoom anchor to the pointer. AppKit supplies finger separation
for detecting the pinch axis. JUCE handles magnification. Lock the axis
during each pinch, accumulate small scale changes, and retain at least
24 semitones. The keys and Shift modifier always select pitch zoom.

The project menu and native macOS File menu share file commands. Record
recent paths only after a successful save or open in a visible session.
Show project names alone unless two conflict. Use .amr for new saves
and continue to open and resave existing .amaranthdaw archives in place.

The fixed clip editor uses the shared performance keyboard and derives pitch
range from the available height. Keep the pitch centre when toggling between
docked and expanded views. Use a single light yellow for notes and velocity
across all tracks. A bold track name and lighter instrument name share a line and both select
the track. Reserve the last 77 px for a compact two-by-two group and meter.
Place the launch arrow (plus for an empty slot) below automation and beside
stacked mute and solo. Only the icon opens the instrument from the header.
The right rail houses roll controls so notes begin directly below the ruler.

Cycle 2 and DAW prompts share an icon-free window and Amaranth button painting.
The window owns the theme because a plugin host must keep JUCE defaults local
to each binary. Cancel gets initial focus for discard. A later revision of
the document invalidates an outstanding discard confirmation.

A seeded Burnt Alum wash and fine grain are rendered once into a tile per
workspace. Restrict the wash to track headers and mixer strips. Keep lanes,
clips, rulers, transport and the piano roll clean.
Texture stays stationary during playback and panning.

## Linked duplicates

Each clip owns its placement, trim, offset and clip ID. Duplicate creates
another instance in the same lane and implicitly links the source notes
or controller points. A fresh clip or clipboard paste starts independent. Splitting
a linked clip gives two windows into its pattern. Make Unique detaches one
window without changing its sound. Removing an instance must leave the
others editable, including after deleting the first clip.

Use an optional patternId only for groups with multiple members. Keep
full events on every clip and support reading version 1 manifests.
Replace immutable event arrays for the group in one undo transaction after
merging any visible-only edits. Reuse the track scheduler and preview cache.
Verify rejection and rollback, undo/redo, round trip, and playback of linked
instances. Happy Arp is the four-bar repetition fixture at 130 BPM.

Frame the arrangement on open with a span of 96 to 512 beats. Scroll to
reveal a duplicate placed beyond the visible region. Happy Arp opens with
all 32 bars visible. Its 16 clips share four patterns across three tracks.
Match the 46 notes of happy-sweet.mid by onset, pitch and duration. The
lead plays alone for four repeats. At bar 17 it rises an octave, the
bass enters 12 semitones above its source, and the 19 additional notes
per phrase form the backing. Verify 636 notes after reopening, including
the two local trims on the last releases.

## Independent MIDI automation

Give each controller a sequencer lane under its instrument track. Use the
same placement, trim, split, duplicate, make-unique and history commands
as note clips. Overlap is exclusive within a lane. The optional controller
number distinguishes an automation clip from a MIDI clip. Migrate embedded
CC arrays on open and accept them on create for older clients. Linked MIDI
edits must never write through to the automation at another placement.

Use the shared 200 Hz scheduler for playback and its interpolation for
clipped edges. In the roll, project same-track automation onto the selected
clip's absolute beat window. Keep each region separate and preserve offscreen
points. Edit the owning automation clip in one transaction. Drawing in a gap
creates an independent clip inside that gap. Selecting automation directly
opens its full lane for editing. Verify moving either clip, crossing windows,
disjoint and linked curves, hidden points, undo, migration and repeat saves.

## Arrangement selection and first playback

Use the same single clip ID for the roll and keep arrangement group selection
local to the workspace. A drag on empty space or Shift-drag spans complete
touched lanes. Preview one horizontal displacement for all members. Compute
forbidden offsets once at drag start from stationary clips in matching lanes,
preserve exact fits, and choose the closest legal displacement after snapping.
Commit one batch on release. Verify gaps, touching clips, time zero, group undo,
automation and MIDI, and fine movement. Draw note edges above overlapping fills.

Match the live graph to the output device before processing its first buffer.
Handle a change while plugins load without running the transport at a stale
sample rate. Verify first playback at 44.1 and 48 kHz, including a seek.

## Linked drag copies and automation access

Shift-drag a clip or selection to preview linked copies while keeping all
sources fixed as placement obstacles. Commit on release in one undo step.
A click or a return to the starting point makes no edit. Keep additive
marquee from empty space. Expose the same MIDI controller menu through
the track button, using the selected clip window on that track or
the playhead otherwise. Preserve existing lanes and custom track colours.

## Workspace split and mixer

Keep the selected channel and master in 76 px strips on the right of
the arrangement. Show at most three tracks beside the fixed master when
expanded. Page by arrows or scroll by channel. Ignore zero and momentum
events for discrete rows and strips so lifting a finger leaves the view stable.
Keep instruments, mute, solo and automation in track headers. Limit the
mixer to names, inserts, meters and gain. Keep stored pan for playback
and compatibility, leaving new pan adjustments to insert plugins.

Start the sequencer at 41 percent, with an 8 px split handle and the
full width below for the piano roll. Clamp the divider so the faders,
roll tools and pitch grid stay usable. Preserve the split across focus
changes. Velocity and controller visibility belong to the workspace and
survive rebinding. Explicit automation clip selection always shows its
curve. Hiding lanes must not change note or controller data.

Keep the clip body neutral and put track colour in the title. Each lane
gets a preview of the next four-bar block at its greatest clip end. Use
the existing insertion command on click release. Preserve marquee drags,
modifier selection and double-click insertion elsewhere.

The mixer fader rides on its stereo meter. Use one -60 to +6 dB axis for
the thumb and peaks. Centre a 38 by 10 px ivory handle over 26 px of
paired rose bars, with a 64 px hit area. Retain a discreet unity mark and
the gain readout below the fader. Full travel follows the rendered height,
with Shift for tenths of a pixel of gain travel per dragged pixel. Preserve
one undoable commit per gesture and a wide hit area. Keep compact track
meters, master differentiation and routing. Verify at minimum and regular
heights and compare actual channel behaviour with the mixer displayed.

Use the fixed Burnt Alum accents for tracks, blue for selections and
rose-to-plum meters. Preserve individual track colour overrides.
Use the same light yellow in clip previews and keep the ghost visible at each lane end throughout a press.

## Automation gestures

Shift-drag in the controller area selects visible point centres. Delete the
selected source indices in one transaction, merging linked copies before
publishing. A normal point hit wins over a segment. In a segment, a click
still inserts, vertical drag changes the outgoing exponential bend, and
returning to the original position makes no edit. Show the hovered span
with a heavier line. Respect trimmed neighbours, clip boundaries and gaps.

Store an optional signed curve on each CC point. Zero or absent preserves
linear playback. Use the same interpolation in the editor, arrangement
preview and prepared controller schedule. No audio graph work during drag.

## Touch recording and playback cost

Select an automation clip to expose a DAW fader for its MIDI CC. Arm explicitly.
While the transport is rolling, touching the fader overrides that controller
only. Show the replacement span during the drag. Release, stop, seek, wrap or
the clip boundary ends a pass. Detach the recorded placement and preserve
trimmed neighbours and one undo transaction per pass. Disarm on clip change.
Do not write plugin state, audio, or unrelated controller lanes.

Use the audio clock and simplify on the message thread. AutoModeller's
triangle area threshold depends on the initial time spacing. For irregular
mouse samples, instead intersect the allowed slopes from the last retained
point to limit error to one CC unit. Retain endpoints. Use mouse event
timestamps within one block of the transport to preserve fast changes.
Connect mouse events linearly. Only sample a stationary fader after a 180 ms
pause so timer ticks between pointer updates cannot introduce stair steps.
Merge with the original curve only on commit, leaving short transitions at
the edges to return to the underlying automation.

Keep the existing 200 Hz prepared MIDI stream. Store periodic snapshots of
held notes and CCs alongside it. Binary search for the next event and replay
less than one snapshot interval to chase a seek or loop. Monitor a live
controller override without rebuilding the schedule or allocating in the
callback. A controller edit must not retrigger notes. Cache static automation
drawing separately from playheads and live input. Verify long histories,
overrides, linked edits, overwrites, curved boundaries, undo and playback.

## XY touch recording

The pad routes two distinct CCs on the selected track. Use the selected
clip as a viewing window only. Seed X from a selected controller clip,
remember the pair per track while the project is open, and follow playback.
Read both values from sorted lane regions and show separate live traces.
Disarmed gestures audition without history. R arms, Escape cancels, and
release, stop, seek or loop wrap ends the pass.

Use one atomic pair of live overrides in SequenceNode, replacing the single
override. Suppress only the touched controllers. Restore scheduled values
without replaying notes. Cache the original regions when binding, use binary
search for display and AutomationTake for each axis. No project mutation,
schedule rebuild or full-lane scan per mouse move. On release partition the
gesture at each lane's own boundaries, interpolating at cuts. Create ordinary
automation clips in gaps, bounded by neighbouring clips and enclosing bars.
Use the existing splice and edit batch for one undo, preserving trim and
selection. Detach recorded placements for XY and fader takes while keeping
manual edits linked. Verify different spans, gaps, cancellation, monitoring,
undo/redo and playback recovery. No new clip type or archive schema.
