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
