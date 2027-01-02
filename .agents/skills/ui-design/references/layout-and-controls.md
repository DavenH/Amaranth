# Layout and controls

## Choose the control

Trace one real edit to the result. For a parameter that only stores metadata,
make that scope clear. Consider whether a user can grab the object directly.
For example, offset and duration describe one window on a waveform. Move it
as a unit, trim its edges and preview the result throughout. Try a rotary
control for clip gain or piano keys for root note. Retain numeric entry where
exact values matter. A form that mirrors the data model deserves another pass.

Try the edit in context before adding a modal. Preserve access to anything
the user needs to see or hear during the edit.

## Sliders or knobs?

Ask what the user needs to see **between edits**, then how they will move
the value. Start with the familiar control for that task in the product.

- **Choose a slider for an axis.** Use it when direction or position has
  spatial meaning, when labelled ticks must remain visible, or when users
  need to point directly at a destination. Match the track orientation and
  polarity to the space it controls. Cycle's morph sliders express coordinates
  along axes. Preserve that relationship even in a compact layout.
- **Choose aligned sliders or faders for comparison.** Give related tracks
  common endpoints, reference marks and scaling so the eye can compare
  positions immediately. A bank of mixer faders makes relative levels easy
  to scan.
- **Choose a knob for an independent amount in limited width.** Its roughly
  square footprint leaves room beside it for other controls or a plot.
  Relative up/down adjustment can be comfortable where side-to-side travel
  is awkward. A compact knob should reveal its exact value and unit on hover
  and during adjustment. Use a value tooltip if the dial lacks a readable
  readout. Keep the value accessible from the keyboard too.

Compare the complete footprint including labels, ticks, readouts and gaps.
Try a typical small correction and a sweep near the screen edge. Minimise
unnecessary hand travel while preserving useful precision. A knob can have
a long, precise drag despite a small face. A slider can make two nearby
settings easier to **read** even when both controls are equally easy to
**set**. When width is tight but a scale still matters, try a vertical fader
or reflow the layout before sacrificing the scale.

## Control geometry

Check these independently on important controls.

1. **Visual footprint** — how large it looks and how much emphasis it receives.
2. **Hit target** — the area that can reliably acquire hover, focus, or a drag.
3. **Manipulation mapping** — how pointer, wheel, and keyboard movement map to
   value changes, including fine adjustment.
4. **Value indication** — how precisely position, fill, text, or markers reveal
   the current value.

Do not enlarge all four merely because one is inadequate. A compact slider can
have a larger invisible hit target and a long relative drag range. A large knob
can remain coarse if its mapping is poor. A large thumb can be easy to grab yet
hide the value it is meant to indicate.

For continuous controls, check the following.

- Make the indicator's exact reference point unambiguous.
- Centre grip marks, dots and notches on the painted thumb in both axes.
  Treat even a half-pixel drift as a defect unless the offset has a clear
  purpose. Derive each mark from the same floating-point centre, accounting
  for its full width and height. Check opposing margins at 1× and 2×,
  especially when mixing odd and even dimensions.
- **Keep nested curves concentric.** When a rounded panel corner closely
  wraps a knob, centre the corner arc on the painted dial. Set the corner
  radius to the dial's outer radius plus the desired gap. Check that the
  gap stays even as the curve turns from one edge to the next.
- Keep the thumb small relative to the usable track, or add a hairline, notch,
  fill boundary, or nearby numeric readout that shows the exact value.
- Calculate usable travel after subtracting the thumb radius and end insets.
- Provide enough pointer travel for the meaningful value resolution.
- Add a discoverable fine-adjust gesture when ordinary travel is insufficient.
- Support keyboard adjustment and show the value during precision work.
- Expand thin hit targets into free space. Check where adjacent targets compete.

## Allocate precision where it matters

Start with representative edits. Ask which value someone commonly wants
exactly, which two nearby values they need to distinguish, and which two
objects they might grab by mistake. These call for different remedies.

