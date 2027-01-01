---
name: ui-design
description: Design and review application interfaces, control choice, direct manipulation, layout, typography and interaction precision. Use when creating or changing a dialog, inspector, editor, toolbar, meter, keyboard or other user-facing control, including UI added as part of a feature. Use the SVG icon-system skill for multi-icon families.
---

# UI Design

Design the interface as a coherent spatial and interaction system. Do not judge
quality from component bounds or source code alone: the production-size render
and the complete gesture are the source of truth.

## Establish the Design Contract

Before editing, inspect the current UI at its actual display size and identify:

- the primary user task and the content that deserves the most space;
- the relevant visual archetype, platform convention, or real-world reference;
- the product's existing type, color, radius, stroke, and spacing vocabulary;
- the available width and height, resize behavior, and likely localization;
- the states and gestures each control must support;
- mature repository components that already own equivalent behavior or style.

State the intended hierarchy and the few geometry rules that will make it
visible. When matching a platform or reference, compare directly with current
reference screenshots or native controls; do not approximate it from memory.

Name the property to borrow from a reference, such as the exact reading
point of a fader or a material's texture. Carry that property into the working
interface. Leave out incidental branding, decoration and hardware detail.

## Choose the Interaction Before Laying It Out

For each proposed control, trace a real edit to its effect. What can the user
hear, see or do differently? Which object changes? When does it take effect?
If a parameter only stores metadata, make that scope clear. If no useful action
or decision depends on a value, leave it out. Keep this review in the design
work rather than printing an explanation under every control.

Start with the object the user already sees. Can they grab the thing they
want to change? Can related parameters become one gesture? In an audio editor,
for example, offset and duration describe one window over a waveform. Move it
as a unit and trim its edges. Show the result as it moves. Choose a rotary
control for clip gain and piano keys for a root note when these provide better
feedback than typing. Keep compact numeric entry where exact values matter.
Treat a form mirroring stored fields as a reason to revisit control choice.

Try the edit in context before adding a modal. Preserve access to any reference
the user needs to see or hear. Use the host's visual language throughout,
including the less prominent surfaces reached through menus. Inspect the
actual framework defaults for fields, focus, spacing and buttons in context.

## Treat Geometry as Four Separate Contracts

For every important control, distinguish:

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

For continuous controls:

- make the indicator's exact reference point unambiguous;
- centre grip marks, dots and notches on the painted thumb in both axes.
  Treat even a half-pixel drift as a defect unless the offset has a clear
  purpose. Derive each mark from the same floating-point centre, accounting
  for its full width and height. Check opposing margins at 1× and 2×,
  especially when mixing odd and even dimensions;
- keep the thumb small relative to the usable track, or add a hairline, notch,
  fill boundary, or nearby numeric readout that shows the exact value;
- calculate usable travel after subtracting the thumb radius and end insets;
- provide enough pointer travel for the meaningful value resolution;
- add a discoverable fine-adjust gesture when ordinary travel is insufficient;
- support keyboard adjustment and show the value during precision work;
- keep the interactive target comfortably larger than thin visible geometry.

Write an adjustment budget for precision-sensitive controls. Let `D` be usable
ordinary drag distance and `R` the number of meaningful increments across the
range. If `D / R` is too small for intentional pointer placement, do not pretend
the visible track provides that precision: use relative dragging with adequate
gain, a fine-adjust modifier, keyboard increments, direct numeric entry, or a
combination. Test exact endpoints and representative values, not only whether
the control moves.

## Verify Vertical Centring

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

## Allocate Space by Information Value

Treat the panel as a finite budget. Give space to information and manipulation,
not to empty containers.

- Reserve the largest region for content whose shape, comparison, or direct
  manipulation benefits from area.
- Size simple controls by their information content and required precision, not
  by the size of the surrounding panel.
- Remove repeated nested insets. Padding should belong to one clear container
  boundary rather than accumulate at every child.
