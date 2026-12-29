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

## Verification on macOS

Built both instruments, six Release effects and the Debug Strata host.
Verified a complete staged installation over copies of the legacy bundles,
including numeric versions, unchanged bundle identifiers, Cycle presets,
strict signatures and rollback. Six concurrent reservations against one
temporary state directory returned consecutive numbers.

The Strata playback suite and live catalog and build recall fixtures passed.
The fixtures cover a development copy disappearing after save, explicit
pinning, a changed manifest while loaded, recovery, relinking and automation.
Run the session fixtures with DAW_HOST, DAW_PLUGIN and DAW_EFFECT pointing
to Strata, the local Release CycleV2 bundle and a stereo insert.
