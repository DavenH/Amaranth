# Strata

Strata is Amaranth’s composition studio. Arrange audio and MIDI clips, edit notes in
the piano roll and record automation for hosted instruments. The app and the
scripting interface share a project so you can switch between them as you work.

![Strata in Fold with track mixers, modulation and the Strings piano roll](images/arrangement.png)

[View the same arrangement in Mesa](images/arrangement-mesa.png)

## Build on macOS

Use the repository dependency setup and a full JUCE checkout in the parent
of JUCE_MODULES_DIR. Build the host and Cycle separately on macOS.

```sh
cmake --preset standalone-debug -DBUILD_DAW=ON
cmake --build --preset standalone-debug --target AmaranthDaw --parallel 10
cmake --preset plugin-debug
cmake --build --preset plugin-debug --target Cycle --parallel 10
daw="$PWD/build/standalone-debug/daw/AmaranthDaw_artefacts/Debug/Strata.app/Contents/MacOS/Strata"
"$daw" --probe "$PWD/build/plugin-debug/cycle/Cycle.vst3"
```

The probe scans one explicit candidate in a child, creates it asynchronously,
round trips its state, plays middle C into memory and opens the editor. A
silent result or scan failure exits nonzero. Run from the repository root so
the development build of Cycle finds its factory content. Scans update
the per-user plugin cache. Repeating an explicit scan retries
a failed candidate. The probe runs the plugin directly in its own invocation.

## User settings

On macOS, Strata stores preferences, recent projects and the plug-in catalog
in `~/Library/Application Support/Strata/`.

### Isolated plugins on macOS

Open a project containing the FL Studio AU normally. For a new project,
choose **File → Scan Audio Unit → FL Studio** if needed, then add FL Studio
as the instrument. Open its editor to reach the Channel Rack. The installed
FL Studio app and the AU are both required.

Strata creates `plugin-hosting.xml` in its settings directory on first launch.
The default rule runs FL Studio in a helper and locates it in Applications.
To pin a version, add `application="/Applications/FL Studio 2026.app"` to
the plugin element. Reopen the project to load a new instance.

```xml
<hosting>
  <plugin id="AudioUnit:Synths/aumu,BNDL,FLAU" mode="isolated" profile="fl-studio-macos"/>
</hosting>
```

Use the ID or path from `listPlugins` to opt another plugin into `isolated`
mode, omitting the FL profile. Unlisted plugins run in-process. The bridge
supports stereo effects and MIDI instruments with up to 16 stereo outputs,
native editors, state recall and MIDI CCs. Host parameter automation and
program lists are currently available only in-process.

Live isolation adds two device buffers plus the plugin's own latency.
If a helper stops, open the instrument or insert editor to restart it from
the last captured state. Changes made since capture can be lost. Scripts
can inspect `helperPid`, `helperFailed` and `helperUnderruns` via
`inspectPlugin`. Use only trusted plugins. The helper runs as your user.

## Find plugins

Choose File → Scan VST3... or use the same action in an instrument or effect
menu. Strata searches the standard user and system VST3 folders recursively.
On macOS these are `~/Library/Audio/Plug-Ins/VST3` and
`/Library/Audio/Plug-Ins/VST3`. Each bundle runs in a separate scan process.
When scanning finishes, reopen the instrument or effect menu to see the
updated catalog. Rescan after installing or removing plugins.

Drag a single VST3 bundle onto Strata to add it from a custom folder.
Rescanning the standard folders keeps these entries and Audio Units.

To switch builds of the same VST3, right-click the track name and choose
**Relink instrument**. For an insert, right-click its mixer slot and choose
**Relink effect**. The check mark shows the current build or path. Pick another
scanned copy to keep the slot, plugin state and automation bindings. This
also works when the original bundle is missing. Undo restores the previous
reference. Save the project to remember the new path.

**Replace instrument...** loads a fresh instrument. When several entries
share a name and format, open the submenu to choose a build or location.
Published builds appear first. Strata saves the loaded build with the
project. If a workspace bundle disappears, opening the project can use
a single compatible scanned publication. **Pin development build** keeps
the exact workspace path and fingerprint. A missing or rebuilt pin stays
unavailable until you restore that build, unpin or relink. Relinking clears
the pin. An asterisk after the revision means the source had local edits.

The relink menu distinguishes the loaded, saved and on-disk builds when they
differ. Restart Strata to load a replacement published at the same path.

## Import FL Studio projects

Use **File → Open** with a trusted `.flp`, or drop it on the workspace. Save
the resulting unsaved project as `.amr`. The source stays untouched. For
scripts, use `{"type":"importFlp","path":"/absolute/path/to/song.flp"}`.
This replaces the current session like scripted Open. Read `tracks`, `report`
and `loading` in the response. Poll `inspectProject` for plug-in load errors.

The importer reads pattern placements in the first playlist, including older
block rows. When no usable clips exist it tries the selected pattern,
then the first nonempty pattern. Loop playback starts enabled from beat zero
through the last imported clip. Repeats share edits. Overlaps on the same
lane become one clip. Dense MIDI controller
lanes use Simplify with a maximum deviation of 2.5 of 127 from the linear
source curve. Track gains start at −12 dB for audition.

FL Sampler channels use Inlay with the saved root key (default MIDI 60).
Step triggers become sixteenth notes. DirectWave imports the first populated
program from supported layouts, preserving sample references, roots, key
ranges and velocity layers. Inlay uses resampling with instant attack and
full sustain. Check drum tails and sustained sounds by ear. DirectWave
effects, envelopes, loops, embedded audio and stacked overlapping zones
do not transfer.

File → Open and drag-and-drop can scan Inlay automatically. For scripted
imports, scan Inlay.vst3 first. If Inlay is unavailable, the notes remain
editable. Missing files leave silent zones that can be relinked in Inlay.
Strata checks original local paths, project-relative paths and files beside
the FLP or in its **Samples** folder. Put a sample collection kit's
`matches.json` and its `root-*` folders in **Samples**, or point the optional
`sampleFolder` argument of `importFlp` at the kit's absolute directory.
The kit's single matches take precedence over loose filename matches.
Ambiguous kit entries are skipped. The response's `samples` array identifies
each track, original reference, resolved or expected path, root and status.

Scan Cycle and Amaranth effects first. On macOS, scan FL Studio AU and keep
the default isolation profile for Sytrus. Each Sytrus track has its own
helper. Unassigned tracks retain MIDI for choosing replacement sounds.
Check the report for missing instruments, bypassed effects and unmatched
inserts. Direct mixer inserts are approximated per track. Master inserts
apply once. Replacements use factory defaults and do not translate control
values. Inspect the result before playing at full volume.

Slide notes become editable **Pitch** curves (press **B**) on held notes
of the same colour. The highest matching note sets the chord's pitch change.
Strata retains the slide timing and holds the new pitch until another slide
or the note ends. Check the reported wheel range when assigning an instrument.