- Measure repeated rows against the visible edges that users perceive, not
  only against an already-inset child rectangle. A divider-to-content inset
  and content-to-outer-edge inset should balance unless hierarchy deliberately
  calls for asymmetry. Add a geometry assertion for equal opposing margins;
  nested container padding can otherwise make locally symmetric code render
  asymmetrically.
- Use a small spacing scale consistently. Similar gaps imply grouping; larger
  gaps or separators mark a genuine change of section.
- Avoid stranded space: unexplained central voids, one-label rows, sparse
  columns, and symmetric padding that separates related information.
- Judge icon and keycap padding from the visible glyph bounds, not the text or
  component bounds. Peer glyphs should have comparable apparent outer insets;
  for a multi-glyph keycap, preserve those peer outer insets and put the
  remaining space between the glyphs. Do not accept unexplained optical
  imbalance merely because the container or text layout is mathematically
  centered.
- Share a row when controls are short, closely related, and still readable.
  Do not compress unrelated controls merely to increase density.
- Align repeated labels, values, tracks, baselines, and section edges. Optical
  alignment can override mathematical centering when shapes demand it.
- Count visible working units at the smallest supported window size. Compare
  empty, populated, expanded and overflowing layouts. Keep major regions
  recognizable when empty and put creation targets where new items will appear.
  Collapse inapplicable panes and give the space back to the primary view.
  Cap growing lists and verify that the last item is reachable.
- Give frequent actions one obvious home beside their subject. Distinguish
  selecting an item from opening its editor. Combine readout and adjustment
  when they share a scale. Reveal secondary names and actions on expansion.
  Use familiar units and hide internal codes and choices with only one useful
  setting.

Run a space audit: annotate the bounds of the panel, each section, its content,
and each gap. Any large region must have a stated job. If removing a gap does
not harm grouping, scanning, pointer safety, or calm, remove or reduce it.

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
interval, and the centre line in production pixels; checking only line count
does not reveal a shifted domain or oversized terminal cell.

Keep animated state separate from static resources. Parameter-only gestures
may redraw dynamic overlays, but must not recreate or re-upload an unchanged
background image or texture. Paint exposed margins and base regions
deterministically on every render—use an opaque fill when their appearance must
not depend on framebuffer history or the number of passes.

Also compare the occupied content bounds with their available region on both
axes. Flag a repeated group that is pinned to one edge while leaving a large,
unexplained residual area on the opposite edge. Propose a concrete correction:
enlarge the information-bearing view, centre the group optically, redistribute
peer groups, or reduce the container. Mathematical containment alone does not
establish balanced space usage.

For a visually separated toolbar or control band, declare its semantic scope
before laying it out. A panel-wide action bar must align to the panel's content
bounds; a section-local bar must align to that section. Do not centre controls
inside an arbitrary intermediate rectangle merely because the arithmetic is
symmetric there. Choose one legible composition: tightly wrap the occupied
visual bounds with shared insets, distribute the controls across the declared
scope, or centre their occupied bounds within it.

Measure a bar's occupied visual bounds as the union of its visible labels,
icons, dividers, and control shapes, separately from hit targets. Check all four
residual insets between that union and the bar. Opposing insets should balance
unless the design contract names an intentional asymmetry, and visible controls
must not touch a border or divider unless a flush edge is intentional. Within a
row, align peer control tops, bottoms, or centres and align peer heading
baselines; containment and non-overlap alone are insufficient layout tests.

When space is scarce, allocate it in this order: required content and legibility,
minimum usable control geometry, recognizable proportions, group separation,
then flexible breathing room. Leftover space belongs to the component that can
turn it into more information or manipulation precision; it should not be split
equally by default.

## Preserve Recognizable Proportions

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
widths from one key geometry; it should not make white keys squat merely to fill
the allotted height. A stereo meter should give most of its width to the two
scales and their readable separation, not to an unassigned central gulf.

## Build Hierarchy Without Waste

