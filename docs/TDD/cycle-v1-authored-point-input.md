# Shared authored physical-input extraction

Status: implemented and verified for the three existing authored panels.
Spectrum will consume this shared owner in its subsequent input slice.
Owned file list: /tmp/shared-point-input-owned-paths.json. The independent text
changes in HSlider/Morph/Vertex rendering files were not modified.

The accepted design is /tmp/spectrum-selection-composition.md. Authoritative
behaviors were the three existing Time/Guide/Envelope point input items and the
already-shared MiddleZoomCapture, PointInputAdapter, PointHoverHandler and actual
model token methods. No interaction/selection/curve/navigation math was copied.

## Ownership and deletion

AuthoredPointInputItem now owns the single physical capture implementation:
model/viewport binding and serials; guarded current/captured QObject identity and
token; focus acquisition/revalidation; press/move/physical-up; quiet retirement
on hide/disable/ungrab/focus/destruction; clear-before-callback delivery; sampled
pointer position/pressed signal; cursor and viewport-wheel routing. It composes
the ONE existing MiddleZoomCapture for view-only capture.

TimePointInputItem, GuidePointInputItem and EnvelopePointInputItem each retain
only a typed model property and their actual source-specific key handler. All
three lose their captured model/token, pointer-active flag, binding/capture
serials, viewport pointer and MiddleZoomCapture fields. They no longer implement
press/move/release/focus/wheel/hover/retirement/setViewport at all. There is no
fourth Spectrum input yet.

AuthoredPointInputTarget is a non-QObject typed input/view dispatch contract.
Models implement literal forwarding plus their existing source facts; the item
borrows the contract only while its paired QPointer model identity is alive.
No SourceKind, family switch, generic command bus, history access, domain math or
new callback-bundle lifetime was added. The one dynamic_cast occurs only when a
typed model binding is installed, not on movement. MiddleZoomCapture's former
model template now receives this same guarded QObject+target pair; its source
view checks, listener ordering, navigation math owner and capture remain intact.

The model facets preserve real differences instead of imposing one family's
readiness rule:

- Time retains valid && editing && matching gesture token, cancels on rejected
  movement/missing context, and quiet-finishes through existing finishInput.
- Guide retains its old physical capture independently of semantic changed/
  clamped/stale-token returns; absent movement context does not finish it.
  Existing model drag/release/cancel remain the semantic admission authority.
  Guide Escape/A/delete/tool semantics remain in its typed key handler.
- Envelope preserves the exact matching-curve guard and same-token editing
  capture across valid=false own prepared gaps. Nonediting selection receipts
  consume held movement without inventing a drag. Physical up strips mouse-button
  facts as before; quiet finish never invents a physical marker-up operation.
  Its physical middle release still invokes completeViewRelease; Time/Guide have
  no corresponding source hook. Middle hand cursor remains Envelope-specific.

Failed post-callback press capture uses the same quiet inputFinish operation:
Envelope's prior cancelPress is already an exact alias of finishInput. There is
no extra rejection policy or speculative callback in the common interface.

The common base uses the strongest existing capture/serial/lifetime guards for
all owners, including Guide viewport destruction and focus callback survival.
It clears physical ownership before any model finish/release callback. Reentrant
binding/press changes invalidate the old continuation; an old return cannot
finish or publish pressed=false for a successor. Source-specific domain validity
and continuation choices remain unchanged. Model notifications during middle
capture validate that original view lease rather than a semantic edit token.

## Measured size and responsibilities

