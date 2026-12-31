# Content browser and canvas controls

The browser is the only home for presets and samples. Keep
workspace-owned selection, editing, audition and file actions. Host the same
pages in the standalone and plug-in browser. Keep search, tags, favorites,
pack editing and audition separate from the active tab. Show sample folders
relative to the library root. Measure a fixed viewport with ordinary and
large libraries, bounding thumbnail requests to
intersecting cards. Background indexing remains independent of painting.

WorkspaceSidebar (298 lines) becomes a fixed Nodes, Curves and browser rail.
WorkspaceDock (212) owns the adjoining panel bounds. Remove the moving
header, redundant collapse control and content panel plumbing from NodeCanvas
(3742), which remains the canvas routing and presentation coordinator.
PresetBrowserPage (449) owns mode selection. ReferenceAssetBrowser retains sample actions. Avoid duplicating card geometry for hit
testing, automation and visible paint ranges. Keep the graph format and audio rendering unchanged.

Use the existing first side-port offset for ordinary Trimesh outputs. Retain
top and bottom layouts and compact inline node placement. Replace paired gain
bars with the louder channel on a single decibel arc and share Strata dial
drawing while retaining the existing gain gesture, scale and label.

Audition lives on a right rail, with a factory pattern picker and a separate
scrollable CC group. Space toggles the preview note, platform Command plus
Space toggles the pattern. Switch modes by releasing the old source before
scheduling the next. Preserve the stored sequence and pattern format.
Remove Cycle 2 pattern authoring, recording, the browser for patterns, and
the wordmark toggle. Strata retains shared MIDI editing. No external launch.

## Verification and scope

The right rail owns playback controls. The workspace resolves a stored pattern
through the existing alias table, keeps a saved phrase playable, and offers
only playable factory records in the picker. Choosing a pattern leaves graph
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
