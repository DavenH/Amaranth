# Envelope and Trimesh editor alignment

![Baroque Flute Volume Envelope with the morph surface and vertex controls](figures/cycle-v2-envelope-balanced.png)

Move dimension changes into the Morph column so the header has one purpose
selector. Keep the overlay controls on the full-width time curve, the existing
purpose and marker commands, and the static curve beside the inspector. Share
the Trimesh column widths, 140 px minimum slider travel, axis and rail-end
controls, seven property slots, vertex navigation and persistent readouts.
Keep 2D Envelope on the red/blue plane and 2D Trimesh on yellow/red.

Envelope time runs horizontally. Scrub the vertical morph cut using the
surface's zoom transform. Keep the per-voice playback diamonds separate.
Reuse Envelope's morph gesture and undo behavior. Vertex navigation follows
the ordered intercepts of the visible slice and uses the panel's existing
selection path without publishing a mesh change.

Check the 1000 × 700 and 1400 × 900 editors with Baroque Flute and Alto Sax 2.
Cover Static through 3D, selection and marker feedback, Guide edits, linked
rails, keyboard focus, playback and gesture publication. Remove duplicated
mesh geometry, old padlocks and the header dimension label.

## Implementation review

Both editors use MeshEditorLayout (43 → 53 lines) for panel geometry and
MorphControlLayout (88 → 109) for the inspector and morph rows. Each supplies
its own plane. TrimeshLayout (146 → 74) retains Trimesh hit targets. Removing
its duplicate geometry and the separate side panel drawing paths reduced
TrimeshSidePanelRenderer from 713 to 545 lines. TrimeshWidget (816 → 815)
retains its panel bridge and delegates static sizing to MeshEditorLayout.

EnvelopeEditorComponent (1206 → 1217) binds the controls to the existing
morph gesture and command path. Extract its automation encoding into a
presenter before extending that schema again. NodeCanvasAutomationInspector
(1352 → 1355) maps three more named targets to supplied rectangles. Keep
these mappings together until the editor target tables move to their owners.

CurvePanelController (881 → 891) forwards selection and zoom queries to
EnvelopeCurvePanel (1184 → 1227). The latter owns the rasterizer snapshot
and interaction state, so it can select a point without exporting mesh
pointers. Extract grid and section painting before adding more rendering
policy there.

In Baroque Flute, stepping through four points left the document clean and
the rebuild counter unchanged. Each red or blue ruler drag kept the counter
steady through intermediate updates, rebuilt once on release and reverted
with one undo. The morph ruler fixture checks the selected point, highlight,
marker availability, axis isolation and undo.
