# Cycle V2 Linux display fidelity

Status: implemented

## Problem

On a 1x Ubuntu display, cached node text is softened by a second image resampling
pass and legacy OpenGL curve points retain the framebuffer sizes tuned on a 2x
display. The Trimesh editor also inherits the monitor aspect ratio, producing an
over-wide editor with truncated parameter labels. JUCE's Linux native title bar
does not expose a client area in which its `MenuBarComponent` can be embedded.

## Design

- `NodeCanvasNodeLayerCache` remains authoritative for cached node compositing.
  Cached images are drawn at the reciprocal physical scale on a physical-pixel
  boundary, without stretching them back to fractional logical dimensions.
- `CommonGL` remains authoritative for legacy panel raster primitives. It maps
  the existing Retina-tuned line and point sizes to the active framebuffer
  density; panel geometry and interaction hit targets are unchanged.
- `NodeViewModule` remains authoritative for expanded-editor sizing. Trimesh
  retains its existing proportional height and gains a maximum aspect ratio.
- `TrimeshSidePanelRenderer` retains the existing control layout and reserves
  enough label width for the longest built-in parameter name.
- Keep the native Linux title bar. Moving menus into it would require replacing
  native window decoration with a custom title bar, including move, resize,
  maximise, accessibility, and desktop-theme behavior. That is a separate app
  shell design decision rather than a menu layout adjustment.

## Completion criteria

- Node cache composition is pixel-exact at 1x and 2x.
- Curve points and non-unit strokes are perceptually consistent at 1x and 2x;
  interaction targets do not shrink.
- Trimesh editors never exceed a 1.65:1 aspect ratio and remain centred.
- Vertex parameter labels render without ellipsis at production widths.
- Focused tests, an Ubuntu build, and actual-size Ubuntu screenshots pass review.

## Verification

- `cmake --build --preset tests --parallel 10`
- Focused Canvas cache tests: 116 assertions in 6 test cases
- Focused Trimesh geometry tests: 47 assertions in 7 test cases
- `cmake --build --preset standalone-debug --target CycleV2 --parallel 10`
- Ubuntu actual-size captures: `/tmp/envelope-ui.png` and `/tmp/trimesh-ui.png`

## Stable end state

The density conversion stays at the OpenGL raster boundary and the aspect-ratio
constraint stays in editor sizing. No compatibility adapter or duplicated
rendering behavior is introduced.

## Open follow-up: native-quality text at 1x

Investigation date: 2026-10-18. The cache-composition fix above does not establish
parity with a desktop text renderer. The user still finds ordinary JUCE text
unacceptably fuzzy on non-Retina displays; the target is editor-like clarity,
not merely larger or bolder text.

Source inspection of the installed JUCE 8.0.4 SDK establishes:

- `juce_Fonts_freetype.cpp:387–405` creates a HarfBuzz font from a FreeType face.
  Ordinary outline glyphs subsequently go through
  `juce_Typeface.cpp:524–549`: outline extraction, scaling, and a JUCE coverage
  `EdgeTable`, without FreeType bitmap hinting/grid fitting.
- The software and OpenGL glyph paths consume grayscale coverage; neither
  supplies an RGB/BGR LCD text-rendering mode.
- `FontOptions` has no hinting, LCD antialiasing, or text-gamma switch.
  Portable versus legacy metrics controls sizing, not rasterization quality.
- Where fontconfig matching is enabled, `juce_Fonts_freetype.cpp:498–540`
  consumes the matched file and face index, not the hinting/LCD render settings.
- This desktop reports `rgba` antialiasing, `slight` hinting, text scale 1.0,
  and native 2560x1080/1920x1080 outputs. These settings were queried, not changed.

These facts identify a plausible renderer-level source of softness, not a
completed visual diagnosis or proof that every blurry label has the same cause.
`NodeCanvasNodeLayerCache` already aligns its cached image composition to device
pixels. Fractional text transforms and other cache paths still need controlled
comparison; do not remove working caching speculatively.

