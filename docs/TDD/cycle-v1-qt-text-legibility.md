# Bounded Qt compact text: Vertex Properties and Morph

Status: implemented and verified for this bounded Vertex/Morph portion. The user authorizes clearer/crisper native text.
This bounded portion uses the existing shaping boundary and preserves original
control/domain semantics. Effect titles retain the original darker recessed
recipe after user review of the bright replacement. Compact Vertex/Morph
implementation and measured acceptance are recorded below.

## Contract and visible outcome

Use readable compact native text for Vertex Properties headings/component caption/six slider labels and Morph headings/four slider labels. At1920x1016 DPR1, the reference caption strings should occupy approximately8–9 pixels of visible glyph ink rather than the existing4–5. Use one role across these two panels, with the same font family, normal weight and native shaping. Preserve every existing control rectangle, hit target, focus/key route, scalar range, input inset, movement/depth mapping and preparation/history behavior.

Evidence: `build/qt-envelope-chooser-integrated/qt-third/envelope-chooser-preview-main.png` and `build/qt-envelope-pencil-integrated/native-final.png`, both1920x1016. Prior neutral-light ink estimates: vertex params5px, morph Position5px; these are raster estimates, not font em sizes. Larger menu/console text in the same capture is already legible and is outside this change.

Use the existing visual hierarchy: panel headings above their controls, quiet row labels within tracks, Guide/Gain captions aligned to their respective columns. Keep original words/casing initially. No extra labels, surrounding boxes, app-wide scaling or enlarged manipulation geometry.

## Existing ownership and exact units

- `NativeControlText::layout(text, ascentDescentHeight, Face::Small)` owns font resolution, QTextLayout shaping, native QRawFont metrics and glyph drawing. On Linux Small resolves Ubuntu; hinting is PreferVerticalHinting. Its height is **ascent plus descent**, not em/pixelSize. `Metrics` exposes height, ascent, advance, emPixelSize, rasterHeight and glyphCount.
- `NativeControlText::FittedText` already owns painting-thread fitting/cache, aligned bounds and elision. Call it with minimumScale1 for this role: long labels may elide, but must not be compressed horizontally to0.7. Do not copy JUCE font conversion math or add another text framework.
- `HSliderItem::labelMetrics` and paintSecond both hardcode HSliderPresentation::labelMetricHeight7.4. NativeControlText converts this to a smaller fractional em. HSliderPresentation supplies the original end anchor `(width-labelWidth-4, height/2+3)`, plus rotation for vertical sliders. That anchor was tuned to the tiny font.
- `CycleSlider.qml` instantiates either HSliderItem or its MorphSliderItem subclass. ParameterSlider inherits CycleSlider. One property transport through both Loader branches reaches every target row without changing input.
- `VertexPropertiesItem` currently measures with a JUCE Font in refreshLabels and draws with NativeControlText separately. Remove m_measureFont and the Util width dependency; measure and paint using the same native role. Shared VertexPropertiesPresentation still owns all control rectangles and semantic labels.
- `MorphPanelItem` draws headings at7.4; it already measures title advance with NativeControlText before using the shared TitleAnchor. Its slider children are the same CycleSlider path.
- Vertex guide selectors already use IndexedComboItem, whose compactIndexed font caps at12; guide gain knobs suppress value text. Those controls do not need new font APIs or renderer changes in this slice.

## Role and API: freeze this before parallel implementation

Add `inline constexpr qreal compactCaptionHeight =12.0` to `cycle-qt/src/presentation/NativeControlText.h`, documented in the existing ascent-plus-descent unit.12.0 is the initial calibration value: the observed5px ink scaled from7.4 predicts roughly8px. Accept the role only after actual Ubuntu DPR1 capture confirms8–9px reference ink; adjust this **one constant** if required. Do not choose different font heights per word or run a per-frame font-size search.

Reuse the existing Face::Small and layout/FittedText. Do not change layout's conversion, default font family, global draw behavior or default7.4 presentation constants. QRawFont/Layout caching stays on the painting thread; plain Metrics may cross the existing measurement boundary, never glyph runs.

