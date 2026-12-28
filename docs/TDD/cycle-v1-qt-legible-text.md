# Cycle Qt dialog, toolbar and scale text

Use the operating system's sans-serif glyphs through the existing NativeText
component. Render 14 px dialog actions directly in the scene. The original
shared TextButtonPresentation still supplies frame geometry and focus/hover
appearance. The QML Button owns label, interaction and focus.

Use fully hinted 11 px mixed-case captions (9 px in narrow groups) on the Tool, Preset and Transport groups.
GeneralControlsPresentation supplies each caption centre and its available
space between adjacent groups. Give the captions up to 15 px above the buttons
and let narrow groups elide the text.

Use fully hinted 8 px gray plot labels in a 10 px row with 1 px horizontal
padding. The text sits directly over the plot. Top scales begin at the plot
edge, including the harmonic scale beside the spectrum title. Envelope duration
labels and IR scales use their viewport's projected
grid coordinates. The spectrum uses Spectrum2DPresentation's projected level
and harmonic positions. The Qt layer measures the actual labels and skips
collisions while keeping the grid and authoring area available. The labels follow the
existing Draw Scales and hover rules.

The plot and label layers share the same drawable rectangle. Qt Quick
composites the text over the existing GPU and painted layers. Spectrum labels
publish only when the projected text or positions change. The previous
spectrum scale texture, waveform shadow-glyph pair and painted button and
toolbar glyph paths are removed. Zoom, resize and input still use the existing
viewport. This change adds no DSP or render samples.

EffectRowPresentation still owns control and title geometry. Qt uses the actual
title font for the shared title-width calculation and draws dark titles in one
pass. QML knob and caption text uses existing model strings and effect artwork
keeps its existing paint path. Waveshaper uses its existing oversampling label
rectangle and caption. Horizontal compact slider captions use a fully hinted
10 px font. The console keeps its existing message and shortcut bounds, with a
14 px message and 12 px hints, while its original mouse icons remain in the
painted layer. Guide channel numbers use the existing combo frame's text bounds.

Verified with the standalone Release build and hidden X11 captures at those
two window sizes, 1920 × 1016 and 880 × 540. The real Save Current Preset prompt
opens after a parameter edit and Cancel dismisses it. The scale overlay passes
qmllint. Captures are in `build/qt-type-refine-before/` and
`build/qt-type-refine-release/`.
