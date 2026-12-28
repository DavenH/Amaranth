# Envelope authored depth rails

Status: implemented and verified for this bounded rails slice. This bounded slice restores the original colored depth
rails and endpoint dots in the existing Envelope canvas. It adds no authored
gesture, marker rule, DSP preparation or rendering framework.

## Authority and visible behavior

`Envelope2D` inherits `Panel2D::drawDepthLinesAndVerts` without an override.
`Panel2D` sets `alwaysDrawDepthLines=true`; its line/point eligibility methods
return true. `Panel::render` submits depth lines after the curve/outline/post-curve
passes and before intercept/viewable/selected dots. Rails therefore remain
visible when the hover-only setting hides authored vertex dots. Products with
no color points draw no rails; unavailable source products are not submitted.

`Envelope2D::init` sets Guide-path and speed-path applicability false, and inherits
the non-Scratch default. Extract those two literal facts into the existing
EnvelopeCurvePresentation and make C1 consume them. Original Phase/Amp context,
all-dimension visibility and haveSpeed=false enter the existing
DepthLinePresentation::Builder unchanged. Its LinePathPreparation selector rejects
deformed paths before inspecting cubes or resources when both flags are false.
No Guide table, Scratch buffer or morph interpolation is required by this branch.

Ordinary rails retain before/mid/after positions from the certified
SnapshotView.colorPoints, two gradient segments, shared colors/alpha, Red -0.5px
and Blue +0.5px line offsets, and unshifted endpoint dots. DepthLineItem already
owns Qt projection/submission of that exact shared recipe. The gray intercept
polyline is a different pass and remains in EnvelopeCanvas.

## Ownership and translation

Add one concrete EnvelopeDepthLineModel, a DepthLineSource borrowing
EnvelopeCurveModel's certified display publication. It accepts only settled
Ready/Empty products; selection/edit admission is not repeated in this renderer
projection, so effective preview products remain valid. Numeric color points
stay owning through a retained SnapshotView;
only the Builder's owning world-coordinate product reaches painting. No borrowed
cube pointer enters a QML item or a renderer cache.

Key preparation by the full target receipt and the identity of the owning
colorPoints container. Retain the old snapshot while checking identity, so freed
storage cannot alias the key. A metadata-only publication reuses the prepared
rails. A new Empty snapshot after RT-off release still prepares its actual color
points; waveform sample count is not an identity or eligibility test.

Preparation invalidation hides retained rails until certified settlement. Target
retirement, missing/unavailable products and source destruction clear the current
publication before painting. Inactive envelopes and mouse exit do not hide rails.
Point-size changes update only presentation state. The model contains no second
preparation coordinator, source-family switch or Guide/Scratch dependency policy.
In particular, do not copy TimeDepthLineSource's resource/dependency machinery.

EnvelopeCanvas inserts the existing DepthLineItem after the authored curve and
before the existing PointOverlayItem. Main and the real QuickTest composition
supply nativeEnvelopeDepthLineModel. Existing WaveformCanvas/DepthLineSource/
DepthLineItem boundaries remain the reusable composition, numeric recipe and
toolkit renderer; no substitute line painter is introduced.

## Cost and deletion contract

Each changed certified local snapshot costs O(colorPoints) to prepare ordinary
numeric line/endpoint facts. No mesh traversal, Guide/Scratch read, source sample
copy, rasterization or durable preparation is added. Hover, selection feedback,
metadata and unrelated canonical publications perform no Builder preparation.
Navigation uses only the existing O(colorPoints) viewport projection, matching
the required original local render cost. Original C1 still submits through its
shared Panel2D path; only the duplicated literal initialization facts are deleted.

## Verification

Use real Cello Volume/Pitch/Scratch source publications. Verify owning point
identity and exact ordinary positions/colors/offsets through the shared renderer,
hover-independent visibility, RT-off Empty-wave/color-point behavior, zero
navigation/source/Guide preparation, metadata reuse, source/group/load retirement
and immutable retained products. A routed Envelope case must confirm the actual
DepthLineItem receives this source and remains visible after pointer exit.

The original ordinary math and renderer already have independent evidence from
the C1 Panel2D recorder and sealed Time depth traces, including gradients,
unshifted endpoints and DPR1/2 footprints. Reuse that proof explicitly; comparing
the new model against the same Builder alone is not an independent numerical
oracle. A separate Envelope-specific old-GL pixel baseline is not yet captured.
The actual Envelope inheritance/flags and real-preset native identity/cost proof
cover the new source wiring; report the remaining pixel-proof scope honestly.

Root owns builds, original/routed evidence, review and commit. Passing this slice
does not complete Spectrum/3D overlays or remaining Envelope gestures.


## Integrated evidence and review

Evidence: `build/qt-envelope-overlays-integrated/manifest.json`. Ubuntu standalone
Debug / GCC11 / Qt6.5.3 builds CycleQt, CycleNativeViewModel_tests,
CycleNativeView_tests and CycleNativeControlRendering_tests with `--parallel 6`.

- Native rails and retained Envelope source/selection/middle tests pass
  17 cases / 339,077 assertions with all original Envelope directories enabled.
  The first run exposed an incorrect test assumption that every group has rail
  segments: actual Cello Pitch has an empty color-point product at this morph.
  The corrected test asserts exact empty lines/endpoints there, while Volume
  explicitly proves populated rails, including RT-off cleared-wave publication.
  Scratch is checked against its actual prepared product too. No fake rail is
  synthesized and no original data or numeric expectation is approximated.
- Routed Envelope passes 9 Qt checks with zero failures/skips. The real parked
  Cello image changes when the actual DepthLineItem is hidden, then returns
  exactly when restored. Two-update Red/Blue movements publish the new rails;
  Time/Pan/hover, wheel, scrollbars, metadata and resizing reuse preparation.
- Existing Envelope painting and original Time depth-line rendering pass
  11 / 13,594 using actual xcb/OpenGL and the preserved shipping-configured
  C1 command directory. This is reuse of the already independent ordinary
  renderer proof, not a claim of a new Envelope-specific GL pixel baseline.
- Both no-legacy boundaries pass. The real Cello application capture exits 0,
  and its 1920×1016 image plus routed Envelope crop were inspected. No assertion,
  leak or QML diagnostic was found in the native/routed/application logs.

Production review: EnvelopeDepthLineModel123cpp/64h; app main415cpp; existing
EnvelopeCurvePresentation113cpp/45h and Envelope2D419cpp. The model's only domain
collaborators are the certified curve producer and settings. A draft duplicated
edit-admission guard was removed before verification; paint consumes the same
certified display product as the curve, including effective previews. No mature
rendering body, source preparation coordinator or Guide/Scratch policy is copied.
No scalar math hot loop or new type-family branch was added. Whitespace/style
checks pass; the architecture audit has only existing V2 triggers. clang-tidy
is unavailable. Unrelated user/V2 changes remain outside this commit.

Colored hover-width feedback is a separate paint slice in progress, with its own
GL comparison and outstanding color-coverage measurement; no pass is claimed
here. Remaining Envelope gestures and other panels' overlays stay incomplete.