### Exact values

Give meaningful landmarks such as unity gain, centre pan or an original
position a predictable way to land exactly. Use a detent when people often
aim for the landmark during a sweep. A reset action can suit an occasional
return to a default. A visual tick alone only helps locate the value.

For a 0 dB detent, approach from above and below. Verify actual unity gain,
including after release. Try the smallest useful cut and boost. Keep the
capture region narrow enough to cross smoothly and allow fine adjustment
or exact entry inside it. Avoid making a display rounding interval into
an unintended dead zone.

### Continuous ranges

Choose what equal distances should mean. Use linear spacing for equal
differences, logarithmic spacing for equal ratios over a positive range,
or a domain-specific curve when sensitivity varies. Preserve the full range.
Measure the travel between useful neighbours near the low end, middle and
high end. A good average across the range can hide an unusable region.

For a 20 Hz–20 kHz frequency control, give 20–200 Hz, 200 Hz–2 kHz and
2–20 kHz equal travel. With 300 px of travel, the octave from 20 to 40 Hz
gets only 0.3 px on a linear scale and about 30 px on a logarithmic scale.
Verify that an octave higher in the range gets the same travel.

Keep the pointer, ticks, numeric entry and readout consistent with the
mapping. Display the actual frequency in Hz or kHz with enough digits to
distinguish useful changes. Check formatting and entry across the unit
boundary. When revising a control, verify that existing presets and
automation still produce their intended values.

Try normal drag, fine drag, wheel and keyboard where supported. Common
targets should be easy in the ordinary gesture. Reserve fine adjustment
for refinements. Check that the indicated, committed and applied values agree.

### Competing spatial targets

Size precision editors from the closest targets in a realistic dense case.
Measure their separation in the rendered workspace after labels and chrome.
For example, test grabbing either of two nearby curve points and the segment
between them. If hit regions compete, give the editor more drawable area on
the crowded axis, open it larger or offer zoom around the target. If targets
coincide, provide a way to disambiguate them. Show which target will respond
before the press and keep it acquired through the drag.

## Vertical centring

For every single-line field, button, badge and labelled row, measure the top
and bottom gaps from the visible ink to the control’s inner edges. Check text
and icons separately at 1× and 2× in each supported height. Use representative
mixed-case text with ascenders and descenders. Aim for equal gaps within one
physical pixel of rounding. Inspect and explain any optical adjustment.

Derive placement from the control centre and font metrics. A fixed top inset
or a centred component rectangle can still leave glyphs visibly high or low.
In JUCE, check justification, text indents and borders together. For editable
fields, compare the same string as an unfocused placeholder, focused hint
and typed value. The baseline and leading edge must stay put. Check the caret
and selection too. Add a rendered regression assertion for recurring drift.

## Inline value editing

Keep text stationary when a label enters or leaves edit mode. Preserve the
typeface, size, baseline, alignment and padding. Compare the same value at
rest, selected, and after commit or Escape. Entering edit mode must keep
the glyphs and neighbouring controls in place.

Keep units, prefixes and explanatory text outside the editable value.
Select just the number and leave the unit visible in a stable position.
Check fractional values, keyboard entry, paste, cancellation and focus loss.
Verify selection, caret and button contrast in each theme, including dialogs.

## Space and density

- Reserve the largest region for content whose shape, comparison, or direct
  manipulation benefits from area.
- Size simple controls by the information and precision they require.
- Remove repeated nested insets. Padding should belong to one clear container
  boundary. Check for accumulation at each child.
- Measure a repeated row from its visible divider to its outer edge. When
  the design calls for balanced padding, assert the opposing margins there.
  Measuring inside a padded child can hide an uneven result.
- Use a small spacing scale consistently. Similar gaps imply grouping. Larger
  gaps or separators mark a genuine change of section.
- Look for central voids, one-label rows, sparse columns and padding that
  separates related information.