For Sytrus, Strata copies the patch inside the same FL Studio helper for
each simultaneous bent voice and reserves one extra for editing (up to 15).
Strata reads the rack and wheel ranges when loading the instrument. Each
bent note uses a separate Sytrus instance for its whole duration, so an
arpeggiator only sees notes sent to its own instance. Flat pitch curves
stay on the main channel. When all linked voices are busy, additional
notes play at base pitch on the main channel and keep their editable curves.
Bends stop at the receiving voice's wheel range. Older projects keep their
saved rack size.

An active Fruity Peak Controller linked to Fruity Balance volume by
`1-Input` or `0.8*(1-Input)` can become a native Ducker. The trigger must
resolve to a single imported track. Each directly routed destination gets
its own Ducker at the Balance position. Check the import report for the
trigger and target. Adjust Ducker by ear since FL's envelope and depth
settings are not transferred.

The reader targets FL 4–21 layouts with variable coverage. Only a single
tempo is imported. Audio clips, standalone automation clips,
portamento, non-pitch slide properties, sends and third-party state other
than Cycle are outside the current scope. Unzip packages before importing.

## Share an instrument

Load the instrument once and configure its parts to listen on separate MIDI
channels. Send each part to a different stereo output inside the plugin.
If its main output also sums the parts, leave that output unused or remove
the internal sends to the main mix.

Right-click a MIDI track name and choose **Instrument and return**. Pick the
instance and stereo channels, then set **MIDI channel** (1–16). Repeat on
each track. Hover over the instrument name to check both assignments.
Each pair feeds one strip with its own inserts, volume, pan, automation,
mute and solo. The editor and plugin parameters are shared. Replacing or
deleting a track leaves the other routes intact. Removing the last route
removes the instance.

Scripts can pass the slot ID returned by `loadInstrument` or `inspectPlugin`
to `routeInstrument`. The one-based `outputPair` selects channels 1/2, 3/4,
5/6 and so on. For example, with tracks a, b and c and a slot named keys
already loaded on a, use the following batch to leave the main output free.

```json
{"id":1,"command":{"type":"batch","commands":[
  {"type":"routeInstrument","trackId":"a","slotId":"keys","channel":1,"outputPair":2},
  {"type":"routeInstrument","trackId":"b","slotId":"keys","channel":2,"outputPair":3},
  {"type":"routeInstrument","trackId":"c","slotId":"keys","channel":3,"outputPair":4}
]}}
```

Check `inspectProject.errors` after loading. A missing pair is silent.
Isolated plugins get a fresh helper for offline export. Shared or multi-output
instruments running in-process still use a separate Strata render process.

## Audio settings

Open File → Audio settings or press Cmd+, to select the output, rate and
buffer. Strata requests 128 frames by default and remembers explicit choices
on this Mac. Increase the buffer if underruns accumulate. A wired output
reduces the delay when playing an instrument.

The playhead follows the estimated output time, including plugin delay.
If it still leads what you hear, add positive playhead delay in milliseconds.
Use a negative value if the cursor lags. The adjustment changes only the
display and resets when you select another output.

Low-latency monitoring skips track and master effects that report latency.
Instruments and zero-latency effects stay in the live path. Disable monitoring
to hear the full mix. The option starts off each launch and leaves exports
and project settings unchanged.

## Scripted session

Every ordinary Strata launch on macOS and Linux opens a local Unix socket
in a private directory under `/tmp`. Processes running as your user can
edit the open project, load native code and write files. Use only trusted
agents, plugins and projects.

To edit a running project, find its name, modified flag, PID and socket in
`strata_sessions` and replace `PID` below with the chosen process ID.

```sh
python3 scripts/cycle_automation.py status
python3 scripts/cycle_automation.py repl --product daw --attach PID
```

In the REPL, enter `inspectSession` for a summary or `inspectProject` for
the live arrangement including unsaved edits. Send edits as JSON, for
example `{"type":"setTempo","tempo":120}`. Use `:exit` to disconnect and
leave Strata running. Attaching never launches or restarts the app.

For a separate managed instance on macOS, omit `--attach PID`. An explicit
`--agent-session /absolute/private/session.sock` replaces the automatic
socket and stays out of discovery. Choose a fresh path in a directory
accessible only to your user. Add `--headless` to run without a window.

Direct socket clients send JSON lines with an id and nested command.
Read `result.data` on success.

```json
{"id":1,"command":{"type":"capabilities"}}
{"id":2,"command":{"type":"addTrack","trackId":"bass","name":"Bass"}}
{"id":3,"command":{"type":"createClip","trackId":"bass","clipId":"riff","startBeat":0,"lengthBeats":4,"notes":[{"beat":0,"duration":1,"pitch":48,"velocity":92}]}}
```

Send `{"type":"scanPlugins"}` for standard VST3 discovery or supply `path`
with an absolute VST3 path or AU identifier for one plugin. Poll getScanStatus
with the returned jobId. Check found (plugin types) and failed (candidates),
then use listPlugins for IDs and failed paths. Use loadInstrument with trackId and plugin (path or
listPlugins ID). Poll inspectProject until loading is false and check errors.
Use `relinkPlugin` with `trackId`, `slotId` and `plugin` (scanned path or ID)
to switch copies in place. The VST3 ID, manufacturer and role must match.
Use `pinPlugin` with `trackId`, `slotId` and a boolean `pinned`.
`inspectPlugin` includes `savedBuild`, `loadedBuild` and `diskBuild`.
Poll `inspectProject` for load completion and errors before saving.
Use renderAudio with an absolute WAV path and poll getRenderStatus with jobId.
Times use quarter notes. Pan ranges from -1 to 1, gain is dB, parameters are
normalized. For multiple edits send batch with a commands array.
Use the optional zero-based insertIndex on addEffect or moveEffect to place
an effect in a specific slot. Empty positions are saved with the project.

The app prompts before discarding edits on New, Open or Quit.
Scripted commands perform those actions immediately.

To import a recording, use an empty or audio track. Start times use beats.
Source offsets and durations count samples at the file's native rate.

```json
{"id":4,"command":{"type":"addTrack","trackId":"hits","name":"Hits"}}
{"id":5,"command":{"type":"createAudioClip","trackId":"hits","clipId":"hit","path":"/absolute/path/to/hit.wav","startBeat":4}}
{"id":6,"command":{"type":"setAudioClip","clipId":"hit","gain":-3,"rootNote":48,"offsetFrames":0,"durationFrames":2400}}
```

## Sample browser

Press **B** or click **Samples** beside **Arrangement** to open the browser below
the arrangement. On macOS, Strata starts with FL Studio’s Packs folder if
available. **Choose folder** switches libraries and **Refresh** rescans the
current folder. The folder and favorites are saved locally. **In project**
lists recordings in use, including those outside the library. **Type** comes
from the audio reader, so a WAV container with Vorbis audio shows OGG.
The location bar retains the original filename. Each folder shows how many
samples have been indexed in it and its subfolders. Searching leaves those
totals unchanged.

The header shows how many samples the scanner has found. **Cancel** stops
the current scan. With more than 100,000 matches, you can use the first
100,000 immediately. **Continue** adds another 100,000 at a time. Cancelling
a continuation keeps the completed pages. **Refresh** starts over.

