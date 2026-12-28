# Shared keyboard finish

Status — Complete

## Ownership

The approved keyboard study v4 pairs Cycle 2 and Fold in silver, Cycle 1
and Oscillo in smoked silver, and Mesa in ivory. All six views use one
vector painter. The painter owns the outline, lighting, cached bloom, grain,
C labels, held edge, hover outline, reference dot and mapped range mark.
Hover follows the sides and playing tip, leaving the back seam intact.
Octave labels use 44% opacity. Cycle 1 uses 14.4 logical pixels per natural
key and keeps the panel width fixed. JUCE retains horizontal ordering,
overlap, hit testing and velocity.
PresetMidiEditor retains the pitch rows and equal naturals. The roll rotates
the key face while the reflection stays above. Products supply palette and
state. Preserve Oscillo's C4 tuner convention and use C3 for the two Cycles
and both Strata views. No changes to audio, transport, or saved note numbers.

## Completion

- Replace sprite sampling and positioning offsets, remove the bitmap switch
  and asset, and delete Cycle 2's separate texture and text passes.
- Preserve audition and range feedback independently of held and hover state.
  Check narrow keys, state transitions, and accidental priority.
- Compare component renders at 1× and 2× across the family. Check backing
  seams outside the intentional silver faces, square bases, rounded tips,
  upper reflections and the soft bloom near the playing end.
- Keep recurring paint work proportional to visible keys. Reuse shading across
  like-sized keys and avoid per-frame texture generation.

Baseline sizes in lines are 75 for VectorKey.h, 181 for AmaranthMidiKeyboard.cpp,
236 for PerformanceKeyboardKeys.cpp and 706 for PresetMidiEditorView.cpp.

## Verification

The shared painter now occupies 30 header and 180 implementation lines.
AmaranthMidiKeyboard.cpp fell to 69 lines, PerformanceKeyboardKeys.cpp to
180 and PresetMidiEditorView.cpp to 691. The application adapters no longer
sample a sprite, compensate for bitmap offsets or draw an extra label pass.
One cached mask each for naturals and accidentals handles repaints at a stable
aspect ratio. The silver finish reuses GrainWash.

Built all four standalone targets. Compared the controls at 1× and 2× and
checked the performance strip at fractional scales. The library, Cycle 2
keyboard and editor, Strata and Oscillo checks passed. Foreground Cycle 1
automation moved the audition note from C3 to B3 and verified note down,
live audio and release. Cycle 2 verified velocity, dragging, release and
meter activity.
