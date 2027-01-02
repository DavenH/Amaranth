---
name: ui-design
description: Design, mock up, implement or review Amaranth application and plug-in UI. Use for new or changed controls, layouts, visualizations, interactive states, gestures and keyboard workflows, including UI within larger features. For icon families also use design-svg-icon-systems.
---

# UI design

Make the work easy to see, the next action easy to predict and the result easy
to trust. Trace the path between meaningful actions. Reduce the interpretation,
physical effort and waiting required to take the next step.
Start with the task, then check proportions, then polish individual pixels.

## Before choosing a layout

Identify **the object**, **the action**, **the targets people need to reach**,
**the closest working example** and **what must stay put**.
For a substantial change, record those decisions with
the intended hierarchy, key dimensions and states. For a local fix, keep the
surrounding decisions intact. Use the user's latest direction and approved
mock as the baseline. Distinguish a settled choice from an option they tried.
Where a shortcut, gesture or state already has a meaning, preserve it unless
the task changes it. Flag an unresolved choice instead of inventing behaviour.

Inspect the running surface at normal size when available. Compare it directly
with its peer at the same scale. For Cycle, consult the relevant sections of
[Cycle UI and UX design language](../../../docs/cycle-ui-ux-design.md).
When the arrangement is still in question, compare alternatives with the same
content and window size. Vary the disputed relationship and hold the rest fixed.

## Decisions that prevent repeat revisions

### 1. Group by what changes

Name the object each command changes. Put a frequent action beside that
subject. Give it one obvious home, with shortcuts or secondary entry points
performing the same command. Group filters with filters, playback with its
audible target and local editing tools with their view. Check that the action
changes what its placement promises. Check for immediate, proportional
feedback and verify the audible or visible result.

Audit the whole toolbar at minimum and normal width. Point to the subject
of each cluster. Separate document actions, history, appearance and output.
For repeated plots, name the distinct decision each copy supports. Check
during edits too, when a temporary overlay can duplicate a visible editor.

Use dividers to mark changes of task and outlines to suggest boundaries or
interactive units. Try proximity and alignment first. Mentally remove each
heading, counter, sublabel, stroke or tooltip. What decision, distinction or
route into the feature becomes harder? Keep what earns its place.
A count may earn space when items overflow. A chooser may need a chevron even
when its current value is obvious.

### 2. Use a real peer to set the scale

Review neighbouring tabs, grouped icons and list items as a set. Can users
predict what each member means and how it behaves from its peers? Read the
labels in sequence. Match grammatical form, specificity and treatment of
user-defined names. Compare visual weight, alignment, hit areas, keyboard behaviour
and feedback across states. If one member breaks the pattern, make its
different role clear or move it out of the group.

When asked for “smaller”, “less cramped” or “like the other one”, identify
which property is wrong. Compare **painted size, hit area, input sensitivity
and value indication** separately. Change the offending property. Match a
named peer directly before improvising a midpoint. If no peer fits, compare
a modest change against the original and check both limits.

Find the shared painter, layout, font and interaction code. Give equivalent
controls the same basis for dimensions, typeface, weights, corners, precision
and states. Check custom graphics, framework defaults, menus and dialogs too.
Measure text with the font that paints it. Use a shared role for recurring
styles. Check affected variants across orientations, zoom, apps and plug-ins.

### 3. Make the important targets easy to reach

Before choosing a control or sizing an editor, name the values people return
to, the regions where small changes matter and the closest competing targets.
Allocate pointer travel, screen space and readout precision accordingly.

- Prefer a slider when position, labelled ticks or comparisons along an axis
  carry meaning. A knob suits an independent value in a narrow space. Check
  the preferred drag direction and how users will read the exact value.
- Make frequent exact values easy to land on from either direction. Keep
  nearby values reachable.
- Space the range by what constitutes a meaningful change in the domain.
  Check how much motion separates two useful values in the hardest region.
- Give dense, direct edits enough room to select one target without catching
  its neighbour. Enlarge the working view or provide local zoom when needed.

Try the common edit at normal speed, then make the smallest useful correction.
Can the user land, tell where they landed and adjust without fighting the UI?

### 4. Spend space where it buys information

Measure the drawable plot, visible rows or usable travel after chrome and insets.
Protect legibility and manipulation first. Give flexible space to the view
that can reveal more. Compare compact, ordinary and expanded layouts. Watch
for both crowding and empty margins around a shrunken subject. Preserve the
proportions and physical relationships of familiar objects.

Choose how the user can reclaim space. Offer full-screen editing when a
larger view materially improves context or precision. Give related views a
draggable divider when people need both. Reserve large modals for tasks
that already interrupt the surrounding work.

