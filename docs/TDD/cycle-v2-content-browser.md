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
testing, automation and visible paint ranges. No graph or audio changes.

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
