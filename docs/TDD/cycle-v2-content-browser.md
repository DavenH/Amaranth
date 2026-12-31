# Content browser and canvas controls

## Audition and canvas follow-up · 31 December 2026

- [x] Fit guided scratch envelopes after binding the component contour.
  Reset the binding on preset load, even for a reused node ID. Preparing
  an existing panel leaves manual zoom intact.
- [x] Use **Mod Mappings** for the canvas title, accessible name and hover help.
- [x] Share the independent effects gradient and accent with both EQ views.
- [x] Space starts or stops the last audition button clicked. The selected
  triangle stays blue when stopped. A square indicates active playback.
- [x] Place Undo and Redo before Nodes. Use the existing canvas actions and
  reflect document history availability after edits and history travel.
- [x] Offer 35 audition choices, including three distinct CC1 gestures.
  Keep the remaining 27 performances as `presetOnly` records for saved
  references. Right-click sets the optional MIDI `auditionNote` in preset
  presentation. Older files fall back to the graph's preview pitch.
  Seed 17 factory presets from their one-note phrases.
- [x] Increase the phase span contrast on compact guide previews.
- [x] Right-click → Duplicate appends and reveals a detached guide. The
  dispatcher owns the copy, its settings and its undo step.
- [x] Paint hover tethers above the graph and clear them on pointer exit.
- [x] Use one border for guide hover, selection and focus. Keep the tether
  handle and the existing signal probe treatment.

### Verification and ownership

Check ICycle 3 on load and after switching away and back. G4 links to
the scratch envelope and a mesh. The guide shelf fixture checks switching
hover, leaving the strip and single-click editing. The audition tests cover
button changes, Space, file round trips and undoing a preset change.
The original 62 performances retain their sequence data. All 206 factory
preset references resolve by ID.

Keep the history controls and popup actions in NodeCanvasNodeMenu. The large
NodeCanvas translation unit and header retain component lifetime, layout
and notification wiring. NodeCanvasPresentation only changes paint order
and a title. NodeCanvasAuthoring restores controls at document boundaries.
NodeWorkspace routes Space to the keyboard, and CurvePanelController owns
the initial fit because it binds both the envelope and its guide provider.