- Use the fewest significant figures that preserve useful precision for the
  task. Omit trailing fractional zeros and suppress negative zero. Round for
  display only, keeping the full value for editing and storage.
- Size fields against realistic values and the longest valid signed or
  fractional value. Compare the occupied text width with the field on screen.
  Give excess width to the editable content.
- Read the rendered copy as a practitioner. Use familiar names and units
  (e.g. `smp` for sample positions in Strata). For pitch intervals use
  `semis` or `semitones`. Never abbreviate to `st`. Never use slashes as visual
  separators. Use spacing and alignment for related values and breadcrumbs
  for hierarchy. Preserve literal characters in user content, paths and units.
  Remove redundant headings, sublabels, identifiers and totals that do not
  help the current decision.
- Verify column values against real content. Keep display names distinct from
  storage paths and avoid repeating a type in both the name and type columns.
  Check that reported types agree with the reader when extensions can mislead.
- Use plain ASCII for incidental UI punctuation and vector paths for icons.
  Preserve Unicode in user content, localized text and meaningful symbols.
  In JUCE, narrow string literals passed to `String` must be ASCII. Decode
  UTF-8 explicitly with `juce::String::fromUTF8` or construct a symbol with
  `juce::String::charToString`. Check menus, tooltips and transient labels in
  the running app for garbled text and missing glyphs. Check the debug log
  for string conversion assertions and fix them before sign-off.

- Use size, weight, contrast, and spacing before adding boxes, gradients,
  decoration, or extra text.
- Keep typography legible at normal zoom. Use a small, intentional type scale
  and reserve emphatic sizes or weights for meaningful hierarchy.
- Prefer concise labels near their controls. Put transient explanations and
  operational guidance in the product's established console or help surface
  when one exists; retain local text when it is required to understand a risky
  or unfamiliar choice.
- Omit subtitles that restate a selected tool, plugin, or view's identity or
  category. Apply this across the product family. Put quantities and units
  inside the chart they describe, leaving the header for actions and status.
- Do not add persistent sublabels that narrate an obvious state already shown
  by the control, such as saying that an unchecked resource is absent or that
  an enabled curve is active. Express ordinary state through the control,
  selection, value, or availability itself. Reserve local secondary text for
  information the user cannot otherwise infer; route transient progress,
  errors, and guidance through the established status or help surface.
- Design icons for toolbar actions. Check existing product SVGs first.
  Avoid rows of outlined, rounded text buttons. Reserve text for names,
  quantities and choices that need words. Give icons accessible names,
  clear state cues and brief contextual feedback. Keep paired actions
  together and centre their visible ink in each half of the shared control.
- Size action buttons from their label and control-size family, not from the
  width of the container. Full-width or oversized buttons imply dialog-level
  importance; compact inspector actions should share a row when their labels
  remain clear and their hit targets do not overlap.
- Add a heading only when it clarifies the group's scope. Avoid repeating a
  header above every row of already identifiable controls. When using a
  centered heading with flanking rules, center it over the whole group,
  leave gaps beside the label and treat peer groups alike.
- Make every button understandable from its local context: users should be able
  to tell what property or action it controls and, for stateful controls, which
  state is active. Do not rely on a short noun, an unexplained icon, or a lone
  toggle label whose meaning changes with an implicit surrounding mode.
- For a choice of exactly one among 2–4 peer options, use a single segmented
  pill selector. Avoid separate buttons or a toggle that hides the other choice.
  Show all options on one continuous track with a distinct inset thumb for the
  selected segment. Label the group and its units once when context requires
  them. Small diagrams may replace text when they clearly depict the difference
  and remain legible at production size.
- Name control groups for the shared operation, property, or outcome beneath
  them, not merely for the object currently selected. A heading should help the
  user predict what clicking its controls will do; if it does not, revise the
  heading, labels, or icon treatment together.
- Use color semantically and consistently. Never rely on color alone for state.
- Make enabled, disabled, hover, pressed, selected, focused, warning, and error
  states related but unmistakable.
