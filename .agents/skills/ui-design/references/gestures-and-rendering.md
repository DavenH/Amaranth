# Gestures and rendering

## Input ownership

Check that the visible affordance, hit area, cursor and actual event target
agree. Allow generous acquisition around a thin mark. Verify a near miss and
an adjacent target. Test the actual routed event. A hover can indicate the
prospective target or preview its relationships without moving a slider,
changing persistent selection, seeking or starting playback.

For a menu bar, open one heading, cross its neighbours without another click,
enter a submenu, dismiss it and resume on the underlying view. Inspect event
routing and redraws. The obscured view should receive neither hover nor
accidental clicks while the menu owns the gesture.

Check keyboard traversal and global shortcuts before the first click. Type
into a search field or inline editor and verify that typing cannot also fire
workspace commands. Commit with Return and issue the next shortcut without
refocusing the app. Repeat with Escape. Verify exactly one intended action.
If the view gets rebuilt, focus the surviving target after teardown. Leave
focus with any intervening prompt. Check the hosted editor as well as the
app when both implement the workflow.

## Continuous input

Preserve selection and grab offset. Resolve selection or duplication before
insertion or movement. Grabbing a handle should leave it in place until the
pointer moves. Switch to fine adjustment and back in one drag. A stationary
pointer must give a steady value through both transitions. Only subsequent
motion should use the new sensitivity. Check several grab points, repeated
small movements, endpoints, release and the undo boundary. Cancel an edit
and verify that even an off-grid value is restored exactly. For two-axis
gestures, mirror the same movement across each axis and compare all four
quadrants at intermediate positions as well as release.

For grid placement, target the cell containing the pointer. Match snapping
to the object, operation and scale. Clamp movement at the nearest legal
limit and preserve spacing within a multi-selection.

## Zoom limits and anchoring

For content that can grow, start at the default size and try to develop it
well beyond the initial view. Can users discover how to reach empty space
and make the first edit past the old end? Distinguish the current content
extent, the navigable range and the legal edit boundary. Check that panning
alone leaves the document unchanged. Try extending into open space and up
to a neighbour, then undo the edit.

Try the full extent with realistic content first. Add zoom when an overview
and a precise edit need different scales. Define the visible span in domain
units for each axis and mode, such as bars across or semitones high.

- **Zoomed out:** Stop at a useful overview. Keep structure readable through
  aggregation or simpler marks. Avoid shrinking the whole project into a
  small part of the viewport surrounded by empty space.
- **On entry:** Frame the subject and enough neighbours for the first common
  edit. Fit new content when useful. Preserve deliberate framing through
  playback and ordinary edits. Provide a quick way back to a useful view.
- **Zoomed in:** Stop when further enlargement loses useful context without
  improving the finest meaningful edit. In a piano roll, three pitch rows
  filling the view leave little context for placing notes. In pitch editing,
  resolving vibrato within ±0.5 semitones can justify a much closer view.

Keep time and pitch independently adjustable where their tasks differ. On a
mode change retain the subject and any still-useful framing. Check the limits
again in a narrow pane and full screen. A fixed magnification factor can yield
very different visible spans.

Anchor wheel zoom at the pointer and pinch zoom at the gesture centre.
Near a useful boundary, gently favour that edge so repeated zooming keeps
the endpoint reachable without perfect aim or corrective panning. Release
the bias as the pointer moves inward. Cycle 1's ZoomPanel allows this per
edge. Choose the relevant edges for each view.

Test the first and last editable items, just inside each edge, and an
interior target. Zoom repeatedly, reverse direction and pan away. Check for
lost endpoints, jumps as the anchor changes and unwanted drift on the other
axis.

## Plots and layers

**Give data a frame of reference.** What should users be able to estimate,
compare or locate along each axis? Choose quiet guides that support those
judgments, such as time divisions, value intervals, a baseline or a meaningful
threshold. Carry the useful landmarks into compact previews. Simplify them
as space shrinks and keep the data visually dominant.

Try an empty lane, a flat line and a single ramp. In an automation preview,
can you tell which bar the ramp starts in and whether it crosses the midpoint
without opening the editor? Check that a curve lying directly on a guide
remains distinct from it.

