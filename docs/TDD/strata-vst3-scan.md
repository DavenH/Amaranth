# Strata VST3 discovery

Both Scan VST3 menu actions dispatch one pathless scanPlugins job. Remove
the scan file chooser. Keep explicit paths for drops, probes, AU and scripts.

Catalog asks JUCE's VST3 format for recursive candidates in its default
locations on the existing worker. Run one isolated child per distinct bundle,
continue past errors and stop on shutdown. Publish all descriptions and
failures on the message thread and persist once per job. Refresh only VST3
entries under those roots, preserving AU and custom paths. No project edits.

Verify nested instrument and effect discovery with a temporary catalog,
repeat without duplicates, check failure isolation and confirm explicit
scans still work. Report the discovered type and failed bundle counts.

## Verification

The File menu fixture starts a job without a chooser. Two macOS scans
of the installed Amaranth subfolder each found two instruments and six
effects. A temporary user folder test found an instrument and an effect
alongside a failed bundle, then removed stale plugin and failure entries
on rescan while retaining an explicit path outside the search roots.

## Relinking a saved VST3 slot

Rescans leave projects untouched. Offer an explicit path choice on the track
and insert context menus. Show the current path and distinguish duplicate
catalog labels in the ordinary picker. Relink only to another scanned copy
with matching VST3 identity, manufacturer and instrument role. Resolve a
missing original from its verified archive description as playback does.

Update the reference on the existing slot through one routing transaction.
Use the session's existing state capture, graph reload, undo and archive
paths. Keep the slot ID, automation targets, bypass and insert order intact.
Verify rejection of unrelated plugins, recovery after removal of the old
bundle, undo, redo and reload with a real VST3.

Verified the track menu with a missing source and two same-name VST3s of
different IDs. The standalone host recovered a missing Cycle 2 instrument,
rejected an effect in its place, kept automation through undo, redo and
archive reload, and preserved bypass and position on an equalizer insert.
A separate live-build switch retained the serialized Cycle 2 patch graph.
The destination plugin interprets the state, so host parameter readouts
may change between versions.
