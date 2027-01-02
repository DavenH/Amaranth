# Inlay · Strata sampler

Inlay is a general-purpose Amaranth VST3 instrument. Use Strata's native
editor with the Samples browser, or open files and folders in Inlay.
Press Space or click **Play** to audition the trim, click the waveform to start partway
through it, or play the keyboard. **Stop** ends the preview. Drag either
copper marker to trim. Use **Review** to visit a flagged root and **Accept**
to keep it, or choose a different Root. Choose **Apply map** or **Cancel**.
Map history lives in the open editor. Command-Z undoes a map edit and
Shift-Command-Z redoes it.
Use the wheel over keys or zones to zoom around the pointer, the scrollbar to pan,
and **Fit** to see all 128 notes.

![Inlay with a two-layer velocity map and the selected sample's waveform](figures/inlay-editor.png)

Name velocity layers with a matching pitch and an upper velocity token
such as Key_D3_v63.wav and Glass_D3_v127.wav. Auto-map fills the outer
edges. Drag horizontal edges or use the two Velocity fields for exact
limits. Adjacent layers stay connected. Outer edges may leave silent
velocities. Gain is local to the selected rectangle, from -60 dB (mute)
to +12 dB. Key splits apply to the entire stack at one root.

## Editor refinement

Keep local changes local. A Root edit preserves valid splits on surviving
neighbours. Only Auto-map resets all splits. Offer possible Low and High
values, an explicit way to accept a flagged root, and an import consequence
which remains visible when browsing a staged map. When no pitch is available
use Strata's C3 convention for filename hints and show the actual resampling
fallback without writing the Timestretch parameter.

A click on the plot auditions from that position. Only visible trim handles
own a trim drag. Use millisecond ticks on short sources. Preserve the key map
view centre during window resizing. Route command-Z and shift-command-Z to
local history outside of text entry and import previews.

Share Strata's existing SVG path registry, renderer and button through the
library. Keep the 30 × 28 target and 20 × 20 canvas (5 horizontal and 4
vertical inset, 16-unit artwork). Undo and redo use mirrored bent arrows,
zoom uses magnifiers with minus and plus, and audition uses the accent
triangle and stop square. Use the same dimensions for a folded page with
an audio trace (sample files), an open tabbed folder (folder import) and
linked loops (relink). Give each an accessible action name. Show Light
and Dark on a shared segmented control. Skin names remain internal.

Replace the miniature peak paths with cached monochrome density images.
Share Cycle 2's reference heatmap in WaveformImage. Prepare the mask once
per source during decode and apply the zone tint at paint time. Keep the
main heat palette and halo unchanged. Spell out cent and cents on both the
detected pitch and tuning correction.

## Envelope and playback

![Inlay's amp envelope in the dark and light skins](figures/inlay-envelope.png)

Follow Cycle 2's linear envelope with fine subdivisions, stronger major
lines and a cool-to-warm change at the release handle. Keep the grid
untextured. Clip the shared effects pigment wash to the area under the
curve at low opacity and keep it fixed while dragging. The envelope and
four equally spaced dials share the same insets. Keep the import actions
clear of the appearance selector at minimum width.

Show a single editable amp envelope in the side panel. Filled points set
stage times and sustain. Drag a segment or its hollow grip to bend it, use
the wheel to adjust sharpness and double-click to straighten. Segment widths
follow the dial scales down to zero width. A zero attack is vertical and
starts at full gain. A seek into a sample still gets a brief fade. Release
begins at the actual note-off level. Keyboard and waveform auditions leave
the edit selection alone. Repeated waveform clicks can overlap.

Keep the Light/Dark selector compact. Reserve the full source's digit
width for each trim readout, with fixed precision and units during drags.
Stretch the cached density, halo and pitch line through a window resize.
After 120 ms without a new size and with the mouse released, prepare a
replacement on the waveform worker. A new source clears the old image.

### Timestretch

Timestretch holds duration across pitches. Keep the original cycles host ID
and Cycles patch key. The preview beside the switch spans one cycle. Teal shows the outgoing gain and copper
shows the incoming gain. Both curves use the playback mix function.
At 0% the reads switch halfway through the cycle. At 25% and 50% the
guides enclose one quarter and one half of the cycle, respectively.
Check the curves during a slider drag in both themes. Turning off
Timestretch or picking an unpitched source hides the crossfade controls.

## Build and verify

In Strata, choose **+ Plugin → Inlay**. An existing catalog entry uses
the regular build picker. Before the first scan, the instrument menu
looks for Inlay.vst3 alongside the host build, in this workspace's
plug-in presets and under the standard VST3 roots. Selecting it scans
just that bundle in the existing scan worker. Abandon the pending insert
if the track disappears or its instrument changes during the scan.
Building Strata in a plug-in preset also builds Inlay.

On macOS choose **inlay-release** in Conductor's Run menu. The action builds
Inlay and Strata in Release mode and runs `python3 scripts/run_inlay.py`. The launcher opens
a new Strata project with one instrument track and the native Inlay editor.
It uses the new process's session and a temporary plug-in catalog. The
workspace VST3 stays in the build directory. Press **B** in Strata to browse
samples or drop a folder directly onto Inlay.

To build and test manually, run the following from the repository root.

```sh
cmake --preset plugin-debug -DBUILD_DAW=ON
cmake --build build/plugin-debug --parallel 10 --target Inlay InlayTests AmaranthDaw
build/plugin-debug/inlay/InlayTests
```

Pass an existing absolute directory to InlayTests to capture both editor
skins. To smoke test on macOS, supply the absolute path of a one-second
44.1 kHz middle C test tone in `TONE`. The probe opens the VST3 editor,
sends a browser drop event for frames [100, 4510) and checks both output
and subsequent silence.

```sh
build/plugin-debug/daw/AmaranthDaw_artefacts/Debug/Strata.app/Contents/MacOS/Strata \
    --probe-sampler "$PWD/build/plugin-debug/inlay/Inlay.vst3" "$TONE" --temporary-catalog
```

## Disk playback

Use decoded float bytes across the resulting map. At or below 256 MiB
retain resident buffers. Above it cache 250 ms from each playable start,
including interpolation and cycle margins. Keep very short files resident.
Make this a storage decision on import, relink or restore, independent of
the saved instrument sound. Analyse one whole file at a time and discard
the tail. Render the selected full waveform on its existing worker.

The shared library owns cached PCM, file validation and independent read-ahead
lanes. Reuse JUCE format readers on a worker. JUCE BufferingAudioReader takes a
lock in readSamples, so publish pages through the existing prepared slots
instead. Requests contain numeric source IDs and absolute page numbers.
Protect each page with neighbouring frames so both pitch-synchronous reads and
polyphase interpolation are continuous across boundaries. Real-time callers
never wait or allocate. Offline rendering can wait for the worker. Retire file
readers off the callback and reject obsolete data after source changes.

Inlay owns its 32 voices, thresholds, pitch and trim policy. Strata can supply
its own policy and cursor count. No changes to Strata clip playback here.
Compare streamed output against resident PCM including simultaneous notes,
cold seeks, trims, source replacement, cycle and resampling modes, restore and
offline rendering. Test the automatic switch around the exact byte threshold.

### Shared implementation and checks

The 39-line prepared-slot exchange moved from effects to lib. Reverb,
Distortion, Inlay and the stream worker all use that implementation.
SampleStream adds 280 lines of implementation and 67 lines of declarations.
It has no instrument or DAW dependency. A player registers file metadata
before publishing a map and supplies one lane per independent cursor.
The loader owns the attack buffer and the worker owns all page reads.

Inlay's Instrument grew from 409 to 481 lines for storage selection,
Playback from 200 to 240 for windowed reads and Editor from 707 to 751
for asynchronous trim changes. The former map limit on decoded length
now counts retained frames. Four 64 MiB decoded zones stay resident.
Adding one second of stereo audio switches all five to cached starts.
The comparison test checks both channels against resident playback at
48 kHz with simultaneous octave shifts, a nonzero trim and a tail seek.

## Current scope

The instrument keeps 32 voices and supports mono and stereo sources of
up to 32 million frames per file. The 128 million frame safety limit applies
to retained audio after caching. Each lane prefetches a second page of
16,384 frames. A late page silences only the affected voice until its next
available block. MIDI timing advances through the gap. A waveform seek
waits for the chosen frame. A failed read ends that voice. Changing the start of a
streamed sample rebuilds its attack before publishing the edit. State stores
absolute file references and period tracks. Loading a project decodes those
files synchronously. Moved files need relinking. Publishing a new map stops
active voices. A single drop adds or replaces a root and velocity pair.
Multiple files or a folder propose a replacement map.

Timestretch uses two reads one local period apart, with a smooth crossover
over 25% of the period by default. Untracked files use ordinary resampling.
Analysis covers the source file even for trimmed regions. The first version
interpolates across gaps in the period track. Transient protection, local
confidence handling and listening checks on acoustic instruments remain open.
The synthetic suite measures pitch and duration independently and exercises
chromatic mapping, file recovery, preview cancellation, waveform seeking,
trim history, pitch confirmation, fallback controls and keyboard framing.

## Edit a map

Keep the browser in Strata. Its normal sample view and hosted editor can
coexist. The kit picker in `Workspace::chooseKitSample` has a different
modal lifetime. Preserve that path.

- Drag files or a folder onto the map. Offer **Send to Inlay** for an obscured
  window. Bind the destination to a specific track and instance. If ambiguous,
  let the user choose. Cancel if that instance disappears.
- `SampleBrowser::getDragSourceDescription` describes one file and its
  selected region. The in-process `ISampleEditor` extension transfers
  source-frame bounds and theme. Only whole files and folders can use native
  transfer across process boundaries. Verify helper-hosted drops manually.
- Preview a folder as a replacement. A single file adds a zone or proposes
  replacing a matching root. Show the actual impact before committing.
  Cancel restores the prior instrument, selection and viewport. Apply makes
  one undoable edit. Avoid replacing manual splits on unrelated zones.
- Decode and analyse on workers. Reuse the filename and velocity rules behind
  `Multisample::parseRanges` and `Util::extractPitchFromFilename`. Check each
  file with `PitchTracker` and retain confidence, detected note and cents
  separately from the assigned root. Flag conflicts and unstable or unpitched
  material. Preserve a manual choice across reanalysis and project reload.
- Split at the midpoint between distinct roots, ties to the lower root. This
  minimizes semitone distance for equal-quality samples. Keep velocity layers
  separate. Flag duplicate roots with unresolved velocities. Do not change
  Cycle 1's existing range policy. Persist sample references, ranges, trims,
  tuning, playback settings and envelope. Allow missing assets to be relinked.

## View and interaction

Follow Strata's Fold or Mesa skin when hosted. Offer a local override for
other hosts. Keep skin, scroll and zoom out of sound presets and undo.
At 1200 × 675 including the host browser, reserve 212 px for the browser
and 302 px for playback and envelope controls. Keep the waveform flexible.
Place A, D, S and R above the dials, values directly underneath. Use full
names for accessibility. Omit redundant sample counts and static instructions.

- Share the Amaranth keyboard and `VectorKeyPainter::stripPosition` used by
  Strata's clip editor. Use Silver for Fold and Ivory for Mesa. Derive zone
  edges, root markers, key hit tests and highlights from one transform.
  Label MIDI 60 as C3. Cover the full MIDI range in production.
- Zoom the map and keyboard together about the pointer. Buttons center on the
  selected note. Provide horizontal pan and Fit. For chromatic sets, open
  close enough to read sharp names and acquire one note. Hide overlapping
  labels in overview. Suppress split handles between consecutive roots.
  Zoom and pan must preserve the sounding note and all split positions.
- Use Cycle 2's density mapping and subtle halo in the central waveform.
  Share the coverage and heat path in `ReferenceWaveformPreview.cpp` and
  the cached `waveformShadow` in `ReferenceWaveformView.cpp`. Extract the
  reusable parts beside `PairedWaveformDensity` and have both products call
  them. Remove superseded local helpers. Keep the foreground at device scale
  and the soft backing at logical scale. Invalidate by source, viewport,
  size and scale. Recolour without reanalysis. Cursor updates reuse caches.

## Playback proof

Start with a resampled reference and compare a pitch-synchronous voice on
the same trim. Advance source time independently of target phase. Align
neighboring periods before blending. Evaluate a quarter-period overlap as
a starting point. Protect attacks and handle low-confidence regions without
forcing a periodic interpretation. Keep stereo channels phase coherent.
Precompute analysis off the audio thread. Use bounded voices and immutable
prepared assets with reclamation off the callback.

Verify duration and pitch separately for notes above and below the root at
different output rates. Listen for attack loss, octave errors, beating,
seams and stereo drift on sustained, vibrato, decaying and noisy inputs.
Exercise rapid retriggers, release tails and replacing a map mid-note.
Compare both skins at 1× and 2× with one sample, sparse roots and a sample
per note. Check import, conflict correction, cancel, undo, redo and project
reopen in Strata. Test native dropping from outside Strata as well.

## Audition, curves and layer editing

Share Cycle's Kaiser sinc rows, fractional lookup and vector dot product.
Keep oscillator wrapping local. For sample reads constrain support to trim,
pad stream pages by the filter radius plus period excursion and select a
prefilter for the actual pitch ratio. Prepare all tables outside rendering.
Compare alias rejection, stereo timing, page seams and retrigger continuity.

Keyboard and host notes audition without editing selection. Space toggles
the selected preview. Keep released voices alive across retriggers. Share
wheel anchoring across keys and zones. Display one interactive envelope
using Strata automation segment grips, bends and sharpness for both drawing
and gain. Preserve old parameter order and linear defaults. Edit gain per
zone and show actual velocity splits on the keyboard map. Check undo, saved
state, narrow and wide layouts, and both skins. Retire the Hermite fallback,
duplicate envelope overlay and hard preview voice cut.
