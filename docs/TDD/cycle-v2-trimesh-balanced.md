# Balanced Trimesh editor

![Baroque Flute Time Trimesh with the morph surface and vertex controls](figures/cycle-v2-trimesh-balanced.png)

The approved two-preset study puts layer settings in the header, the active
axis above the surface, morph tools alongside it and selected vertex fields
in a separate inspector. Keep the full-width slice, stable seven property
slots, 140 px of travel at normal widths, and a shorter static editor. Static
mode retains a route back to dimensional editing. Give the surface the width
left after the two control columns. Check 1000 × 700 and 1400 × 900.

## Ownership and verification

- TrimeshLayout provides geometry for paint, routed controls and automation.
  Move region construction out of TrimeshWidget (982 lines). Keep Envelope's
  existing profile, GL host, mesh model, keyboard shortcuts and graph schema.
- Replace the output footer and on-cube padlocks. The knob uses the same
  parameter gesture, with units from Cycle DSP. Link buttons invoke the
  established link commands and show whether the rail ends move together.
- The ruler uses the panel's horizontal transform and the current primary
  axis. Like the morph slider, down and movement change the local preview and
  its dependent slice only. Release uses the same editor command. No second
  transport, graph copies, mesh rebuild or hit-target rebuild per movement.
- Keep panel selection and vertex navigation on the existing selection
  service. Visually enlarge the curve points by 15% without changing picking.
- Exercise real pointer targets across axes, output edits and undo, vertex
  selection, dimensionality, and the two preset sizes. Compare surface rebuild
  counts through scrubbing. Check the static editor and existing shared controls.

## Implementation review

TrimeshWidget now has 816 lines and retains preview and panel coordination.
TrimeshLayout owns region construction. TrimeshControlsComponent delegates
individual pointer, focus and keyboard events to TrimeshControlTarget.
NodeCanvasAutomationInspector remains large at 1,352 lines. Its change adds
two target names and delegates content bounds to the same layout, keeping
gesture logic in the editor.

Verified Baroque Flute and Alto Sax 2 at both sizes. Scrubbing each primary
axis left surface rebuild counts unchanged. The hosted test also checks
graph publication, undo history and unrelated state during movement.
The playhead fixture checks selection and highlight together through both
navigation directions. Output gain and spectral range each undo in one step.

The broader Trimesh, dimensionality and property control suite still has four
failures reproduced before this work. They concern phase and heatmap colours,
the topology snapshot's curve value, and the Phase Velocity Spy sample.
