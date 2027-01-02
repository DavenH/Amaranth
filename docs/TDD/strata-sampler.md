# Inlay · Strata sampler

Inlay is the working name for a general-purpose Amaranth VST3 instrument.
The interactive study uses illustrative waveforms and silent playback.
It establishes the editing layout. Playback quality needs listening tests.

## Edit a map

Keep the browser in Strata. Its normal sample view and hosted editor can
coexist. The kit picker in `Workspace::chooseKitSample` has a different
modal lifetime. Preserve that path.

- Drag files or a folder onto the map. Offer **Send to Inlay** for an obscured
  window. Bind the destination to a specific track and instance. If ambiguous,
  let the user choose. Cancel if that instance disappears.
- `SampleBrowser::getDragSourceDescription` currently describes one file and
  its selected region. `mayDragToExternalWindows` blocks native transfer.
  Preserve existing clip drops and source-frame trims. Use native file drops
  for whole files across process boundaries. A selected region needs explicit
  bounds or a rendered asset. Test both local and helper-hosted editors.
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