- Avoid visual novelty that makes a standard operation harder to recognize.

## Grouping, Selection and Color

- Keep views of one object on a continuous surface. Use indentation or a
  shared edge for children, fine rules between siblings and stronger boundaries
  between parents. Alternate backgrounds at the parent level only. Follow a
  group through empty space and across columns with optional child rows.
- Give identity, role, focus and selection distinct cues at their actual scope.
  Mark a selection region and the individual items it contains. Keep touching
  objects distinguishable. Switch selection in a populated view and check
  that group boundaries and unrelated surfaces stay put.
- Judge pigment and texture by total painted area. Repeat a row across a whole
  screen. Keep broad surfaces quiet, secondary labels subordinate and precise
  data marks clear. Concentrate strong accents where they carry information.
- Inspect composed colors on every theme, including active icons on colored
  fills, empty slots, popups and dialogs. Choose contrasting ink from the
  theme. Check that automatic contrast adjustments introduce no foreign hues.

For search, use a rounded field and recognizable magnifying glass. Include
the handle when centring the icon. Apply the vertical centring check above
and inspect the focused outline and corners.

## Inline Value Editing

Keep text stationary when a label enters or leaves edit mode. Preserve the
typeface, size, baseline, alignment and padding. Compare the same value at
rest, selected, and after commit or Escape. A focus outline must not shift
the glyphs or resize neighbouring controls.

Keep units, prefixes and explanatory text outside the editable value.
Select just the number and leave the unit visible in a stable position.
Check fractional values, keyboard entry, paste, cancellation and focus loss.
Verify selection, caret and button contrast in each theme, including dialogs.

## Align Menu Labels and Details

Give each menu row one left-aligned primary label. Never left-align two
distinct text elements in a row. Right-align secondary information such as
an age, status, value or shortcut to a common trailing edge across the menu.
Use quieter ink for the detail and keep it legible on the highlight colour.
Reserve a separate column for it. Never pad the label with spaces to simulate
alignment. In JUCE, use the menu item's trailing description when available.

Check adjacent rows with short and long labels and different detail widths.
At normal size, the right edges of the details should line up within one
logical pixel. Check both themes and the highlighted row. Leave a clear gap
between columns even when a long label needs an ellipsis.

## Interaction and Accessibility

- Make the rendered affordance, hit geometry, cursor, and actual event target
  agree. Test the real routed event, not only a classification helper.
- Default to no tooltip. Ask what hovering teaches beyond the visible label,
  value, state and surrounding controls. If the answer is nothing, remove
  the tooltip. Rephrasing the label or adding "Open", "Show" or "Click"
  still repeats it. Keep accessible names and descriptions independent.
- Use a tooltip for a shortcut, a non-obvious action or a hidden consequence.
  Reveal a full name or value only while it is actually clipped. Recheck
  after resize and content changes. Hover every changed control and row
  in review and verify that fully readable labels stay quiet.
- Keep every tooltip readable in one second or less. Use a single phrase
  of at most five words. No sentence breaks or line breaks. Check the
  rendered phrase including dynamic values. Put longer explanations in help.
- A keyboard shortcut may sit separately on the right, outside the five-word
  limit. Leave a clear gap, use quieter ink and follow platform key notation.
- Use the pointer only to identify the control. Place the tooltip beyond
  the control's outer edge, including its label and value readout. Check
  that entering from opposite edges gives the same placement and leaves
  the whole control visible.
- Keep selection stable while manipulating a selected object.
- Give every completed action immediate, proportional feedback.
- Support expected keyboard traversal and shortcuts. Escape dismisses a modal,
  menu, or transient popup; Return activates a clear default when appropriate.
- Preserve undo for edits and do not trap focus or pointer capture.
- Check light and dark appearance, accent changes, high contrast, reduced motion
  or transparency where relevant, focus visibility, and non-color state cues.
- Do not make an inactive control merely faint; preserve label readability and
  communicate why it is unavailable when the reason is not evident.

## Gestures and Navigation

