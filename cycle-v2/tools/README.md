# Isolated Linux text comparison

This experiment uses real JUCE and Pango/Cairo rendering. It does not alter
Cycle's text, font sizes, caches, OpenGL renderer, or production dependencies.
Python/Pillow only validates and assembles the rendered tiles; it does not
render the sample text.

## Build and run

Requirements: the repository's configured JUCE SDK and compiler, Linux
`pangocairo`, `pangoft2` and `fontconfig` development packages, `fc-match`,
Python 3.9+ and Pillow. No Python Pango bindings are required.

From the repository root:

```sh
cmake --preset standalone-debug -DCYCLE_BUILD_TEXT_COMPARISON=ON
cmake --build --preset standalone-debug --target CycleV2TextComparison --parallel "$(nproc)"
python3 scripts/compare_linux_text.py
```

The optional CMake switch defaults to OFF. It adds Pango/Cairo dependencies to
this helper only. Use a consistently configured compiler for the helper and
`AmaranthLib`; do not mix GCC 9 and GCC 11 objects. The branch's existing
serializer requires a compiler supporting floating-point `std::to_chars` when
building Cycle itself.

Outputs default to `build/text-comparison/` (ignored build artifacts):

- `focus-regular-1x.png` and `focus-bold-1x.png`: narrow native-pixel sheets for
  convenient 100% review; each stacks the four renderers with label, stem and
  numeric probes.
- Eight `comparison-*.png` sheets: regular/bold, 1x/2x, and integer/half-logical-
  pixel positions. The half-logical-pixel position becomes an integer device
  position at 2x.
- Individual PNG tiles, `request.json`, native `results.json`, and `report.json`
  with file hashes, versions, settings, calibration and validation checks.

Run a second family or explicitly pin files:

```sh
python3 scripts/compare_linux_text.py --font-family "DejaVu Sans" --output build/text-comparison-dejavu
python3 scripts/compare_linux_text.py --font-file /usr/share/fonts/truetype/ubuntu/Ubuntu-R.ttf --bold-font-file /usr/share/fonts/truetype/ubuntu/Ubuntu-B.ttf
```

`--renderer` selects a helper from a different build directory. `--timeout`
bounds each subprocess. A display server is not required for the offscreen
experiment; desktop settings are queried read-only where available.

## Comparison contract

The 56 sample requests cover JUCE heights 9, 10.5, 12, 14 and 18, two weights,
two scales, two position phases, and extra ambiguity/numeric probes. Each
request produces:

1. JUCE direct software rendering onto an opaque background.
2. The same JUCE text rendered to a transparent ARGB layer, then composited at
   the same device-pixel origin onto the same opaque background.
3. Pango/Cairo slight-hinted grayscale.
4. Pango/Cairo slight-hinted horizontal RGB LCD/subpixel rendering, drawn
   directly onto its final opaque RGB surface.

All samples use neutral `#e8e8e8` text on `#181818`. The helper loads the actual
font file bytes into JUCE. Pango gets a private Fontconfig configuration
containing only that file; its resolved file and face index are verified.
Regular/bold files are independently resolved and hashed. This excludes
uncontrolled family substitutions and system fallback from the experiment;
it is not a test of multilingual fallback.

Font sizes are not compared by their incompatible numeric units. Pango's
absolute pixel size is calibrated against JUCE's unhinted capital `H` outline
height, with Cairo hinting and hint metrics disabled during calibration. That
logical calibration is reused at 2x. The actual Pango samples then enable
slight hinting while leaving hint metrics off to limit advance-width changes.
Both renderers share the explicit baseline and starting position. This is a
controlled rendering experiment, not a claim of exact GTK editor defaults.

Validation rejects font substitution, missing glyphs, assertions, missing or
empty images, wrong dimensions, transparency, non-neutral grayscale samples,
and cap-height mismatch. A transparent JUCE roundtrip may introduce one-level
8-bit alpha rounding; the report records exact equality, maximum channel
difference, and differing pixel count, and rejects differences above one.
LCD output must have actual colour-channel differences or is reported as
unsupported, not silently called a successful LCD comparison.

## Reviewing the result

Open the focus sheets at **100% zoom** first. Do not judge a browser/chat preview
that scales the entire sheet to fit. The 2x sheets contain twice as many pixels;
review them at an appropriate physical scale on a 2x display. Magnified crops
help explain coverage, but do not establish actual-size legibility.

Look for consistent stems, counters, punctuation and spacing, not simply a
heavier result. Compare gray against LCD separately. LCD output is meaningful
only for compatible horizontal RGB panels at native resolution without further
scaling, rotation, transparency or background changes. Other displays may need
BGR or grayscale instead.

The cache column is a **synthetic transparent-layer roundtrip**, not Cycle's
actual node cache. The helper is software-only, not an OpenGL/compositor test.
Before choosing a production renderer, compare actual Cycle captures and a
live native editor at matched visible sizes, and verify performance, editing
metrics, fallback, mixed-DPI transitions and accessibility. Do not interpret
pixel-validation success as proof that one renderer looks better.

## Tests

```sh
python3 -m unittest discover -s scripts/tests -p test_compare_linux_text.py -v
```

The Python tests cover protocol failures, font/size checks, colour and opacity,
calibration tolerance, cache-rounding thresholds, and exact tile preservation.
The actual native run supplies the renderer integration proof; the tests do
not substitute Pillow output for JUCE or Pango evidence.