Add `Q_PROPERTY(qreal labelFontHeight READ labelFontHeight WRITE setLabelFontHeight NOTIFY labelFontHeightChanged)` to HSliderItem. Follow IndexedComboItem's established convention: stored0 uses the existing shared7.4 default; a finite positive override uses the requested ascent/descent height. Reject negative/nonfinite values. The getter/labelMetrics/paint must use one effective-height decision. This is an ordinary local paint-style override, with no source/domain branches.

Add `property real labelFontHeight:0` to CycleSlider and forward it to **both** HSliderItem and MorphSliderItem Loader branches. The two panel frame types expose a constant `compactTextHeight` returning NativeControlText::compactCaptionHeight; their QML slider delegates bind labelFontHeight to that value. No new QML singleton/import/font service is needed.

For explicit compact horizontal labels, use the full native advance to align inside the existing row with4px right inset and vertical centering from native ascent/descent. Reuse FittedText.drawAligned(minimumScale=1). Preserve the original path for the default role and rotated vertical sliders. Font override must not change inputInset or any fill/border/depth/feedback geometry; HSliderPresentation remains their authority. Keep the original row ink first; judge contrast on the actual gradient at values0/.5/1 before adding another color property.

## Exact geometry budget and header fit

Shared Vertex layout is unchanged: rowHeight=floor((height-32)/7), right reserve=2*rowHeight+4; scalar rows start x4/y19, gap2. At representative222x211, rowHeight25, scalar width160, Guide selector width25 and gain width25. The first Guide/Gain controls start at the Red row, y46, leaving the top right Time-row slot available for header text. The component row/outline is y181..206.

Use this existing space for the Qt heading arrangement:

| Text | Scope / text bounds | Alignment |
|---|---|---|
| vertex params | Scalar-column x/width, top reserve y2..17 | Center |
| GUIDE | Union of Guide and Gain columns, top reserve y2..17 | Center across both columns |
| CURVE or CV | Guide-column x/width, empty Time-row y19..44 | Center |
| gain or gn | Gain-column x/width, same empty Time-row y19..44 | Center on the same baseline as CV |
| component curve / -- | Shared componentOutline bounds inset4 horizontally | Right aligned, vertically centered |

At12.0, full CURVE will generally exceed a25px column. Use the **existing CV abbreviation** when native measured advance exceeds the column; use existing gn when gain cannot fit. Keep font height fixed and never squeeze CURVE into the column. The full GUIDE heading remains over both columns, preserving local meaning. If even the existing abbreviations cannot fit in an actual supported layout, report the geometry limit rather than silently shrinking/overlapping text. The current app minimum is880x540; verify its actual layout and the persisted/collapsed configurations, rather than treating every synthetic library test rectangle as a product-supported panel.

Keep shared label words/applicability authoritative. VertexPropertiesItem may consume the existing Labels result with native measurement, then place the readable Qt text in these explicit text bounds; delete its JUCE measurement Font. The new Qt text arrangement replaces the old top+14 GUIDE offset and11px split-baseline placement for this item. Do not duplicate the shared control-layout algorithm or alter the C1 label recipe to move Qt text.

Morph's representative372x180 panel has25px slider rows at y18/46/74/102, approximately224px slider width, and72px of icon cells in each76px callout. Larger headings fit within its existing reserves:

- Center morph Position above the **actual slider-column bounds**, including the existing5px inset, in y1..16. This corrects the old source anchor's deliberate omission of the left inset in Qt text only.
- Center x axis / cube range / link over their existing three24px icon cells, within the20px reserve immediately above each callout. Keep their common baseline and original callout/control positions.
- Use the same role for TIME/RED/BLUE/PAN and dynamic modulation labels. Long dynamic text uses unscaled elision inside its existing row; Accessible.name and console help retain the full source label.

Use the existing light caption vocabulary. Vertex title already uses brightness.65; raise Morph headings and the component caption to the same.65 when adopting the compact role so they retain contrast against the texture. A single ink pass is preferable for tiny captions; if retaining a shadow, it goes behind ink at the existing positive offset. No dark pass over the light glyph. This choice is local to the compact headings, not a global theme change.