- Preview the exact point, segment or action within reach. Hover must leave
  live values, selection and playback position alone. Resolve modifiers for
  selection and duplication before inserting or moving anything.
- For relative drags, preserve the grab offset and compute each update from
  the starting state. Zero motion and returning to the origin must reproduce
  the original geometry, including off-grid values. Test several grab points,
  mirrored directions and intermediate handle positions as well as release.
- For grid placement, target the cell containing the pointer. Match snapping
  to the object, operation and scale. Clamp movement at the nearest legal
  limit and preserve spacing within a multi-selection.
- Test global shortcuts before the first click and local commands after
  selection, editing and focus changes. Check which objects a command affects.
- Try both scroll axes, drag and pinch during live updates. Check again several
  refreshes after release for rebound or flicker. Respect manual navigation,
  keep useful context visible and check both zoom limits.

## Live Data and Rendering

- Keep overview and detail synchronized over the same interval. Show the scope
  of linked edits and how to make an independent copy. Check live capture,
  preserved extrema and subsequent editability separately after simplification.
- Separate visibility from data collection. Scrolling away or pausing should
  preserve useful history. Where edits invalidate earlier results, distinguish
  stale data from current data until refreshed.
- Compare color mappings on identical input for each requested theme and view
  pairing. List the pairs first and preserve approved combinations as controls.
  Inspect silence, faint edges and dense centers. Check for disappearing edges,
  abrupt cutouts and saturation that collapses neighboring levels.
- Compare previews and cached imagery with the detailed view at 1× and 2× and
  across zoom levels. Check physical sample spacing, shared corner masks and
  boundary markers at both extremes. Compare partial and full repaint results.
- Measure the first action after cold launch, feedback delays and frame pacing
  with realistic data. Compare the running UI with the approved mockup in
  matching states, including transient overlays and intermediate gestures.

## Visual Review Loop

Review the entire path from the main view through secondary editors and back.
For each control, predict its effect from the interface alone, try it, and
compare the result with the prediction. Correct misleading affordances,
unnecessary reading and missing feedback before polishing geometry. Verify
what survives commit, cancellation and undo. Preserve successful surrounding
UI when the problem is local.

For a nontrivial visual change, follow these steps.

1. Capture the current interface and relevant reference at actual size.
2. Write a compact geometry and state specification before implementation.
3. Implement with shared layout and presentation primitives where appropriate.
4. Capture the result in the same state, size, scale, and appearance.
5. Compare silhouette, density, alignment, proportions, hierarchy, and control
   precision; fix specific discrepancies and repeat.
6. Exercise hover, press, focus, drag, fine adjustment, resize, disabled state,
   and keyboard behavior as applicable.

For bounded groups and toolbars, record the declared parent scope, container
bounds, occupied visual bounds, and their centres on the comparison capture.
Add geometry assertions for the intended centre relationship, minimum edge
insets, opposing-inset balance, and shared row baselines. Do not substitute
`contains`, non-overlap, or child ordering assertions for these invariants.

Add a focused automation fixture or semantic assertion for a UI regression.
Screenshots prove appearance; tests prove interaction and model effects. Use
both when the task changes both.

## Platform-Matching Work

When the request is to design or assess a macOS property panel that should be
indistinguishable from native UI, read
[references/macos-property-panel.md](references/macos-property-panel.md). Treat
its rubric as a pass/fail reference profile, not as the default visual style for
all products.

## Quality Bar

The result is complete only when:

- every large region and strong emphasis has a semantic reason;
- familiar objects retain credible proportions;
- compact controls remain easy to acquire and precise to manipulate;
- indicators reveal values more precisely than their visual mass obscures them;
- repeated elements share alignment, rhythm, and state language;
- peer icons and keycaps have balanced visible outer insets and deliberate
  internal spacing at production size;
- important states and complete gestures work through the real event path;
- production-size screenshots show the intended improvement without creating a
  new density, hierarchy, or accessibility problem elsewhere.
