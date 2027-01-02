# Inlay · Strata sampler

Inlay is a general-purpose Amaranth VST3 instrument. Use Strata's native
editor with the Samples browser, or open files and folders in Inlay.
Click **Play** to audition the trim, click the waveform to start partway
through it, or play the keyboard. **Stop** ends the preview. Drag either
copper marker to trim. Use **Review** to visit a flagged root and **Accept**
to keep it, or choose a different Root. Choose **Apply map** or **Cancel**.
Map history lives in the open editor. Command-Z undoes a map edit and
Shift-Command-Z redoes it.
Use the wheel over zones to zoom around the pointer, the scrollbar to pan,
and **Fit** to see all 128 notes.

## Editor refinement

Keep local changes local. A Root edit preserves valid splits on surviving
neighbours. Only Auto-map resets all splits. Offer possible Low and High
values, an explicit way to accept a flagged root, and an import consequence
which remains visible when browsing a staged map. When no pitch is available
use Strata's C3 convention for filename hints and show the actual resampling
fallback without writing the Cycles parameter.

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

## Build and verify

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

## Current scope

The instrument keeps 32 voices and resident mono or stereo sources. Import
limits are 32 million frames per file and 128 million per map. State stores
absolute file references and period tracks. Loading a project decodes those
files synchronously. Moved files need relinking. Publishing a new map stops
active voices. A single drop adds or replaces a root and velocity pair.
Multiple files or a folder propose a replacement map.

Cycles uses two reads one local period apart, with a smooth crossover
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
and 254 px for playback and envelope controls. Keep the waveform flexible.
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