## Files and parallel ownership

Core/transport owner, first:

- NativeControlText.h: compact role constant only.
- HSliderItem.h/cpp: effective override, same metrics for measurement/paint, fitting within existing horizontal row.
- CycleSlider.qml: property forwarding to both paint branches.

Then independent panel owners:

- VertexPropertiesItem.h/cpp + VertexPropertiesPanel.qml: remove JUCE measurement Font; native text bounds/header fallback; six scalar delegates opt in.
- MorphPanelItem.h/cpp + MorphPanel.qml: readable native titles/bounds; four slider delegates opt in.

No production new files or CMake changes should be necessary. No VertexGuideSelector/IndexedCombo/KnobItem, source settings, DSP, domain inspector or control layout changes. Current production sizes: NativeControlText65h/163cpp, HSliderItem76h/218cpp, VertexPropertiesItem53h/127cpp, MorphPanelItem37h/84cpp. The refactor pass should remove the redundant measurement owner rather than add another font cache or style switchboard.

## Verification and completion

One focused HSlider rendering addition should exercise the opt-in role, full labels and long-label unscaled fitting while preserving the default-role original parity checks. Reuse TestHSliderRendering; retain TestNativeSliderInsetAndConsole and TestMorphFrontendRendering input/depth checks. Add compact panel rendering/geometry assertions to the existing rendering target only as needed for GUIDE/CV/gain containment, scalar/group heading centers and shared baselines; no independent typography test framework.

Run the existing actual-Main vertex scalar/Guide and native Morph workflows: their current geometry assertions must remain exact, and two-update value/depth/focus behavior must still pass. Text changes must not cause source preparation or model edits.

Root should capture the same1920x1016 state at DPR1 and2, plus the actual880x540 minimum and a collapsed/persisted layout. Compare full app and production-size Vertex/Morph crops. Record reference ink bounds for vertex params, morph Position, TIME, CV and gain;8–9px at DPR1 is the visible target, with corresponding doubled physical scale at DPR2. Check no glyph clipping, overlap, baseline wobble, accidental condensation, unreadable disabled rows or guide/gain collision. Wider inspection crops supplement the actual-size view; they are not the acceptance view.

Do not multiply font sizes by DPR manually. Keep native hinting and existing integral panel anchors. Fractional metrics alone are not a bug; if a matched capture demonstrates fuzz from a new centered baseline, snap only the compact text origin to device pixels and verify both DPRs. Do not change global NativeControlText drawing based on a hypothetical DPR defect.

Acceptance is readable compact text and correct grouping with exactly the same controls and routed semantics. Intentional Qt glyph-size/placement changes are documented adaptations; do not weaken C1 numeric/input assertions or rewrite shared font/interaction algorithms to make a screenshot agree.

## Verified result

The shared compact role uses height 12 in native ascent-plus-descent units. Actual
Vertex mixed-case heading ink spans 10 physical pixels at DPR1 and 19 at DPR2,
including descenders. This refines the initial approximate 8–9px cap-height-scale
estimate; production captures show legible, uncompressed captions with room in
the original geometry, so reducing the role to meet that estimate is unnecessary.

Actual Main at 1920×1016 and the supported 880×540 minimum passes 3 Qt checks per
DPR, with zero failures/skips. Full apps and Vertex/Morph crops at DPR1/2 were
inspected: no clipped labels, Guide/Gain collisions or changed control geometry.
The minimum layout stacks Vertex beneath Morph and retracts lower guides.
Existing actual-Main Vertex scalar/Guide workflows pass 6/5 checks with unchanged
values, depth, focus and history semantics. HSlider/Morph rendering passes
10 cases / 47,263 assertions, including unchanged default/vertical paint and
unscaled long-label fitting.

The refactor deletes the duplicate JUCE font measurement and Util dependency.
Largest touched production implementation/header are 239/83 lines; no family
branches or per-sample math were added. Owned whitespace checks and the repository
architecture audit pass. Evidence: build/qt-compact-text-integrated/manifest.json.
Other small control captions/readouts remain in the broader text audit.
