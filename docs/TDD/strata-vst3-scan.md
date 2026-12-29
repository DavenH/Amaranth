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