For plots and curve editors, measure the actual drawable height after
subtracting toolbars, axis text and gaps. Compare it with the height of each
secondary view and the total space reserved for labels. Give the editable
plot the largest share. Try the existing header for view controls before
adding a row. Keep ticks within one compact line of text close to the axis.
Check the gap between stacked plots against the visible tick glyphs and
endpoint handles. Return excess space to the graph, keeping labels legible.

Match intercepts to the mature editor at the same display scale. Measure
the bright centre and surrounding rim separately. Keep the curve visible
through dense runs of points. Use colour and a small size change for active
points, with independent, larger hit targets. Check a near miss outside
the painted dot still starts a drag. Include a regression check for plot
height, axis clearance and marker size alongside the gesture checks.

For layered editor canvases, define one authoritative drawable rectangle and
derive the background grid, image or texture, editable content, overlays, and
interaction mapping from it. Do not subtract padding independently in each
layer. For a uniform grid, assert the first and last intervals, every repeated
interval, and the centre line in production pixels. Checking only line count
does not reveal a shifted domain or oversized terminal cell.

Decide what is anchored to data, the viewport or a temporary overlay.
For controls that mix units, name which dimensions scale with the document
and which need a minimum size on screen. An append target might span one
bar until that becomes too small to click. Zoom through that transition in
both directions. Compare rows ending at the same beat and verify that the
painted target and hit area stay aligned without changing the insertion time.

Transform world objects, labels, attachments, hit areas and masks together.
Pan an object past each viewport edge. It should disappear progressively
unless it was explicitly pinned. At small scales, keep proportions or
deliberately omit detail before labels collide. Check both scroll axes,
rapid pinch reversal and the first few frames after release.

## Colour gradients for data

Use the same pixels to show both **order** and **distinction**. Let a smooth
progression in perceived intensity tell the eye which value is greater.
Use hue and saturation changes to help it separate low, middle and high
regions without additional lines or labels. A physically familiar progression
such as heated material moving through rust, gold and pale highlights can
make the order intuitive. Adapt the direction of contrast to the background.

1. Identify the meaningful bands and where real values concentrate after
   scaling, clipping and opacity. Give those bands distinguishable colours.
   If most samples land in one narrow stretch, adjust the mapping or stop
   positions. Adding hues outside the occupied range achieves little.
2. Render a smooth ramp and representative data on the actual surface.
   Trace silence, faint detail, intermediate levels and peaks. Look for false
   boundaries, brightness reversals, lost edges and saturated plateaus.
   Reserve abrupt transitions for genuine thresholds. Check that the order
   still reads in greyscale.
3. List the theme and view pairs under review and compare identical input
   at the same scale. Keep approved pairs as controls. For example, compare
   the same channel spectrogram in Strata's Fold and Mesa themes. Use Fold's
   Burnt Alum as a reference for how easily levels can be distinguished.
   Mesa can use different hues and still preserve those distinctions.

## Live data and cost

For live indicators, sample what the engine has actually applied. A queue
may contain future events. Choose what holds, decays or clears on release,
stop, source change or reload. Check manual input during playback. Confirm
that a passive update never writes a parameter back to its source.

- Keep overview and detail synchronized over the same interval. Show the scope
  of linked edits and how to make an independent copy. Check live capture,
  preserved extrema and subsequent editability separately after simplification.
- Separate visibility from data collection. Scrolling away or pausing should
  preserve useful history. Where edits invalidate earlier results, distinguish
  stale data from current data until refreshed.
- Compare previews and cached imagery with the detailed view at 1× and 2× and
  across zoom levels. Check physical sample spacing, shared corner masks and
  boundary markers at both extremes. Compare partial and full repaint results.
- Measure the first action after cold launch, feedback delays and frame pacing
  with realistic data. Compare the running UI with the approved mockup in
  matching states, including transient overlays and intermediate gestures.

Keep animated state separate from static resources. Parameter-only gestures
may redraw dynamic overlays, but must not recreate or re-upload an unchanged
background image or texture. Paint exposed margins and base regions
deterministically on every render. Use an opaque fill when their appearance must
not depend on framebuffer history or the number of passes.

For scrolling lists and zoomable canvases, compare work with fixed visible
content and growing offscreen content. Count generated previews, rasterised
objects or invalidated regions. Cull before expensive generation. Keep
required audio, analysis and history independent of viewport visibility.
A cached preview can help during motion. At rest, compare the final image
with a fresh render at the actual display scale, including vector icons,
text and clip edges. Check motion relative to neighbouring objects.
