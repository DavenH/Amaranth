#include <UI/MiscGraphics.h>
#include <Util/Util.h>

#include "PresetBrowserJucePainter.h"

namespace PresetBrowserJucePainter {

void frame(juce::Graphics& graphics, const PresetBrowserPresentation::Frame& frame, const juce::Font& captionFont) {
    graphics.fillAll(frame.background);
    graphics.setFont(captionFont);
    for (const auto& caption : frame.captions) {
        const int width = juce::roundToInt(Util::getStringWidth(captionFont, caption.text));
        const int x = caption.area.getX() + (caption.area.getWidth() - width) / 2;
        MiscGraphics::drawShadowedText(graphics, caption.text, x, caption.baseline, captionFont,
                                      frame.captionInk.getFloatRed());
    }
}

void rowBackground(juce::Graphics& graphics, const PresetBrowserPresentation::RowBackground& background) {
    juce::ColourGradient gradient(background.stops.front(), 0, 0, background.stops.back(),
                                   0, float(background.height), false);
    gradient.addColour(0.5, background.stops[1]);
    graphics.setGradientFill(gradient);
    graphics.fillAll();
}

void cell(juce::Graphics& graphics, const PresetBrowserPresentation::Cell& cell) {
    using PresetBrowserPresentation::TextAlignment;
    for (const auto& text : cell.texts) {
        if (text.alignment == TextAlignment::Baseline && text.shadow) {
            MiscGraphics::drawShadowedText(graphics, text.text, text.baseline.x, text.baseline.y,
                                          juce::Font(juce::FontOptions(text.fontHeight)), text.ink.getFloatRed());
            continue;
        }
        graphics.setFont(text.fontHeight);
        graphics.setColour(text.ink);
        if (text.alignment == TextAlignment::Baseline) {
            graphics.drawSingleLineText(text.text, text.baseline.x, text.baseline.y);
        } else {
            graphics.drawText(text.text, text.bounds, text.alignment == TextAlignment::Right
                    ? juce::Justification::centredRight : juce::Justification::centredLeft, true);
        }
    }
    graphics.setColour(cell.dividerInk);
    graphics.fillRect(cell.divider);
}

void rating(juce::Graphics& graphics, const PresetBrowserPresentation::Rating& rating) {
    graphics.setColour(rating.background);
    for (int index = 0; index < rating.lineCount; ++index) {
        graphics.drawHorizontalLine(index * 2 + 1, 0, float(rating.width));
    }
    graphics.setColour(rating.foreground);
    for (int index = 0; index < rating.lineCount; ++index) {
        graphics.drawHorizontalLine(index * 2 + 1, 0, float(rating.filledWidth));
    }
}

}
