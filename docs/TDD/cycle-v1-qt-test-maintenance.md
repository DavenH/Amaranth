# Cycle Qt test and maintenance reduction

Status: test-corpus and unused telemetry reduction implemented and verified.

## Contract

The user's 2026-11-21 instruction supersedes the earlier frontend test policy:
tests should cover fundamental BLAS/numerics and complex algorithms, rather than
UI behavior. Remove the established migration's pixel, control, view-model,
event/lifecycle matrix and QuickTest corpus. Do not relocate it behind an opt-in
flag, replace it with another UI framework, or reproduce it as source assertions.
Git history and existing migration evidence retain the old characterization.

The starting `cycle-qt/tests` corpus has 123,642 physical QML/C++/header lines.
Production has 75,708. Shared DSP is not copied into that production count:
both apps link CycleSynthRuntime, CycleGraphicDsp and AmaranthLib through the
same CycleEngineBootstrap. The same synth, effects, FFT, oversampling,
convolution and rasterizers remain authoritative.

## Bounded implementation

- Retain only TestVertexCoordinateEdits.cpp (491 lines): sparse multidimensional
  inverse composition, overlapping aliases, atomic conflict rejection and
  net-zero cancellation. It needs no UI fixture, window, preset or reference
  capsule. Keep the existing CycleNativeDocument_tests target for these cases.
- Delete all other Qt test sources, fixtures, QML, JS and GL comparison/probe
  helpers, plus the three corresponding view-model/rendering/QuickTest targets.
  Remove the QuickTest package requirement and redundant UI test registrations.
- Delete the two orphaned Qt-specific control/morph test scripts. Keep the
  generic hidden-display launcher and the original Cycle agent reference tools.
- Preserve production libraries, QML/resources/shaders and the independently
  linked CycleNativeDocument used by Cycle's cold-bootstrap test.
- Keep existing lib/cycle BLAS, DSP, mesh and algorithm tests. No test is added
  merely to compensate for deleting UI coverage.

No external C++ source includes any of the fifty Qt test headers. The retained
test is self-contained. All runtime behavior and ownership remain unchanged in
this first slice; this removes verification dependencies rather than moving
production responsibilities or changing algorithms.

## Verification and end state

Reconfigure the existing Debug build, build CycleQt and the retained test target,
then run only its coordinate-history cases. Check the registered test list
without executing it: retired Qt test targets and QuickInteractions must be
absent. There is no GUI automation or rendering/profile/scale matrix.

After verification remove the obsolete Qt test binaries/objects in the two
existing profiles, preserving production apps and historical reference evidence.
Record before/after source size, retained/deleted contracts, test results and
the explicit commit. Update README and the active migration checkpoint so later
agents do not recreate the retired suite.

## Production maintenance boundary

Test deletion does not reduce the 66,524 production C++/header lines. The main
review target is the 28,046-line Qt-local domain/session/editor layer, where
source admission, gesture retirement, history, preparation and publication are
repeated across editor families. A real reduction must put one authoritative
editor command/lifecycle owner below C1 and Qt and delete both replaced paths;
another facade or file move is insufficient. The existing
[inspector ownership note](refactors.md#cycle-v1-vertex-inspector-interaction-ownership)
already records the same authority/deletion requirement. Keep mature numerical algorithms
shared and preserve source-specific Envelope marker and flat-point policies.

After the test slice, inspect now-unused production diagnostic projections.
Remove only telemetry with no shipping consumer. Preserve counters that decide
real behavior, including coordinate-write detection during cancellation.

## Current checkpoint

The Qt test source is reduced from 123,642 to 491 lines (99.60%). All other Qt
test files and the two orphaned scripts are deleted, not hidden or moved.
CMake is 607 rather than 859 lines; the production prefix is byte-identical.
Only the one-source CycleNativeDocument_tests target remains. The configured
compile database contains exactly that test translation unit; local CTest
listing contains its eight cases and no UI/QuickTest target.

Debug CycleQt and that test target build with stable inputs. The eight headless
coordinate-history cases pass 629 assertions. No GUI, preset or app launch is
used. The full shared-library rebuild is attributable to the pre-existing root
compiler diagnostics-color flag; the inspected compiler command has no other
flag difference from the earlier build. The independent deletion/support review
finds no blocker. The existing shared lib/cycle test sources are untouched.
Obsolete test binaries/objects are removed from Debug/Release, reclaiming about
2.27 GiB; production apps/libraries and reference evidence are retained.
Receipts: `build/qt-test-reduction-debug-build/receipt.json`,
`build/qt-test-reduction-coordinate.log`, `build/qt-test-reduction-registered.json`
and `build/qt-test-reduction-cleanup.json`.

The current bounded production slice removes twenty unused QObject operationCounts
properties and their pure QVariantMap getters, plus their tag-report helper.
Shipping QML/main and cycle/lib have no consumers. One model-to-model reporting
edge is removed together; all semantic/domain counters stay. The reviewed
artifact has 399 deletions across 42 existing files. The refactor pass removes
sixteen now-unused header imports, moves the one still-needed map import into its
implementation, and deletes the private fallback counter formatter/accumulator
whose only consumer disappeared. Shared Builder work/products and semantic
counters are unchanged. The applied change has 450 net fewer production lines,
no new behavior, algorithm, type, branch or render/preparation/ownership change.
Debug and Release CycleQt builds pass with stable inputs (113.22 and 105.39
seconds); no UI test or app is launched. The already-passed eight retained
algorithm cases are not repeated because their owners are unchanged. A focused
LLVM18 check of the fallback implementation exits zero with one unchanged-line
static-method advisory; no new logic, math loop or type/kind branch is added.
Largest touched implementation is now 681 lines; all touched files shrink.

Final production size is 48,899 C++ implementation lines, 17,175 header lines
and 9,184 QML lines: 75,258 in total. With the retained 491 test lines the whole
tree is 75,749 rather than 199,350. This does not replace the editor-owner sharing
work identified above with a claim that the full production overhead is solved.
The formal Testing Guidelines encode the latest policy; the pre-existing user
changes elsewhere in AGENTS.md are preserved and left unstaged.

Build receipts: `build/qt-model-telemetry-debug-build/receipt.json` and
`build/qt-model-telemetry-release-build/receipt.json`. Consumer review and the
initial narrow patch are in `build/qt-telemetry-prune-candidate/`; the final
refactor also deletes the now-orphaned private fallback reporting accumulator.
