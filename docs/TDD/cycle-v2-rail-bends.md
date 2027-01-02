# Shared grips and Trimesh rail bends

In progress. Cube-axis ownership was chosen over independent physical edges.
A projected rail is a slice through the cube. Editing it affects the parallel
rails of that cube. A bend changes interpolation between endpoints. Explicit
guides continue to add displacement after interpolation.

1. Extract grip policy from Strata (PresetMidiEditorAutomation, 269 lines),
   Reverb (SpectralEditor, 621, GainEditor, 299) into lib/Automation. Remove
   client thresholds, grip dimensions and duplicated drawing. Each client owns
   its hit candidates, constraints, invalidation and transaction. Exercise
   threshold, sharpness during movement, reset and degenerate spans.
2. Persist optional cube-axis bends in Mesh. Use shared ControlBend geometry
   for phase and amplitude, evaluating linked amounts once. Keep linear
   geometry for morph coordinates. Check hidden axes, prepared slices, cyclic
   rails, guide composition, round trips and straight path parity. Measure
   direct vs table evaluation and dense slice cost. No allocation or resource
   preparation during playback, no extra slice per column.
3. Edit the projected rail through Trimesh's existing mesh gesture boundary.
   Pick visible segments on down, keep the initial bend and span, preview only
   changed data, validate crossing between endpoints, cancel or commit once.
   Test two movements, downstream change, cancel, undo and unrelated growth.
4. Offer independent amp, linked and phase editing. Explore displacement on
   flat rails and explicit guide conversion. Conversion must preserve the
   trajectory across hidden coordinates and avoid overwriting assignments.
   No automatic resource creation. Independent physical edges are deferred.

### Implementation evidence

Strata and effects share BendGesture and the grip renderer. The main automation
editor is now 264 lines. Reverb still owns coupled band constraints and
session boundaries. Cube bends use sparse immutable data, shared across
property copies. Mesh deep copy also requires the XML codec. The ordinary
and chained voice paths both reduce through the cube.

An optimized microbenchmark compared 21 batches of 262144 exact evaluations
against 257 linearly interpolated samples. Median direct cost was 2.79 and
8.69 ns for elbows (0.25, 0.75) and (0, 1) at maximum sharpness. The table
lost 0.683 normalized units near the extreme endpoint. Keep direct evaluation.
This isolated test does not measure callback latency. Prepared voice tests
cover allocation and slice, sort and bake counts with straight and bent rails.

The 3D editor picks a grip and filters projected candidate neighbours once
on press. Movement tests overlapping spans with Reverb's shared monotone
separation test and renders the local cross-section. Escape restores the
captured pair. Release uses the existing NodeEditorCommandService commit
boundary (one mesh snapshot). The hosted gesture test checks two updates,
surface invalidation, commit and cancellation. The editor service test
checks the immutable committed bend and undo with unrelated graph state.
The existing Panel path owns guide composition. Keep future rail-specific
geometry in the rail model and editor, avoiding new policy in Panel.