### Comparison slice and proposed integration

Produce a same-face, same-visible-size, same-colour comparison at 1x between
stock JUCE and Pango/Cairo, with an ordinary GTK editor as a desktop reference.
Compare direct and cached text, integer and fractional placements, normal and
bold weights, and representative 9/10.5/12/14/18-pixel UI roles. Review at actual
size and 2x; magnified pixels alone are not a legibility acceptance test.

If native rendering demonstrates the desired improvement, design a narrow
Linux text boundary around the mature Pango/Cairo implementation. Pango/Cairo
must own shaping, fallback, measurement and rasterization unchanged; the
boundary may translate font/text/layout requests, physical scale, lifecycle,
and final image compositing. Keep it below UI orchestration, off audio threads,
with explicit worker/render-thread ownership and bounded caches. Measurement
and drawing must agree, including truncation and editable-control behavior.

Do not ship per-label replacements or copy shaping/rasterization logic. A
custom JUCE `Typeface` alone must not be assumed to replace all glyph drawing:
verify JUCE's HarfBuzz and layer contracts first. Check plugin portability,
non-Linux fallback, mixed-DPI invalidation, selection/caret alignment, zoom,
transparent surfaces, and UI rendering cost before broad integration. LCD
coverage requires explicit opaque-background and panel-order handling; prefer
correct hinted grayscale where those requirements cannot be met.

Completion requires production-size reference comparisons and semantic tests
for measurement, fallback, editing and scale changes. No production text
backend or typography was changed in this investigation.

### Implemented comparison harness

The isolated comparison slice is implemented; native-renderer integration and
live-editor/production-window parity remain open. Usage and the full experiment
contract are in `cycle-v2/tools/README.md`.

- `CycleV2TextComparison` delegates unchanged glyph shaping and rasterization to
  JUCE and Pango/Cairo. It translates font files, cap-height sizing, baseline,
  phase and output images only; it does not implement a text engine. The
  optional `CYCLE_BUILD_TEXT_COMPARISON` target is OFF by default and adds no
  Pango dependency to Cycle itself.
- `scripts/compare_linux_text.py` resolves and hashes actual regular/bold font
  files, runs the helper, validates the resulting pixels/metadata, and assembles
  sheets without resizing. Pillow draws sheet labels only.
- Each family produces 56 requests and 224 native PNG tiles: five font heights
  and two probes across weights, scales and position phases. Four renderers are
  compared: JUCE direct, JUCE transparent-layer roundtrip, Pango hinted gray,
  and Pango hinted RGB LCD. The cache is synthetic, not Cycle/OpenGL.
- Matching uses unhinted capital-H height and explicit shared baselines.
  Pango's actual matched file is checked against the bytes loaded into JUCE.
  Slight hinting and disabled hint metrics are explicit experimental settings,
  not a claim of matching every editor's defaults.
- The report records cache-roundtrip differences (up to one 8-bit intensity
  level from alpha rounding), cap-height error, font identity, opacity,
  nonempty text, grayscale neutrality, LCD support for every sample, versions,
  hashes and desktop settings. Missing glyphs and JUCE assertions fail the run.

Validation on Ubuntu: the optional target builds with GCC 11 using
`--parallel 6`; offscreen runs with `DISPLAY` unset pass for Ubuntu and DejaVu
Sans. Artifacts: `build/text-comparison/` and
`build/text-comparison-dejavu/`, including narrow `focus-regular-1x.png` and
`focus-bold-1x.png` sheets. Python protocol/image-validation tests pass. The
architecture audit reports only existing production size triggers; the helper
has no graph, model, audio-thread or UI interaction dependencies.

Visual review of the generated native-size focus sheets confirms that the
experiment exposes distinct LCD coverage and small gray-renderer differences;
it does not establish user preference or production-renderer acceptance.
Do not mark native text parity complete based on these artifacts.
