# Established widget rendering test pruning

Status: source removal, retained suites and rebuilt source/Catch inventories verified.
This bounded cleanup does not advance frontend parity.

## Scope and retained contracts

Retire only four historical C1 widget capture/export translation units from
`cycle/src/App/tests/`. Production rendering, input, ownership and lifecycle stay with
their existing shared/C1/Qt owners; this change introduces no adapter or algorithm.
Original frozen artifacts, manifests, capture scripts and reference proofs remain.

| Removed source | Retained active coverage |
| --- | --- |
| `TestHSliderPresentationProof.cpp` | `lib/tests/TestHSliderPresentation.cpp`, `cycle-qt/tests/TestHSliderRendering.cpp` and the C1 `TestHSliderPresentation.cpp` baseline preserve geometry, maximum-relative values, alpha, feedback, clipping, DPI, text and paint-pass contracts. |
| `TestKnobPresentationProof.cpp` | `lib/tests/TestKnobPresentation.cpp` and `cycle-qt/tests/TestKnobRendering.cpp` preserve original resize factors, radii, arcs, gradients, text, clipping and painter state. |
| `TestIconButtonPresentationProof.cpp` | `lib/tests/TestIconButtonPresentation.cpp` and `cycle-qt/tests/TestIconButtonRendering.cpp` preserve effect priority, applicability, placement, independent decoration/outline passes, original atlas bytes and clipping. |
| `TestTwoStateButtonPresentationProof.cpp` | `lib/tests/TestTwoStateButtonPresentation.cpp` and `cycle-qt/tests/TestTwoStateButtonRendering.cpp` preserve externally owned state, odd/negative centering, unequal image extents, original assets and painter state. C1 `TestPlaybackPanel.cpp`, Qt `TestPlaybackModel.cpp` and `TestPlaybackRendering.cpp` retain actual transport state and workflow proof. |

The removed TwoStateButton harness also recorded direct legacy message/toggle method
observations. Those remain historical characterization in Git and the frozen evidence;
the native frontend owns state externally and does not adopt a toolkit toggle workflow.
No domain numeric, interaction or reference proof is removed. The four lib suites above
retain 15 numeric cases, and the four Qt widget suites retain 13 rendering cases.

## Retired inventory

Only these Catch2 cases disappear from `Cycle_tests`:

- `Real HSlider presentation retains its pre-extraction pixel oracle`
- `Real Knob presentation retains its pre-extraction image oracle`
- `Real IconButton presentation retains its pre-extraction oracle`
- `Real TwoStateButton retains its frozen presentation and state-method observations`

The cases used optional `CYCLE_*_ORACLE_EXPORT`/`CYCLE_*_ORACLE_EXPECT` environment
variables. Without either path, the first three rendered their old matrices with only
validity/count checks; TwoStateButton skipped. The removal retires 955 lines / 39,405
source bytes and four translation units. The first three default paths performed 844
widget paint calls in total, including both Knob text/body products.

All four include only shared `Support/CycleTestHarness.h` as local test support; it has
41 other direct C++ consumers. No Support file becomes unused. CMake collects these
sources through `cycle/CMakeLists.txt`'s `GLOB_RECURSE`, without `CONFIGURE_DEPENDS`, so
normal reconfiguration updates the source inventory; no CMake source-list edit is needed.

## Validation boundary

The earlier native calibration prune is committed in `34b2f246`; its retained-widget
receipt is `build/qt-rendering-test-prune/manifest.json`. That receipt is prior evidence,
not a new test run for this deletion.

Static verification confirms only the four source deletions and this note belong to the
cleanup, with no dangling source/env-var consumers in Cycle, Qt, lib or scripts. The
retained lib/Qt source inventories above are unchanged, and `git diff --check` passes.
There is no production C++ change, new support dependency or copied domain behavior.

Retained active suites pass with no skips: lib widget numeric contracts report 15 cases /
375 assertions in `build/established-rendering-prune-retained-numeric.log`; Qt widget
rendering reports 13 cases / 82,910 assertions in
`build/established-rendering-prune-retained-rendering.log`.

No configure or build was run for this deletion. The next original fixture configure
will refresh the C1 source inventory once. Verify the four names above are absent from
the resulting `Cycle_tests` source/Catch inventory. Broader unaffected widget matrices
are unnecessary for deleting historical exporters.

The Clear reference configure/build refreshed the real source and discovered Catch
inventories. All four exporter source entries and Catch names are absent; the
retained C1 HSlider baseline remains. Receipt:
`build/qt-rendering-test-prune/final-exporter-prune.json`, configure/build logs
`build/surface-clear-configure.log` and `build/surface-clear-original-build.log`.