| File | Before | After |
|---|---:|---:|
| `cycle-qt/src/presentation/AuthoredPointInputItem.h` | 0 | 89 |
| `cycle-qt/src/presentation/AuthoredPointInputItem.cpp` | 0 | 343 |
| `cycle-qt/src/presentation/AuthoredPointInputTarget.h` | 0 | 44 |
| `cycle-qt/src/presentation/TimePointInputItem.h` | 65 | 23 |
| `cycle-qt/src/presentation/TimePointInputItem.cpp` | 340 | 53 |
| `cycle-qt/src/presentation/GuidePointInputItem.h` | 69 | 23 |
| `cycle-qt/src/presentation/GuidePointInputItem.cpp` | 343 | 65 |
| `cycle-qt/src/presentation/EnvelopePointInputItem.h` | 64 | 23 |
| `cycle-qt/src/presentation/EnvelopePointInputItem.cpp` | 357 | 34 |
| `cycle-qt/src/presentation/MiddleZoomCapture.h` | 85 | 47 |
| `cycle-qt/src/presentation/MiddleZoomCapture.cpp` | 72 | 116 |
| `cycle-qt/src/TimePointEditorModel.h` | 114 | 127 |
| `cycle-qt/src/TimePointEditorModel.cpp` | 370 | 399 |
| `cycle-qt/src/GuidePointEditorModel.h` | 101 | 114 |
| `cycle-qt/src/GuidePointEditorModel.cpp` | 313 | 346 |
| `cycle-qt/src/EnvelopePointSelectionModel.h` | 110 | 123 |
| `cycle-qt/src/EnvelopePointSelectionModel.cpp` | 315 | 357 |

Across these owned files the complete implementation shrinks from 2718 to 2326 lines,
including the new interface/base and literal model forwarding. More importantly,
three capture/lifecycle decision sites become one; the concrete item translation
units lose their physical-input responsibility. The common base's 343 lines are
one Qt physical-input lifecycle, not a domain or node-family switchboard. Existing
model files remain under 450 cpp / 150 h and receive no new lifecycle state.

## Phase complexity and required verification

Binding/press/movement/release/quiet retirement remain O(1) toolkit routing.
Event conversion copies only the small PointInteractionContext. The base stores
no mesh, geometry arrays, prepared numeric product, history action or source
coordinator. It never prepares DSP, guide tables, curves or paint geometry.
All actual movement/source work stays in the same prior domain/model methods.
No added per-sample/per-bin/per-pixel loops or scalar std::math calls exist here.

Root must wire AuthoredPointInputItem.h/.cpp and AuthoredPointInputTarget.h into
the existing CycleNative sources/automoc before building. The three current QML
type names and model/viewport/pressed/pointerPosition/hoverAt/leave APIs remain;
Guide cancelInput is inherited from the shared base. No QML or fixture changes
were required by this extraction.

Verification gates: existing Time/Guide/Envelope actual two-move, release/undo,
quiet finish, own prepared-gap, middle navigation, key/delete and reentrant
successor/destruction tests unchanged before Spectrum input is attached. Focus
reentry must retain the accepted values, skip physical-only effects on quiet
loss and leave a successor receipt intact. Preserve model/source operation counts
and mature original numerical evidence. Root owns these builds/runs; no semantic
pass is claimed by this note. git diff --check is clean at freeze.

## Verified integration

Ubuntu standalone-debug, GCC11/Qt6.5.3, explicit parallel6. Existing routed Qt
Time36, Guide20, Envelope15, Envelope Pencil5, Vertex Properties6 and Vertex
Guides5 all pass with zero failures/skips. Their two-move/release/undo, quiet
finish, middle/key/focus and retirement checks are unchanged. Existing middle/
inspector model contracts pass19 / 1,102. No new fake target test framework.
Direct MiddleZoomCapture test calls now pass the explicit guarded QObject and
its input facet, with all original semantic assertions retained. Logs:
build/shared-point-input-qt-*.log and build/shared-point-input-model-first.log.

Build: build/spectrum-selection-core-integration-build-fourth.log. Initial
compiles exposed old direct helper signatures in two test files; the fixtures
now use the actual explicit interface. Production capture code compiled without
changes. Existing C1 numeric/input cores are unchanged; no new original-math
or full frontend completion claim. Source-specific Spectrum gesture behavior,
inspector and its deferred3D counterpart remain under the active spectral TDD.

The actual frozen C1 middle-view comparison also passes9 / 817 with
CYCLE_MIDDLE_ZOOM_ORIGINAL_DIR pointing to its sealed c1-before products; log
build/shared-point-input-middle-original.log. No numeric expectation changed.
