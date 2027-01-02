# Language and states

## Typography and copy

Compare a title, a peer label and a subordinate value in the same capture.
Check actual font family, weight, size, tracking, fallback and any horizontal
compression. Try representative values and longer localisations. Include
custom drawing, editors, menus, tooltips and dialogs.
Use the product's shared font roles. In Amaranth, look for the shared
`lib/src/UI/HeadingFont.h` helpers before introducing local font choices.

- Use the fewest significant figures that preserve useful precision for the
  task. Omit trailing fractional zeros and suppress negative zero. Round for
  display only, keeping the full value for editing and storage.
- Size fields against realistic values and the longest valid signed or
  fractional value. Compare the occupied text width with the field on screen.
  Give excess width to the editable content.
- Read the rendered copy as a practitioner. Use familiar names and units
  (e.g. `smp` for sample positions in Strata). For pitch intervals use
  `semis` or `semitones`. Never abbreviate to `st`. For fine pitch and tuning,
  write `cent` or `cents` in full (e.g. `-1 cent`, `0 cents`, `+2 cents`).
  Avoid `ct` and `cts` in controls, plots and hover readouts. Allow enough
  width for the sign, value and complete unit.
- Never use slashes as visual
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
- Keep labels close to their controls. Put quantities and units inside the
  chart they describe, leaving the header for actions and status. Omit a
  subtitle that repeats the selected tool, plug-in, category or visible state.
- Route transient guidance, progress and errors through the established
  console or status area. Keep essential consequences and actionable errors
  beside the decision when users need them there.

## Actions, choices and dialogs

- Design icons for toolbar actions. Check existing product SVGs first.
  Avoid rows of outlined, rounded text buttons. Reserve text for names,
  quantities and choices that need words. Give icons accessible names,
  clear state cues and brief contextual feedback. Keep paired actions
  together and centre their visible ink in each half of the shared control.
- Size actions from their label and control family. Full-width buttons
  imply dialog-level importance. Compact inspector actions can share a row
  when labels stay clear and hit targets do not overlap.
- Add a heading only when it clarifies the group's scope. Avoid repeating a
  header above every row of already identifiable controls. When using a
  centered heading with flanking rules, center it over the whole group,
  leave gaps beside the label and treat peer groups alike.
- Make every button understandable from its local context. Users should be able
  to tell what property or action it controls and, for stateful controls, which
  state is active. Do not rely on a short noun, an unexplained icon, or a lone
  toggle label whose meaning changes with an implicit surrounding mode.
- For a choice of exactly one among 2–4 peer options, use a single segmented
  pill selector. Avoid separate buttons or a toggle that hides the other choice.
  Show all options on one continuous track with a distinct inset thumb for the
  selected segment. Label the group and its units once when context requires
  them. Small diagrams may replace text when they clearly depict the difference
  and remain legible at production size.
- Name control groups for the shared operation, property or outcome.
  A heading should help the user predict what clicking its controls will do.
  If it does not, revise the heading, labels or icon treatment together.

Compare equivalent dialogs in the product family. Match verb, order, button
height, default action, cancel behaviour and focus. For example, use Discard
consistently for losing unsaved changes. Keep enough context to identify what
will be lost.

For pointer-driven commands, prefer a nearby follow-up prompt over a
centred one. After File → Open, place Save, Discard and Cancel near the
menu selection. Keep the prompt on the current display, the subject visible
and destructive actions clear of the initiating click. For keyboard commands
use the active view or window as the anchor when the pointer is unrelated.
Test near screen corners and trace the return trip after dismissal.

### Transient notices

Trigger the notice while watching the work area. Can you spot it before
it disappears and read it without losing your place? Size the surface to
the message and its importance. Try a short confirmation and a long status
update over busy content and over a surface close to the notice's own colour.
Check that the boundary remains clear in each theme. A change in fill,
a fine outline or a soft shadow can provide separation.

## Grouping, selection and colour

- Keep views of one object on a continuous surface. Use indentation or a
  shared edge for children. Use fine rules between siblings where needed,
  stronger boundaries between parents. Alternate fills at the parent level.
  Follow the group through empty space and across optional child rows.
- Give identity, role and selection distinct cues at their actual scope.
  Mark a selection region and the individual items it contains. Keep touching
  objects distinguishable. Switch selection in a populated view and check
  that group boundaries and unrelated surfaces stay put.