Choose what aligns to what. Compare related edges **across** components,
including connected ports, row baselines and both edges of a chooser and its
popup. Derive them from a common anchor. A small unexplained near-match looks
accidental. By default, centre groups within their scope and balance opposing
insets, unless the task calls for a shared edge, a fixed target or a deliberate
asymmetry. Keep repeated targets stationary when nearby content changes.
Try opening and closing a panel with two clicks at one pointer position.

### 5. Separate the user's setting from the live result

Identify the saved value, session or view setting, selection, temporary
preview and live reading where applicable. Decide what each input may change
and what survives closing, reopening, switching documents and undo. Check
that an edit dirties the right document and restores correctly. Incoming
automation can move a second indicator while the manual setting stays readable.
Verify that a passive update causes no edit, history entry or outgoing gesture.

Let hover reveal relationships before an editor obscures them. Check focus,
selection, playback, hover and disabled states together. Use the smallest
distinct cue for each meaning. Avoid stacking rings or tinting the same
background for unrelated purposes. Preserve a non-colour cue for important
states. Check faint marks on the actual fill.

Use contrast where it conveys information. In a continuous data view, use
smooth changes in lightness and hue to distinguish meaningful value bands.
In the full window, check that large backgrounds stay within the theme's
tonal range and leave the data and actions easy to find.

### 6. Test the next action without helping the interface

Ask where the next keystroke goes. Show focus when that destination would
be unclear, especially during keyboard navigation or when text entry takes
over shortcuts. A pointer click alone rarely warrants a lingering outline.

Use real routed input. After a menu, dialog or editor closes, immediately try
the next shortcut **without clicking or forcing focus**. Check Return and
Escape, including when a view is replaced or a second modal intervenes.
Focus belongs to the surviving task. Test a second activation and cancellation.

In an instrument, select one sound and audition another by pointer and MIDI.
Verify the edit target, viewport and expensive plots stay put unless following
playback is intentional. Try Space after each control and inside a text field.
Retrigger a loud sound during attack and release, let tails overlap, then stop.
Listen for cuts and clicks. Check audio continuity separately from visual state.

Trace the pointer path too. Keep follow-up choices near the action that
opened them, especially in repeated workflows. Avoid making users cross the
window for a routine decision and then travel all the way back.

During a drag, engage and release fine adjustment without releasing the
pointer. Changing sensitivity should never jump the value. Check meaningful
stops, endpoints and reversal. With a menu bar open, cross adjacent headings.
The open menu should follow the pointer while the underlying canvas stays quiet.

### 7. Keep motion fluid, responsive and faithful to the data

Repeat pan and zoom over every linked surface, including child controls
such as keys beneath a map. Check that the same point stays under the pointer
and tracks align through the entire gesture.

Offer zoom when the full view cannot show or separate what users need to
edit. Set the default and limits per axis and editing mode. Name the useful
overview and the finest meaningful edit. Zoom around the pointer, with a
small bias toward edges where users need to reach endpoints.

Identify which elements belong to the document and which belong to the
screen. Pan, zoom and resize during playback. Check anchors, proportional
labels, clipping and hit targets during motion and after settling. Check that
a preview still shows the promised signal, range and mode across real inputs.

Check the delay to first feedback, evenness of motion and the settled frame.
Reverse direction and release during live updates. Look for lag between
related elements, flicker, jumps, stale pixels and rebound. Measure unexpected
work on unrelated or offscreen content. Preserve necessary processing while
bounding display work by visibility. Verify sharp text and graphics at rest.

## Apply the relevant checks

Read the matching references for the surfaces being changed. Skip unrelated
sections. These checks also apply to custom implementations of standard controls.

- [Layout and controls](references/layout-and-controls.md) covers sliders versus
  knobs, precision, alignment, split views, full-screen editors and modals.
- [Language and states](references/language-and-states.md) covers terminology,
  buttons, grouping, colour, accessibility, menus, dialogs, notices and tooltips.
- [Gestures and rendering](references/gestures-and-rendering.md) covers routing,
  drag, growth beyond the initial view, zoom, anchoring, plot guides,
  gradients, caching and performance.
- [Native macOS property panels](references/macos-property-panel.md) applies
  only when native fidelity is the stated target.

## Review the result

Compare the baseline, requested peer or mock, and result at matching size,
scale, appearance, data and state. Use a dense real example and a limiting
case. Check the first thing the eye sees, what stayed fixed and what gained
useful space. Reject a local improvement that breaks an approved neighbour.

**Does the design still look intentional with very little content?** Try a
sparse example and an empty state. Check whether the purpose of the surface
and the next action are still apparent.

For implementation, capture the relevant states and exercise the whole
sequence through the real event path. Add a focused regression check for the
relationship or outcome that failed. A bounds check cannot prove alignment.
A screenshot cannot prove focus, sound or persistence. In a mock or review,
distinguish observed problems from checks that still need a running build.
