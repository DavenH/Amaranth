# VST3 build identity

Keep JUCE class and parameter identity unchanged. Share Cycle's historical
commit offset for local builds. Configure the release and build into each
client, then record Git state and fingerprint the linked executable before
signing. A no-op build must preserve the provenance of the existing binary.

Replace separate installation paths with one publisher using the staging,
Cycle factory resources and signature verification from the deployment branch.
Serialize publication per user across worktrees, reserve before compiling and
retain three predecessors outside scan roots. Test in an isolated library.

Extend Strata's catalog and existing slot archive, relink and engine lifecycle.
Only recover missing, unpinned references from a unique scanned compatible
published copy. Preserve the original if ambiguous. Track loaded metadata
through instance reuse, show saved and on-disk differences, and save the
actual loaded build. Keep file reads off the audio thread. Verify duplicate
selection, pins, missing references, version changes and legacy projects.