- Judge pigment and texture by total painted area. Repeat a row across a whole
  screen. Keep broad surfaces quiet, secondary labels subordinate and precise
  data marks clear. Concentrate strong accents where they carry information.
- Inspect composed colours on each theme, including active icons on tinted
  fills, empty slots, popups and dialogs. Choose contrasting ink from the
  theme. Check that automatic contrast adjustments introduce no foreign hues.

For search, use a rounded field and recognizable magnifying glass. Include
the handle when centring the icon. Check the visible ink of the icon,
placeholder and query against the field centre.

Check enabled, disabled, hover, pressed, focused, selected, warning and
error states alone and in plausible combinations. Preserve non-colour state cues,
accessible names and readable disabled labels. Explain unavailable actions
where the reason is unclear. Check supported appearances, accent changes,
high contrast and reduced motion or transparency where applicable.

For a full view, name what each repeated colour, outline or texture means.
If a selection disappears against automation tint, separate the cues. If
two outlines announce the same selection, remove the duplicate. Check faint
data marks against the composited background, including hover and selection.

### Contrast at the scale of the whole window

Inspect the populated window at a glance, then in greyscale. Which area
draws the eye first? A small high-contrast mark can make a value legible.
The same contrast across a whole channel can overwhelm every other signal.
Compare broad fills with neighbouring surfaces of the same role, including
empty, selected and active states. Keep text, fine marks and warnings legible.

For example, a black master channel in a light Mesa mixer would dominate by
area alone. Keep its surface in the light theme's tonal family and identify
its role with a restrained tint, accent or separator. Check that selection
and warnings still stand out. For contrast **within** a plot, see
[Colour gradients for data](gestures-and-rendering.md#colour-gradients-for-data).

## Keyboard focus

Use a focus cue to answer “Where will my next key go?” Ordinary pointer
interaction rarely needs an additional focus treatment. Avoid leaving a ring
on the last clicked button, knob or panel when shortcuts still act on the
workspace.

Make active text entry evident in search and inline editors, especially
when typing takes precedence over shortcuts. A visible caret, selection or
edit treatment can already communicate this. During keyboard traversal,
keep the current target visible so users can predict what Space, Return
or an arrow key will do. Preserve platform accessibility behaviour.

## Menus

A dropdown continuing a field normally shares its leading edge and minimum
visible width. Expand for content or adapt to screen limits. Compare the
visible outer edges with the menu open, accounting for borders and shadows.
Check both short and long choices. A free-standing context menu has a
different anchor.

Give each menu row one left-aligned primary label. Never left-align two
distinct text elements in a row. Right-align secondary information such as
an age, status, value or shortcut to a common trailing edge across the menu.
Use quieter ink for the detail and keep it legible on the highlight colour.
Reserve a separate column for it. Never pad the label with spaces to simulate
alignment. In JUCE, use the menu item's trailing description when available.

Check adjacent rows with short and long labels and different detail widths.
At normal size, the right edges of the details should line up within one
logical pixel. Check supported themes and the highlighted row. Leave a clear gap
between columns even when a long label needs an ellipsis.

## Hover help

- Default to no tooltip. Ask what hovering teaches beyond the visible label,
  value, state and surrounding controls. If the answer is nothing, remove
  the tooltip. Rephrasing the label or adding "Open", "Show" or "Click"
  still repeats it. Keep accessible names and descriptions independent.
- Use a tooltip for a shortcut, a non-obvious action, a hidden consequence
  or a missing readout. A compact knob's pointer gives an approximate value.
  Show the exact value and unit if they are absent or illegible at rest.
  Reveal truncated names only while clipped. Recheck after resizing and
  content changes. Keep tips quiet when all the information is visible.
- Keep tips to one phrase of at most five words. Count each readable
  reference, such as a preset title or filename, as one word. For example,
  “Audition Warm String Ensemble” counts as two when “Warm String Ensemble”
  is the title. Check the actual rendered tip. Absolute paths are unsuitable
  even as a single reference. Use a readable name and put the full location
  in a details view or reveal action. Put longer explanations in help.
- A keyboard shortcut may sit separately on the right, outside the five-word
  limit. Leave a clear gap, use quieter ink and follow platform key notation.
- Use the pointer only to identify the control. Place the tooltip beyond
  the control's outer edge, including its label and value readout. Check
  that entering from opposite edges gives the same placement and leaves
  the whole control visible.