**Separate session — edit history.** Use [Strata's history](strata-history.md)
as the reference for exploring edits and visualizing branches. Build on
[Cycle 2's existing document history](cycle-v2-document-history.md). The
two toolbar buttons can ship independently.

## Existing implementation

The modal browser hosts the preset and sample libraries. Keep
workspace-owned selection, editing, audition and file actions. Host the same
pages in the standalone and plug-in browser. Keep search, tags, favorites,
pack editing and audition separate from the active tab. Show sample folders
relative to the library root. Measure a fixed viewport with ordinary and
large libraries, bounding thumbnail requests to
intersecting cards. Background indexing remains independent of painting.

WorkspaceDock owns the shared node menu and curve strip geometry.
NodeCanvas routes gestures to the palette and dock controllers.
PresetBrowserPage owns mode selection. ReferenceAssetBrowser retains
sample actions. Use the same card geometry for hit testing, automation
and visible paint ranges. Keep graph serialization and rendering unchanged.

Use the existing first side-port offset for ordinary Trimesh outputs. Retain
top and bottom layouts and compact inline node placement. Replace paired gain
bars with the louder channel on a single decibel arc and share Strata dial
drawing while retaining the existing gain gesture, scale and label.

Audition sits beside the preset selector with a factory pattern menu. Mapped CC
knobs live on the canvas. Space defaults to the preview note and follows
the selected audition mode. Release the previous source before scheduling
the next. Preserve the stored sequence and pattern format.
Remove Cycle 2 pattern authoring, recording, the browser for patterns, and
the wordmark toggle. Strata retains shared MIDI editing. No external launch.

## Verification and scope

The workspace resolves a stored pattern through the existing alias table,
keeps a saved phrase playable, and offers
only curated playable factory records in the picker. Choosing a pattern leaves graph
state alone. Opening the sample browser from the comparison tray preserves
the expanded node. Adding a sample returns to the tray. Cycle 2 drops the
unused recording queue and editor adapters. Shared editing stays in the library.

Run the CycleV2_tests filter `[preview-cost]` with `-s`. In the debug build,
a 900 × 460 viewport over 100 and 2,000 preset records queued 20 thumbnails
each, then five more after scrolling one row. Median warm snapshots measured
1.45 and 1.48 ms across 12 repeats, with p90 near 1.52 ms for both. The prior
medians were 1.47 and 1.56 ms. These synthetic cards measure painting and
request volume. They exclude background preview construction. Timings are
diagnostic. Assertions cover visible work and reuse.

With 120 sample records, the former list requested 15 previews for seven
visible rows. The grid at 1100 × 640 requested 30 for 30 visible cards, five
more on scrolling one row, and none on return. The standalone run with 34 real
files also showed no decoding in paint or extra requests on repeat visits.

The canvas shrinks from 3,742 lines to 3,701 by dropping content-panel
routing. The workspace owns modal and audio lifetimes. PresetBrowserPage
coordinates visibility and layout. ReferenceAssetBrowser handles sample
actions and visible requests. Automation translates modal coordinates without
introducing interaction state in the canvas. The audio change only deletes the
duplicate recording queue. No changes to graph persistence or rendering.

## Single left rail experiment (superseded)

Keep the three navigation targets fixed at the top of the 54 px rail. Reserve
a gap below Browse and anchor note, pattern and the existing MIDI pattern
icon to the bottom. Separate controllers with a short rule. A single column
grows upward and scrolls on overflow. Each 76 px row centres a 44 px dial
between its name and value. Keep the existing 32 px ordinary and 2540 px
Shift range for 127 increments, with one-step arrow keys and Home/End.
Use the native picker menu, current selection tick and tooltip. Removing
the right panel restores the canvas width. WorkspaceSidebar owns rail
placement, PerformanceKeyboardPanel owns its content and NodeWorkspace
translates automation positions. No graph or scheduling changes.

Use the available left wing of the keyboard for the waveform with 6 px
outer margins plus 4 px for its shadow. The existing renderer sizes trace
coverage to the physical view and resamples its cached 768-column colour
field independently. Keep cursors aligned with trace bounds and verify that
resizing does not recapture the source or rebuild the colour field.

At 1240 × 760 the rail spans x = 0–54. The play buttons and menu are
42 px wide, centred at x = 27. The menu ends 8 px above the bottom. With
two controls, both dials share that centre, 76 px apart. The 299 px area
beside the keyboard provides a 279 px trace centred at x = 203.5. Native
checks cover compact and expanded layouts, menu selection indication,
controller drags, waveform cursor movement and cache reuse on resize.

## Fixed toolbar and MIDI controls on the canvas (layout superseded)

This replaces the vertical rail experiment. Keep Nodes, Curves, Browse and
the current preset in the upper left. Drawers start below the 56 px header.
Their visibility must not move the keyboard or its controls. Group note and
pattern play, pattern menu, keys and the two octave arrows in order. Replace
the wordmark with the waveform on the right. Cap the trace at 160 px
and centre the play, keyboard and octave group in the remaining space.
At small widths protect 10 px white keys and hide the preview below 64 px.
Use the same Avenir Next Demi Bold heading font as Strata for the patch,
node titles and MIDI controls, with the platform bold fallback.

Step through the browser's unfiltered file order, wrapping at both ends.
Reuse the browser scan with metadata reads disabled. Step via each host's
existing preset-open path. Prefer the document title, then file or host name.
Use a draggable MIDI control node on the canvas with a row of mapped controls,
wrapping and scrolling on overflow. It is a view onto existing CCs. Keep
placement local to the workspace and preserve MIDI routing and serialization.

NodeCanvas (3705 lines) delegates initial placement to its audition controller
file. NodeWorkspace (931 lines) coordinates bounds and host callbacks.
PresetStepper owns file discovery via PresetLibraryIndex, display and stepping.
Native checks at 900, 1240 and 1490 px cover drawer toggles, stepping and
dirty-state protection, controller dragging, and note and pattern playback.
The waveform check covers cursor overlays and cache reuse on resize.

## Centred keyboard and canvas tools

The approved toolbar replaces the preceding drawer experiment.
Keep the preset name and caret in one menu button. Outside it, step through
the library, then separate transport with a divider. Use the existing async
library scan for first-tag submenus with Browse first. Both hosts retain
their open and unsaved-change paths. Centre the keys in the full window.
Extend them to the top edge for a 50 px key height in the 56 px toolbar.
Keep the original lower edge, stacked octave arrows and waveform bounds.

Shrink mapped CC controls and grow the gain control without changing their
gesture or audio mappings. Keep the gain dial and meter concentric.

Replace the left drawers with one row above the graph. Use NodePalette as
the catalogue for both popup paths. Reuse canvas authoring commands to place
nodes. Reuse GuideCurveShelf, CurveEditorWidget, guide relationship queries
and dock interaction for a single horizontally scrolling curve strip with
a fixed add button. Keep editing, deletion, selection, keyboard navigation
and cross-highlighting without introducing a second model or undo path.
Remove the old sidebar and its vertical palette, minimized layout and
obsolete fixture expectations. Verify placement, geometry at 900, 1240 and
1490 px, menu routing, hover, curve add/edit, undo, playback and resize.

### Implementation and review

The preset menu opens the browser or a first-tag submenu. Untagged presets
remain accessible. Both paths use the host’s existing file actions. The
background library index publishes filenames for stepping before tags arrive.
It requests no preview images. The C shortcut focuses the first curve or
Add in an empty strip. P opens the preset browser. A single click selects
a curve and opens its editor. Right-click offers editing, duplication and deletion.
Keep the Curves heading, count and previews together against Add. Both
toolbar headings use the same muted uppercase style.

NodeCanvas and its header shrink as the drawer lifecycle and palette
dragging disappear. Keep popup construction in NodeCanvasNodeMenu and
thumbnail rendering in GuideCurveShelf. NodeCanvasPresentation and
NodeCanvasAutomationInspector consume the same strip layout. NodeWorkspace
retains host layout and transport. GuideCurvePanel in FlatCurvePanels
draws the prepared rasterizer contour in the strip and retains the full
editor rendering for editing. No graph or audio state is added.

### Matching controller and Gain dials

Use Gain's natural size, preview inset and meter layout for MOD and all mapped
CCs. The controller label, dial and value occupy separate rows. Scale the
node title, controller labels and Gain readout with the graph over the full
zoom range. Check the painted dial diameter at overview and detail zooms.

NodeCanvas owns the MIDI node in world coordinates, including selection,
dragging and initial fit. NodeCanvasAuditionControllers lays out the live
JUCE controls on viewport changes and updates mappings on document changes.
NodeCanvasPresentation paints the shared frame and title. Keep MIDI out of
the workspace timer, the DSP graph and patch serialization. The placement
resets on patch replacement. Check offscreen pan and return synchronously.
Keep layout and gesture geometry in the audition controller translation unit
as canvas coordination grows. The workspace retains transport and CC routing.

### Changing precision during a dial drag

Apply Shift to each movement of the MIDI and Gain dials. Pressing or
releasing Shift with the pointer still must preserve the current value.
VerticalDialDrag retains the fractional position between events and clamps
at the endpoints. MOD and CC use 32 px for the normal range and 2540 px
for fine control. Gain retains its 120 px and 480 px ranges.

NodeCanvas (3661 to 3653 lines) routes Gain movement to the interaction
state and existing authoring gesture. JUCE still brackets controller drags
and quantizes the accumulated value. Keep one gesture from press to release.
Check normal to fine and back, sub-step movement, and a single Gain undo.

### Workspace menu styling

Use one local JUCE look and feel for the category, node creation, curve,
preset and pattern popups. WorkspaceDock supplies the rounded background,
inset highlight, 28-point rows and wider minimum. Keep the JUCE menu item
painter for checkmarks, keyboard selection, icons, disabled items and nested
menus. The preset name, tool categories and section labels use larger Avenir
Next headings. This leaves the shared Amaranth theme unchanged.
