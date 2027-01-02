# Shared grips and Trimesh rail bends

The editor stores one pair of bends per cube and morph axis.
A projected rail is a slice through the cube. Editing it affects the parallel
rails of that cube. A bend changes interpolation between endpoints. Explicit
guides continue to add displacement after interpolation.

### Using the grip

With the selector active, hover a rail in the Trimesh 3D panel. A grip
appears on eligible spans of at least 32 pixels. Press on the grip to choose
the channels for the entire gesture.

| Gesture | Effect |
| --- | --- |
| Drag | Set phase and amplitude to the same bend, starting from phase |
| Option or Alt + drag | Change phase only |
| Command on Mac or Ctrl elsewhere + drag | Change amplitude only |
| Shift during drag | Use one tenth of the normal movement |
| Vertical wheel during drag | Change sharpness |
| Right click or double click | Reset the chosen channels |
| Escape | Restore the pair from the start of the drag |

The grip follows phase. In amplitude mode it turns gold and the local 2D
cross-section previews the change. Release publishes the mesh and refreshes
the surface. A drag creates no guides. Existing phase, red or blue guides
can move the projected path, so the editor skips grips on those cubes.

### Implementation order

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

For a flat channel the extra displacement is 0.25 times the difference
between the bent and linear progress. A stored lift flag preserves the
offset through later endpoint edits. Lifted amplitude stays within [0, 1].
A hidden phase lift may pass through zero before final cyclic wrapping.
The editor tests the current projection against nearby rails, including
interior extrema. This is a bounded subdivision test on the visible slice.
It cannot certify every hidden morph position or account for displaced
neighbours with guide curves.

To promote a phase bend, select a vertex and use **Convert phase bend to
guide** in the phase attachment menu. This requires a single unassigned
target in a one-dimensional time mesh with consistent phase span. Check
the prepared guide table against the original displacement at every
address, including the preceding held sample, before creating a resource.
Reject differences over 0.0005 normalized phase. Keep amplitude native
because the playback and editor paths scale amplitude guide offsets
differently. One undo restores the pair and removes the resource.

### Responsibility review

GraphSerializer (1409 lines) owns canonical JSON precision. Its rail
exception prevents five-decimal rounding from erasing shallow bends.
GraphCommandDispatcher (885) and NodeEditorCommandService (882) only
route the new operation and report the result. PhaseBendConversion owns
eligibility, sampling, error checking and the graph edit. Panel (1353)
continues to compose path offsets into existing buffers. TrimeshRailEditor
owns capture and neighbour checks, keeping them out of the shared panel.

### Verification

The standalone fixture `scripts/fixtures/cycle-v2-agent-trimesh-rail-bend.json`
checks that the document stays clean during two moves, becomes dirty on
release, preserves guide counts, and supports undo and redo. A separate
graph export confirmed one linked bend with unchanged guide data. The GL
adapter converts logical diameters to CommonGL's 2x reference pixels.

The focused checks passed in Cycle 2, the shared rasterizers, Strata and
the Reverb, Maximizer and Distortion editors. The full Trimesh run had
eight failures, all reproduced at the same assertions on the clean branch
base f6aac622. These cover existing colours, layout, selected vertex curve
and Bright Lead phase velocity.

An optimized local slicer benchmark timed 21 batches of 128 slices through
a regular mesh with red and blue fixed at 0.57 and 0.61. Each active axis
was bent on every cube. Values below are median and p95 microseconds per
slice across batches, including ordering and excluding waveform baking.

| Cubes | Straight | Linked time | Independent time | Independent on all axes |
| --- | --- | --- | --- | --- |
| 8 | 0.877 / 0.945 | 0.955 / 1.054 | 0.959 / 0.996 | 1.306 / 1.420 |
| 128 | 13.570 / 16.332 | 15.280 / 18.307 | 15.085 / 15.636 | 20.308 / 24.378 |

Compare columns on the same machine. These are isolated slice costs.
The prepared voice tests separately check allocations and work counts.