- Measure icon and keycap padding from the visible glyphs. Peer glyphs
  should have comparable apparent outer insets. For a multi-glyph keycap,
  preserve those outer insets and put remaining space between glyphs.
- Share a row when controls are short, closely related, and still readable.
  Do not compress unrelated controls merely to increase density.
- Align repeated labels, values, tracks, baselines, and section edges. Optical
  adjustments should account for visible shape without moving a shared edge.
- Count visible working units at the smallest supported window size. Compare
  empty, populated, expanded and overflowing layouts. Keep major regions
  recognizable when empty and put creation targets where new items will appear.
  Collapse inapplicable panes and give the space back to the primary view.
  Cap growing lists and verify that the last item is reachable.

For a crowded or sparse layout, annotate the container, sections, drawable
content and gaps. Name the job of each large gap. Keep space for scanning,
grouping, pointer safety and calm. Try changing the number of visible items
or the plot size before increasing padding. Treat a persistent empty region
and a pane that has no role in this mode as different cases.

## Sharing and reclaiming editor space

Ask what must stay visible or operable during the next edit.

- **Full screen:** Offer an obvious maximise and restore action when extra
  area reveals more useful context or separates competing targets. Strata's
  sequencer benefits from seeing more tracks and bars together. An edit
  history list that merely gains longer rows has little reason to expand
  this way. Restore the prior pane layout, selection and working position.
- **Split view:** When people compare related content or alternate rapidly
  between editors, keep both open. Provide a draggable divider so either
  view can take more space as the work changes. Make its hit area forgiving
  and show a resize cursor. Check both extremes for usable controls and
  keep the subject in view during the drag.
- **Modal:** A large browser can borrow the whole workspace when choosing
  a replacement preset already interrupts editing. Keep audition available
  if it informs the choice. If users need to keep editing or comparing
  against the underlying view, prefer a non-blocking arrangement.

Zoom changes the scale of the content. Expanding the editor changes the
area available at a useful scale. A sequencer may need both.

## Toolbar scope and alignment

Choose the parent that users perceive. A panel-wide bar aligns to the panel,
a local bar to its section. A centred group can be wrong if it sits inside an
arbitrary intermediate rectangle. Distinguish a centred reference from a
leading tool group and a trailing action group. Let flexible gaps absorb size
changes before moving the reference or shrinking the working view.

Measure the union of visible labels, glyphs, dividers and control shapes
separately from hit targets. Record the parent, occupied bounds and four
outer gaps on the comparison capture. For centred groups, check centres and
opposing insets. For anchored groups, check the anchor and required clearance.
For flush edges, check for a seam. Verify shared row baselines and apparent
edges. Test these relationships with short and long values, empty and full
rows, and the overflow transition. Check access to the last item.

For uniform peers, derive the position once. For instance, use the same
local offset for compatible input and output ports. Connect different node
types on a common row and inspect whether the cable stays level. Test the
relationship even when each port fits its own node.

## Physical proportions

When a component depicts or borrows from a familiar object, preserve the
relationships that make that object recognizable. Start from the reference's
aspect ratios, repetition, overlap, and hierarchy, then adapt only as required
by the task.

- Do not independently stretch subparts to fill arbitrary bounds.
- Keep repeated units on one scale and distribute remainder space outside the
  object or into a deliberate scroll, zoom, or overflow strategy.
- Test the extreme available sizes, not only the designer's preferred window.
- If fidelity and legibility conflict, document the specific adaptation and
  preserve the reference's most diagnostic relationships.

For example, a piano keyboard should derive black-key position and both key
widths from one key geometry. Check the key shoulders at each accidental,
including mirrored groups and the rotated layout. Give most of a stereo
meter’s width to its two scales and their readable separation.

When borrowing a physical reference, name the property being matched, such
as the reading point of a fader or the edge where light catches. Inspect it
beside the reference. Omit incidental branding and hardware detail. Check
that shadows, masks and strokes preserve the intended silhouette.