- Press **/** to search file and folder names. Return in the search field
  moves to the results and previews the selection.
- Click a result or use the arrow keys to audition. **Auto off** disables
  automatic playback. **Space** previews or stops while the results have focus.
  The preview level is independent of the master and starts at −12 dB.
  Preview audio stays out of renders.
- Click the waveform to listen from that point or drag across it to mark a
  range. Click again to clear the range.
- Drag the sample row onto the timeline to place the whole file or marked
  range on a quarter-beat grid. **Return** in the results inserts at the
  playhead. Press **Esc** to close the browser and stop previewing.

## Steps

Below the last track, click **+ Plugin** for an empty instrument track or
**+ Steps** for a percussion track with an empty one-bar pattern.
Press **L** to loop the selected clip and **Space** to play. Select a clip
in the arrangement to edit its pattern. Use the **+** after the last clip for another
bar. Right-click the clip for **Duplicate** (Command-D) or **Make Unique**
(Command-U). Longer patterns show page arrows and the current bar in Steps.

![Steps in Mesa with linked drum patterns, lane waveforms and hi-hat velocities](images/steps-mesa.png)

- Click a lane name to audition it. Mute and solo apply to that kit piece
  across the track. The Studio kit plays without a plugin. Loading an
  instrument routes the same MIDI pitches to it.
- Click a Studio kit waveform to open the sample browser for that lane.
  Reopening a lane selects its assigned file and range in the containing
  folder. Files outside the indexed library appear under **In project**.
  Preview a file, optionally drag a region in the preview, then press Return
  in the results or click **Use for**. All patterns on the track use that
  sound. **Restore default** returns to the built-in voice. Projects reference
  the original file. A missing sample is marked and its lane stays silent.
- Click a pad to toggle a hit. Drag across empty pads to paint, or start on
  a hit to erase. Drag up or down for velocity, holding Shift for fine control.
  Drag the velocity stems below the grid for the selected lane.
- Use Left and Right in Steps to page through longer clips. Up and Down
  adjust the last selected hit by one. Escape cancels a drag.
- Swing ranges from 50% (straight) to 75%. It moves playback between eighth
  notes and keeps the stored MIDI positions intact.
- **Humanize** varies each lane and step independently after swing. Try 5–8 ms.
  The value sets the standard deviation of a Gaussian timing offset, capped
  at three standard deviations and constrained to the clip. The same hits play
  the same way on each loop and render. **Reroll** changes the offsets.
  Linked clips share both timing controls and the roll. Shift-drag either
  slider for precision or double-click to reset.
- Choose **Piano roll** for other pitches, timing and note lengths. Use the
  grid icon in its right toolbar or check **Steps** in the track menu to return.
  Steps shows sixteenth-note onsets for kick, snare, clap, closed and open hats,
  low tom, rim and shaker (MIDI 36, 38, 39, 42, 46, 41, 37 and 82).

Scripts can send `setSteps` with `trackId` and a boolean `steps`, `setSwing` with
`clipId` and an integer `swing`, and `setKitMix` with `trackId` and either or both
of `kitMute` and `kitSolo`. Each mask uses bit zero for kick through bit seven
for shaker. Use the regular clip and note commands to edit the pattern.
Send `setHumanize` with `clipId` and `humanize` (0–30 ms) or `timingSeed`
(0–2147483647). Send `setKitSample` with `trackId`, zero-based `lane`, an
absolute `path` and optional `offsetFrames` and `durationFrames`. Use
`reset: true` in place of the path to restore the factory sound.

## Audio clips

Drop a WAV, AIFF, Ogg Vorbis or FLAC file onto the arrangement or choose
**Import audio** in the project menu to insert at the playhead. Dropping on
an occupied MIDI track creates a new track. Drop on an audio track to layer clips through its shared
inserts and gain knob. Overlapping recordings play together on separate rows.

Select a clip to edit it below the arrangement. If the sample browser is open,
press B to close it or right-click the clip and choose **Edit sample**.

- Drag the highlighted window to play a different part of the recording at
  the same beat. Drag either edge to trim. Hold Option for one sample per
  pixel, or enter exact **Start** and **End** positions in smp. End is the
  first excluded sample. The duration in seconds follows the window.
- Press the triangle beside the name to preview the trimmed audio. Turn
  **Gain** to hear the level change, type a dB value or double-click the knob
  for unity. The waveform shows the original recording.
- Click a piano key to label the root note. Arrow keys move by semitone and
  Shift moves by octave. The label leaves playback pitch unchanged.

Tempo changes preserve the starting beat and natural playback speed.
Press Command-E to split at the playhead. Copies share the recording with
independent settings.

Keep the source files in place. Projects store absolute paths. Missing sources
and incompatible file geometry yield silent clips. Restore the file and reopen
the project to recover playback. Import loads mono or stereo files into memory
at 8–192 kHz, up to 10 minutes and 32 million samples per channel.

Decoded recordings and their playback-rate copies share a 1 GiB limit across
Strata. Inserting a browser preview reuses its audio. Marking a short range
still loads the full recording. Undo history, previews and renders can keep
audio in memory. If the limit is reached, close the browser or use a shorter
source. When switching large projects, save your work and start a blank project
first to release the current project and its undo history.

## Working in the app

Run the binary without arguments for a blank arrangement. Click the project
name for file commands and plugin scans. Under **Appearance**, choose **Fold**
(dark, the default) or **Mesa** (light). Strata remembers this choice across
projects. Piano roll colours follow pitch class, and notes show pitch labels
when there is room. Drop a VST3 bundle to scan it.
Click a track name to select it. Click the instrument name to open its
editor or **+ Plugin** to load one. Right-click the track name to rename
it, change its colour or choose **Delete Track**. Command-Z restores the
track, clips, automation and plugins in one step. The master stays pinned.
Scripts can use `deleteTrack` with a `trackId`.
Drag the bar numbers to scrub. Drag the strip below them in either direction
to set a loop, or Shift-drag anywhere on the ruler. Drag either handle to
resize the loop. Hold Option for fine timing or press Escape to cancel.
Right-click a clip and choose **Loop clip** to replace the current loop.
Press **L** to switch looping off or loop the selected clip.

Drag the slider beside the top-bar time signature to transpose MIDI
instruments by up to 12 semitones in either direction. Double-click to reset. The offset applies to
audition, playback and exports, leaving the original notes, Steps tracks,
Studio Kit and audio clips unchanged. Notes outside the MIDI range are silent.
The project stores the offset. Scripts can use `setPitchOffset` with an
integer `pitchOffset` from −12 to +12.

![Mesa and Fold track colour swatches beside the arrangement’s clip buttons](images/track-swatches-and-lanes.png)

The outline in the **Colour** menu marks the current track colour.
Click **+** after the last clip to append four bars in a MIDI or automation
lane, or one bar in Steps. Double-click elsewhere in an
empty part of a lane to create a clip there. Drag clip edges to trim or drag the title to move.
After deleting notes, right-click a MIDI clip and choose **Trim to last note**
or press Command-J. This shortens only that placement. Linked copies,
automation and the loop range keep their lengths.
Clips snap to bars at normal zoom
and to beats, eighths and sixteenths as you zoom in. Hold Option to bypass
snapping. Drag empty space or Command-drag over clips to select across lanes.
Shift-drag from empty space to extend a selection. Shift-drag a clip or
selected group to place linked duplicates. Release to commit as one undo step.
Drag any highlighted clip to move the group together. The preview shows the
closest available placement, preserving spacing. Shift-Left/Right nudges
the group by a sixteenth. Command-Z undoes the whole move.
Use File → Open Recent or the project name menu to reopen one of the last
ten projects. New projects use `.amr`. Command-S saves to the current file,
including older `.amaranthdaw` files. Shift-Command-S opens Save As to make
an `.amr` copy. Press **?** for the shortcut reference.

For MIDI and automation, Command-D or **Duplicate** creates a linked copy in
the next free space in the same lane. The chain marks linked clips. Selecting
one highlights the others in its group. MIDI copies share notes and velocity.
Automation copies share controller points. Moving, trimming or duplicating
a MIDI clip leaves the automation in place. Right-click **Make Unique**
or press Command-U to detach the selected clip before writing a variation.
Copy and paste makes an independent clip. In the piano roll, Command-D
duplicates the selected notes within the current pattern.

The thin meter along the top of each channel shows the louder stereo peak.
Drag the gain knob vertically, hold Shift for fine control or double-click
to reset to 0 dB. Click the instrument name to open its editor. The two
connected dots beside the signal button open the automation menu.

<img src="images/track-headers.png" width="408" alt="Compact track headers with gain knobs, named effects and MIDI controller lanes in Fold">

Click **+ FX** to add an effect. Click its name to open the editor or its
power icon to bypass or enable it. Right-click for the editor and removal
options. Drag an effect within its row to move it. Empty destinations appear
during the drag. When all five visible slots are occupied, the **…** button
opens the chain menu. Use the chevrons beside the zoom buttons to widen
the headers. Shift-scroll over the inserts to reach longer chains.

### Channel connections

On the channel you want to duck, choose **+ FX → Ducker** and select a
source. For example, choose **Drums → Kick** on the Bass track. Dragging a
track name onto another channel adds a Ducker using the whole source.
Drop onto an existing Ducker or linked Gain to change its source. Hover the
chain icon to trace the connection, or click it to choose another source.

<img src="images/ducker.png" width="800" alt="Bass Ducker listening to Drums in Strata's arrangement">

- **Ducker** reduces gain in response to the stereo peak envelope. Amount is
  the reduction at full scale. Advanced sets hold time and tempo sync.
- **Link gain** can boost or cut. Drag the curve vertically to change how the
  gain responds between silence and the peak setting. The track gain and
  volume automation remain independent.
- **Send to Room** creates or reuses a shared wet reverb return. Turn up the
  send to feed more signal to it. Its tap stays at the chosen pre- or
  post-fader position regardless of the send's position in the strip.

Whole-track sources are tapped after inserts. Individual Studio Kit lanes
use the raw voice before inserts and the track fader. Muting the source
silences the detector. Soloing a destination keeps its detector working.
Deleting a source leaves a missing link that you can reassign or undo.

Projects saved with these connections require a routing-capable Strata build.
If an older build reports “Invalid plugin slot”, open the file with the newer
build. The connection lives in Strata and needs no external plugin.

Open **Connections** beside Samples to filter links and open their editors.
Click a title bar and drag to move an editor. Shift-drag a dial for fine
control and double-click to reset it.

Scripts can use `addConnection` and `setConnection` with the track and slot IDs.
For instance, with tracks named by IDs `bass` and `drums` and a Studio Kit on
the latter, the following commands duck the bass on kicks.

```json
{"type":"addConnection","trackId":"bass","slotId":"duck","connection":"duck","peerId":"drums","sourceLane":0}
{"type":"setConnection","trackId":"bass","slotId":"duck","amount":8,"attack":2,"release":180}
```

Use `connection` values `duck`, `link` or `send`. Omit `peerId` on a new send
to use the shared Room return. Set `sourceLane` to -1 for the entire source
and `post` to true for a post-fader tap. Time values use milliseconds and
gain values use dB. The usual insert commands bypass, move or remove a link.

### Hosted effect editors

Choose **Native** for the manufacturer's editor, **Strata** for grouped
parameter controls or **Generic** for JUCE's editor. Apple Audio Units open
in Strata. Other plugins open in Native when available and Generic otherwise.
Strata remembers your choice for each plugin on this Mac. Switching views
keeps the same processor running.

<img src="images/peak-limiter.png" width="464" alt="AUPeakLimiter with Strata controls in Fold">

In Strata, drag a knob vertically, hold Shift before dragging for finer
control or double-click to reset. Click a numeric value to type it in the
displayed unit. Return commits the edit and Escape cancels it.

Automation headers show the controller value at the playhead. Move the
playhead to read a different point on the curve. The master stays pinned below the ruler
with its own inserts and gain knob.

Click the signal icon beside the gain knob to cycle through Off, waveform
density and spectrum. Shift-click to cycle backwards. To return to waveform
from spectrum without clearing the history, Shift-click. Master starts on waveform.
Tracks start with the display off and show the signal below their clips
when enabled.

Both views follow the post-fader stereo output. Switch between them even
while stopped. Every enabled lane keeps recording during
playback, even when scrolled out of view. Stop freezes the display. Replaying a
section replaces just that section, including silence. After a note, automation or mix edit, older audio
on the affected track dims until you replay it. The same applies to plugin
edits reported to Strata. Renaming or recoloring a track keeps its brightness.
Each lane retains up to about 87 seconds at 48 kHz. Turning the lane off clears
its history. Display choices are local to the window.

![Bass spectrum after an edit, with the replayed section at full brightness](images/channel-spectrum.png)

Drag the divider above the piano roll to resize it. Double-click the divider
to reset the split. The two bottom buttons on the roll’s right edge toggle
velocity and controller lanes independently. MIDI clips start with the
controller lane hidden. Press **E** for Expression to edit per-note curves
and overlapping track controllers. The controller button also opens the
track lanes directly, including an empty lane for drawing the first point.
Selecting an automation clip always shows its curve.

In Expression, **+** adds a curve. The three dots list existing curves when
the tabs overflow. Click **Track CC** to switch between track and note
editing, or its arrow to choose a controller. The corners icon expands the
plot and restores the previous split. Double-click the divider to reset it.

Click a point or drag a box around several. Arrow keys nudge the selection by
1% of the note’s duration horizontally, or one percentage point vertically.
Hold Shift for tenths or for fine dragging. MIDI CC values move by one step.
Backspace and Delete act on selected points. Click in the note grid to
return those keys to notes.

![Expression with the selected note’s brightness curve highlighted alongside other notes and track CC 17](images/piano-roll-expression.png)

Click the rising line beside the signal icon to choose **Track Volume** or **Track Pan**.
Strata applies these after the inserts on audio and instrument tracks, including
during export. Volume scales the channel gain from silence (0) to its full setting (127).
Pan balances the stereo signal from left (0) through centre (64) to right (127).
Both hold their last value between clips. On instrument tracks you can also
send MIDI controllers such as CC 7 and CC 10 directly to the instrument.
Those depend on the instrument's controller mappings.

For plugin automation, choose the instrument or a numbered FX insert in the
same menu, then pick a parameter. You can also click **Automate** above any
plugin editor, including a master effect. Only parameters the plugin exposes
for automation appear. Draw or record the curve in the selected lane. Values
from 0 to 127 cover the parameter’s full range. Playback and export update
the plugin once per audio block. An empty lane leaves the setting alone.

The new lane uses the selected clip’s range on that track, or
starts at the playhead if no clip on that track is selected.
You can also right-click a track or MIDI clip and choose **Automation clip → Modulation**
or another MIDI controller. Each controller gets a compact lane beneath the
track. Select an automation clip to edit its curve directly. A curve can
span several MIDI clips or play on its own.

To extend automation, drag the right edge of its clip in the arrangement,
or scroll horizontally in the curve editor (Shift-wheel also works). Place
or drag a point past the end to extend the clip through that bar. Growth
stops at the next clip on the same lane. Scrolling leaves the clip unchanged.
Undo reverses the point edit and the extension together.

![Automation curve against bar and value guides with aligned add buttons](images/automation-preview.png)

Select a MIDI clip to edit just the section of each overlapping curve that
falls inside its time range. Drag a point to change it or right-click to
remove it. Shift-drag to box select points, then press Delete or Backspace.
Drag the teal grip or anywhere on a sloping segment to shape the bend.
Every drag starts from the current shape. The endpoints stay fixed. Pull
farther from the centre for a tighter corner, or past an edge to follow
the boundary. Scroll over the grip or during a drag to adjust **Sharpness**
(default 12%). Narrow segments hide the grip to keep points accessible.
Click without dragging to insert a point.

Click **Simplify automation** below the eraser to preview a curve with fewer
points. Shift-drag a box first to limit the edit to selected points. With
no box, Simplify uses the automation clip or the portion inside the selected
MIDI clip. If several clips qualify, choose one in the popover.

<img src="images/simplify-automation.png" width="402" alt="Simplify automation preview with maximum error set to 1.6%">

The copper curve previews the fit over the original. **Max error** limits
how far it can move from the original at any time, including between points.
The default is about **1.6%** of the controller’s full range. Simplify keeps
endpoints, turning points and holds of a sixteenth note or longer fixed.
It also preserves both ends of shaped segments.
**Apply** updates linked copies together in one undo step. Use **Make Unique**
first for a local edit. Cancel or Escape leaves the automation untouched.

To record, select an automation clip and press **R** or click the red
circle above the fader. Start playback and drag the fader while the playhead
is inside the clip. Only the selected controller is overridden. The red line
in both views previews the take. Release to commit one undoable edit, or
press Escape while dragging to cancel. Stopping, seeking, wrapping the loop
or reaching the clip end finishes the pass. Touch again to start another.
Recording automatically makes the touched placement unique. Manual point
edits still propagate between linked copies.

For two controllers, select a track or clip and press **X** or click the XY
pad icon below Expand. Pick two distinct MIDI CCs from the lane menus.
X starts on the selected automation clip's controller. The pad remembers
each track's pair until the project closes. Drag while disarmed to audition.
Press **R**, start playback with **Space** and drag to record. The puck
follows both curves on playback. Drag the ruler to seek.

The selected clip frames the view. An XY take can cross any number of
clips. Each lane keeps its own clip boundaries, with new clips in gaps
extending to the nearest enclosing bars or neighbouring clips. Release to
commit both lanes together. Escape cancels the drag and Cmd Z undoes both
lanes in one step. Press **X** again to return to the editor.

![One XY gesture recorded as modulation and expression curves](images/xy-recording.png)

Recorded points connect linearly, with redundant samples removed within
one CC unit. The original curve resumes just beyond the touched interval.
The fader follows playback when untouched. Changing clips disarms recording.

Drawing in a gap in a MIDI clip creates an automation clip in the free part
of that range. Opening older projects separates embedded CC data into independent
clips for each placement and controller. Use Save As to keep the original.

Pinch horizontally to zoom in time. In the piano roll, pinch vertically or
pinch over the keys to zoom in pitch. Normally at least two octaves stay
visible. **Pitch** can zoom in to six rows for small bends. Leaving Pitch
restores the regular row scale.
Shift-pinch and Shift-Command-scroll also zoom in pitch. Two-finger scroll
pans the view. Command-scroll, the magnifier buttons and the plus and minus
keys zoom in time. Manual navigation stays put during playback.

The selected clip outlines the time and pitch range visible in the piano roll.
Drag the outline or its contents to pan in time and pitch. Click a dimmed area
to centre the roll there. Neither gesture moves the playhead. To move the clip
itself, drag its title. The left and right edges still trim the clip.

Each clip remembers its zoom and scroll position until you close the project.
A clip opened for the first time uses the previous pitch zoom and centres on
its own notes.

On the right of the roll, the magnet toggles snap and the eraser clears
events. New notes start in the clicked cell. Drag a note's right edge to
resize in quarter-cell increments.

The toolbar hides below 240 px tall or 550 px wide. The active tool then
appears above the keys. With the roll focused or expanded, press **D** for
Draw, **V** for Select, **B** for Pitch, **R** for Brush or **E** for Expression.
**Escape** cancels a tool drag or returns to Draw.

![Pitch with the active bend point outlined and its offset shown in the toolbar](images/piano-roll-pitch.png)

- **Draw** inserts on click and deletes on right-click. Shift-drag from
  empty space to extend a selection. **Select** makes a fresh selection
  when you drag from empty space. Shift-click toggles individual notes.
- Drag **Velocity** or **Length** left or right to scale selected notes.
  The multipliers are relative to the original selection. Length keeps
  note starts fixed. Hold Shift for fine adjustments. Double-click either
  control to reset its multiplier. Drag the copper handle above a group
  or choose a fraction to scale timing and duration around the first note.
  The phrase must fit in the clip.
- **Brush** multiplies velocities near the pointer. Drag **Factor** below
  100% to soften notes or above 100% to accent them. Drag **Radius** to
  change the reach. Only the strongest contact counts in each stroke.
- Use **Pitch** to start a bend, click a segment to insert a point or drag
  a sloping segment to change its curvature. For a slide, click where it
  should start and Shift-drag the last point to a semitone. Add a point at
  the destination to hold it there.
- In **Draw**, **Select** or **Pitch**, hover over a bent note to edit it.
  The ring shows which point will move. In Pitch, drag the last point
  horizontally to resize the note and vertically to change its pitch.
  At a shared endpoint, approach from the side of the note you want. Hold
  **Shift** to snap pitch to semitones. Right-click a point to remove it
  or reset an endpoint. Drag a teal grip to bend the curve and scroll over
  it or during the drag to adjust sharpness. In Draw and Select, drag the
  bar away from handles to move it or its right edge to resize it.
- Copy or cut notes with **Command-C** or **Command-X**. Open another pattern
  or project in Strata, click the ruler to preview placement, then use
  **Command-V**. Beat spacing, velocities and pitch shapes travel together.

For independent pitch playback, use an instrument that accepts multiple MIDI
channels and responds to each channel's pitch wheel separately. Set the
instrument's wheel range to match the note's bend range. In **Pitch**,
choose ±2 or ±12 semitones in the range selector. Existing bends keep
their range. Hover over a point to see its pitch offset in semitones.
Cycle 2 uses ±2 semitones. Bent notes follow the track's controllers unless
a per-note curve overrides that controller. Strata reserves the track
channel for ordinary notes. Up to 15 simultaneous notes can have independent
pitch curves. Additional notes play at base pitch.

| Keys | Action |
| --- | --- |
| Space, Enter, L | Play or pause, return to start, loop |
| Tab, F, Escape | Switch editor focus, expand or restore, dismiss selection or return to dock |
| M, S in arrangement | Mute or solo selected track |
| Left / Right, Up / Down in arrangement | Seek by bar, select adjacent track |
| Shift Left / Right in arrangement | Move selected clip by one sixteenth |
| Arrows on notes | Move by a sixteenth or semitone. Shift-Left/Right moves by a beat |
| Shift-Up/Down | Transpose selected notes or the entire clip by a semitone |
| Command-Up/Down | Transpose selected notes or the entire clip by an octave |
| Command-A | Select all notes and focus the piano roll |
| Command-C, X, V, D | Copy, cut, paste at playhead, duplicate clips or notes |
| Command-U in arrangement | Make the selected clip unique |
| Backspace or Delete | Delete the focused selection |
| Command-E, T, R | Split at playhead, add track, render |
| Command-Z, Shift-Command-Z | Undo, redo |

Select all and transpose work from the arrangement whenever a MIDI clip is
visible in the piano roll. Enter returns to the start of the project even
while editing notes. Playback continues if it was already running.

### Happy Arp demo

Build Cycle and the host as above and install `mido` in your Python
environment. From the repository root, start a fresh session and wait for
the socket before populating the arrangement.

```sh
work=$(mktemp -d /tmp/daw.XXXXXX)
"$daw" --agent-session "$work/session" &
pid=$!
while [ ! -S "$work/session" ] && kill -0 "$pid" 2>/dev/null; do sleep 0.1; done
python3 scripts/daw_happy_arp.py "$work/session"
```

The script matches the lead in `cycle-v2/content/midi/happy-arp.mid` against
`happy-sweet.mid`. Plucked plays the full four-bar melody alone four times.
At bar 17 the lead rises an octave, SimpleBass enters an octave above the
original bass MIDI, and Plucked2 plays the remaining backing notes.
Try making the fourth Sweet A clip unique to vary the transition into
Sweet B. Only the generator needs `mido`.

### Scripted edits

Use `duplicateClip` with `clipId` and optional `newId` and `startBeat`.
Linked clips returned by `inspectClip` have a common `patternId`. Send
`makeClipUnique` with `clipId` to detach. No pattern assignment is needed.

Use `createAutomationClip` with `trackId`, `startBeat`, `lengthBeats` and
`controller` (MIDI 0–127, default 1, Track Volume 128, Track Pan 129). Optional `cc` points each have a source
`beat`, matching `controller` and `value`. An optional `bend` object sets the outgoing
rational quadratic control point with `x`, `y` and `sharpness`, each from 0 to 1.
For example, `{"x":0.75,"y":0.25,"sharpness":0.12}` delays the transition.
Segments without a bend are straight. Use the automation clip ID for
`inspectCCLane`, `setCCLane` and `editCCPoints`. Older `createClip` commands
with embedded `cc` create separate clips visible in `inspectTrack`.

For a hosted parameter, pass `slotId` to `listParameters`. Use the slot and a
nonempty `parameterId` in `createAutomationClip` and omit `controller`. Read
the allocated lane number with `inspectClip` and use that number as the
`controller` in each point. Missing targets leave the curve disconnected.

Use `listPrograms` with a trackId or slotId to obtain the names in program
index order. Pass a zero-based index to `selectProgram`. Use `editNotes` or
`editCCPoints` to update individual events in the order returned by
`inspectClip`. Each patch includes its index and only the fields to change.

```json
{"id":4,"command":{"type":"editNotes","clipId":"riff","edits":[{"index":0,"velocity":110}]}}
```

Projects expose a persistent `projectId`. Notes and controller points expose
an `eventId` within their pattern or independent lane. Keep it when returning
edited events via `setNotes` or `setCCLane`. Omit it for new events. Indexed
patches preserve it automatically. Linked placements share event identities.
Opening an older file assigns missing IDs. Save once to persist the migration.

## Tests

Run the graph, editing and project recovery tests without third-party plugins.

```sh
cmake --preset tests
cmake --build --preset tests --parallel 10 --target AmaranthDaw_tests
ctest --preset tests -R '^AmaranthDaw_playback$' --output-on-failure
```

To test session discovery and live edits with two temporary Strata windows, run
the following command. On macOS, also set `DAW_PLUGIN` and `DAW_EFFECT` to
absolute VST3 instrument and effect paths to include the recursive scan test.
It scans a temporary user folder and the standard system folder.

```sh
DAW_HOST="$daw" python3 -m unittest discover -s scripts/tests -p test_strata_sessions.py

# Optional on macOS with FL Studio installed. Plays audio and kills a test helper.
STRATA_THREE_GLASS="$PWD/.context/Three Glass - Sytrus.amr" DAW_HOST="$daw" \
    python3 -m unittest scripts.tests.test_strata_sessions.StrataSessions.test_isolated_sytrus
```

To exercise the standalone host, build the app and Cycle as above and run
the optional integration test from the repository root.

```sh
DAW_HOST="$daw" build/tests/daw/tests/AmaranthDaw_tests '[plugin-host]'
```

The test launches a separate host with a temporary plugin catalog. It
switches presets with the Cycle editor open, saves and reloads two instances,
renders at 48 and 44.1 kHz and checks that the host exits cleanly. Set
`DAW_PLUGIN` to another instrument's VST3 path to skip the Cycle-specific
preset and low-note checks.

### Stereo effect probe

Run `"$daw" --probe-effect /absolute/plugin.vst3 --temporary-catalog "Parameter name=0.75"`.
Optional assignments use normalized values. The probe checks their state recall,
processes an impulse and a 1 kHz tone at 48 kHz in 511-frame blocks, reports
per-channel peaks, RMS windows and quarter/half-second taps, then opens the editor.
Use the temporary catalog flag to avoid changing the user's plugin list.

## Local versions and variations

Choose the variation beside the project title, or File → Versions and
variations. Save a named version to return to a milestone. New variation
starts from the current state and accepts a blank name. Select another
variation to switch, or use Restore version and Recovery points to revisit
earlier work in the current variation. The right column shows the age
of each saved version or recovery point, rounded to the nearest ten
seconds for recent changes and larger units for older work.

Choose Compare notes and a variation, version or recovery point to review MIDI changes
in the lower editor. The list follows track order and groups linked clips.
Use 1 for the current variation, 2 for the overlay and 3 for the selected
source. Blue outlines show current notes, solid green marks show incoming
notes and shared notes stay neutral. Bar numbers are local to the pattern.
Click the overview or press `[` and `]` to move between passages. Each
passage shows at most 64 marks across both sides. Hover for note details.
Escape closes the review. Playback continues to use the current score.
Choose **Retrieve** to [bring selected changes into the current pattern](#selective-midi-retrieval).

### Current-project edits

Hover over **Undo** or **Redo** for the next action. Each click or
keyboard shortcut briefly confirms the action. Disabled buttons mean
there is no available action or plug-ins are loading. Scripts can read
the same descriptions in `inspectSession.undo` and `inspectSession.redo`.

Opening an ordinary project resumes undo and redo from its matching local
history. If later unsaved edits exist, Strata checks the last 64 earlier
points for the saved score. An unmatched load, a compacted day or an
unavailable endpoint stops undo. Versions and variations keep their
existing reset behavior.

Click the branch icon after Redo, press **Shift Cmd H** or choose **Edit
history** from the variation menu. The sidebar opens on the right, with
the newest edits at the top and the selected edit’s details below the log.
You can keep editing in the arrangement or piano roll while history is
open. Press Escape to close the sidebar. Each row shows an edit, its
branch and its age. After 24 hours the short date replaces the age.
**Before** and **After** show values for edits such as gain, pan, tempo
and plug-in parameters. Note edits use the piano roll below the log.

The orange ring marks the project's current position. The highlighted
row is the edit you're inspecting. Click a row or use Up and Down to
see what changed in that edit. The comparison uses the edit's own
predecessor, even when another branch appears between them.

![Strata showing the inspected gain edit and the current solo edit on a branched history](images/edit-history.png)

The arrows below the inspector name the previous and next edits on the
path. At a fork, the branch icon takes you to the other choice. **Current only**
hides other branches. **Checkpoints** hides intermediate edits. Diamonds
mark named versions, rings mark checkpoints and automatic backups stay in
recovery. **Prior scores** reveals scores left behind when a different
project state was loaded. Filtering leaves the journal intact.

Four or more consecutive changes to one property of the same item appear
as a group. Linked pattern edits count together. A closed group shows
the change from its first input to its final result. Click the count
or press Return to inspect individual edits. The group stays open while
the current position is inside it.

![Strata showing grouped edits and branches in a compact window](images/history-groups.png)

The footer names the next **Undo** and **Redo** actions. Both move the
orange ring along the existing path. Editing after undo retains the other
path for inspection. When you select a row, it stays selected during
project edits and undo. **Go to current** returns to the live position
and resumes following it. Opening a different project closes the panel.

The inspector shows original and edited levels on a shared scale.
For a mixed edit, choose a setting or MIDI pattern in the changes list.
Select **Linked clips** to see which clips share edits. For MIDI, switch
between **Before** (**1**) and **After** (**2**) to see each set of notes.
The audition toolbar names the track and clip. Hover over the bar ruler
to see how many clips share the pattern.

![Strata showing the gain of the Bass track before and after an edit](images/history-gain.png)

New hosted plug-in edits can include a preset name and up to 64 changed
automatable controls with values the plug-in reported. Older edits and
plug-ins with private settings may have only a label.

Browsing leaves playback alone. Click the **headphones** or press **A**
to audition the whole arrangement. Press **1** for Before or **2** for
After. Space plays or pauses.

**Branch** starts a variation from the chosen side and leaves the original
intact. **Restore** checkpoints your work and replaces the active variation
with that score. Both act on the whole project and reset undo. Check the
side and variation in the confirmation. The saved project file stays
unchanged until you save. Press Escape to return to the previous editor.

Audition keeps the current beat and loop boundaries. Tempo and pitch
follow the selected score. The arrangement shows the auditioned clips
on matching lanes. Turn off the headphones to edit their placements.
Saved versions use their recorded plug-in
settings. Individual edits use a retained plug-in capture where available
and otherwise borrow the current settings from matching slots.
If audio or plug-in state is unavailable, Strata reports the problem and
returns to live playback. Press **A** again or close history to return at
the same beat without changing the project or undo history.

`inspectEditHistory` returns `baseId` and chronological `entries` for the
open project and variation. Each entry includes an `id`, its `beforeId`,
the command `operation` and a `created` timestamp. A completed drag or
batch contributes one transaction. The chronological log records undo
and redo with a `targetId` when the destination is retained. The tree
follows those links instead of drawing extra points. Editing
after undo leaves the earlier path available for inspection. The new
entry's `abandonedId` identifies the tip of that path while retained.
With `review: true`, neutral entries have `unchanged` set. Single-property
edits include `property` and, for a single stable target, `elementId`.
Scalar changes can include `subject`, `original` and `edited`. New
plug-in captures can include a `pluginReview` with a parameter list.
Grouping only affects the log. The journal retains each original ID.

Pass an endpoint as `editId` to `inspectEditScore` for a detached score.
Use `inspectEditNotes` with `fromId` and `toId` to count added, removed
and modified notes by pattern, including linked placements. Use an entry's
`beforeId` and `id` for one edit, or any two retained endpoints in either
order. Reading history leaves playback and the undo cursor alone.

A keyframe bounds replay to 31 edits. Heavy edits can trigger one sooner.
Strata keeps full detail for 30 active editing dates per variation, then
combines older days into their final scores. The estimated 32 MiB budget
covers edits and keyframes in addition to the base. The newest edit survives
even when oversized. Refresh the list if an endpoint expires.

Strata saves each variation's journal in the local history library on
save, automatic recovery, project or variation changes and normal exit.
Renaming the file keeps its history on this machine. Ordinary `.amr`
archives exclude the journal. Opening an older score adds a `resume`
entry and keeps the later edits available for review.

For in-process plug-ins Strata records program selection, parameter
gestures and changes reported by native editors. The journal includes
before and after processor settings, which also travel with an explicit
history export. A normal project saves the current state and its last
change label. Plug-ins that make silent changes, isolated editors and
older edits without a capture have no recorded settings to recover.
Notifications received before one control-thread update can share a
single entry. State pairs above 24 MiB keep live undo and a history
label, with no local state pair for reopening.

Check `inspectEditHistory.error` for a damaged
journal or a conflict with another session. Either leaves the existing
journal untouched and allows project saves to continue.

### Selective MIDI retrieval

In **Edit history**, select a note change and choose **Get Before** or
**Get After**. The button follows the selected side. If that side is the
live score, the button offers the other side. Strata applies the difference
between the two points to the live pattern. In **Compare notes**, choose
**Retrieve** to merge another variation from its common version or restore
notes from a saved point on the active variation.

Use **1** for the active variation, **2** for Overlay and **3** for Result.
In Overlay, click a note or the check below it to include or exclude a change.
A shared check toggles a group. Click an individual note to refine it.
Selections persist across passages. **All** and **None** cover the entire
pattern. A question mark means both sides changed the same value. Pick a
note in the roll or choose a value in the bottom bar. Use the arrows to
revisit decisions. **Reset** restores the initial selection and choices.

![Resolving a pitch conflict between Main and Lift in the MIDI retrieval overlay](images/midi-retrieval.png)

Hover over the link beside the clip name to see which placements share the
edit. If the clip was deleted, Strata can create an independent copy at
its original position when the track and space are available.

Once the selection has changes and all its conflicts are resolved, press
**A** to audition the result. **Esc** returns to the comparison without an
edit. **Apply** records a recovery checkpoint and updates all linked
placements in one undoable edit.

#### Scripting

The scripting command `previewMidiTransfer` applies a historical change
to a **preview** of the current pattern. Use the same `clipId` on the
same track in each score. The endpoints can be journal edits or saved
revisions from any variation in this project's library.

```json
{
  "type": "previewMidiTransfer",
  "clipId": "fill",
  "from": { "editId": "before-id" },
  "to": { "editId": "after-id" },
  "eventIds": ["note-id"]
}
```

For a single edit, use its `beforeId` and `id`. Reverse them to undo
just those changes. For another variation, supply its saved revision
as `"to":{"revisionId":"…"}` and omit `from`. Strata finds the common
version and advances the comparison base only for fields already taken
from that branch. An explicit `from` compares the exact range again.
Choose it yourself when the fork came from a journal edit and there is
no shared version.

Use `"beats":[4,8]` instead of `eventIds` for a passage. This selects
notes starting at or after beat 4 and before beat 8 in pattern time.
A move counts once if either endpoint starts in range. Notes keep their
full durations. Omit both filters for all pattern changes. Beat,
duration, pitch and velocity merge independently. New notes retain
their IDs. Local placement, trim, effects and automation stay in place.

To take the exact historical values, use `"mode":"restore"` with `to`
and no `from`. Select events, supply `beats` or set `"wholePattern":true` to replace
the entire note lane, including notes outside the visible trim.

Use `"mode":"copy"` with `to` and the original `clipId` to recover
a deleted fill as a new independent clip. Optionally specify a MIDI
`targetTrackId`, a new `startBeat` or selected `eventIds`. The original
trim and timing settings travel with the notes. Overlaps are rejected
during preview. Use the returned `clipId` to identify the new copy.

Review `notes`, `placements`, `accepted` and `conflicts`. Set
`includeAlternatives` to true for an unresolved preview to also receive
`alternatives`, the pattern with all incoming conflict choices. Repeat the
preview with `resolutions` such as
`[{"eventId":"note-id","field":"pitch","take":"current"}]`.
Use `current` or `incoming` for each conflict. The field `note`
covers an edit against deletion or competing additions with the same ID.
Only a resolved preview with changes yields a `proposalId`.

Pass that ID to `auditionMidiTransfer` to hear the proposed score through
the transport. Check `inspectSession.midiTransfer` for `loading`, `active`
or `error`. Use `stopMidiAudition` to return to current playback.

Pass that ID to `applyMidiTransfer`. Set `includeLinked` to true if
multiple placements share the destination. A new preview or project
edit invalidates the previous proposal. Apply creates a recovery
checkpoint and a revision whose `midiTransfer` records the endpoints,
placements and accepted fields. One Undo reverts the transfer.

### Recovery and saved versions

The desktop app automatically checkpoints unsaved edits after 15 quiet
seconds, at most once a minute between edits. Playback, plug-in loading and
mouse gestures delay capture. A crash before the next successful checkpoint
can lose recent changes. Recovery runs independently of the saved file and
undo. Headless commands can still create explicit versions.

Use File → Open from history after a restart. To review an earlier point in
the current song before restoring, use Compare notes → Recovery points.
Auto identifies automatic points. Retained plug-in state means an unavailable
plug-in contributed its previously saved bytes. Missing plug-in state means
no bytes were available for at least one slot. A failed plug-in helper or
unavailable recording can prevent capture. Strata shows a notice and retries.

Use `createVersion` with a `name` to pin the current state. Use
`createVariation` with an optional `name` to checkpoint and begin editing a
copy. Both `createVariation` and `restoreVersion` accept a saved `revisionId`
or an `editId` from the current variation. Strata checkpoints the departing
score and records `sourceEdit` when branching from a retained edit.
Referenced recordings must still be available. Journal edits with
plug-ins require `useCurrentPluginState: true` and matching current slot
IDs, plug-ins and state bytes. Choose a saved version for historical
plug-in settings. `switchVariation` takes a `name` and checkpoints the
departing variation.
`inspectHistory` returns the active name, variation heads and chronological
revisions. Pass a revision's `id` as `revisionId` to `restoreVersion`. Restore
creates a recovery checkpoint first and returns its ID as `checkpoint`.
Wait for `inspectSession.loading` to clear before continuing edits.
Use `inspectScore` with a `revisionId` to read the stored project manifest
without restoring plug-in state or opening media. `inspectSession.automaticRecovery`
reports write activity, errors and the last protected session revision.
Automatic history entries carry `automatic`, `retainedSlots` and `missingSlots`.
They leave variation heads unchanged. Strata keeps up to 12 recent automatic
points per project within a 512 MiB budget for unique score and plug-in
objects. The newest point survives even if it exceeds that budget.
Named versions, sources of explicit restores and shared recordings are
retained separately. Saved archives may still use those recordings.

Versions are local to this user and project ID in the `History` subfolder
of the Strata settings directory. Choose File → Open
from history to recover a local checkpoint, even for an untitled project
that never had an archive. The recovered document has no file association.
The scripting equivalent is `listHistories` followed by `openVersion` with
the selected `projectId` and `revisionId`. Save to keep the current working
state and active variation in an archive. Save As retains the project ID.
Ordinary saves write the current working state and flush the local edit
journal without creating a version. Switching and restoring leave the file untouched until Save, begin a
fresh undo history and stop transport. The history store protects referenced
recordings and kit samples. Plug-in internal libraries remain external.
A recalled clip can reference a managed recording in the local library.

### Export with history

Use `exportHistory` with an absolute `path` to a new folder outside the
history library. The folder contains a single project's local history,
including retained automatic points, named versions, variations and edit
journals. The copy includes a checkpoint of the current score, even if
unsaved. Export leaves the original project, version list and undo alone.

Treat the export as private. It contains discarded edits, source paths,
saved plug-in states and recordings referenced by checkpoints. Edits
alone do not archive media. Plug-ins and their external libraries must
still be available. To restore on another Mac, close Strata, copy the
export's project subfolder into `~/Library/Application Support/Strata/History`
and use File → Open from history. Keep an existing folder with the same
project ID separate. Strata does not merge two copies of a history.
