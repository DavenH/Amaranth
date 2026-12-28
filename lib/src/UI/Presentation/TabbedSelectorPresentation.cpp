#include <Util/Util.h>

#include "TabbedSelectorPresentation.h"

namespace TabbedSelectorPresentation {
namespace {

juce::Path tabPath(const Geometry& geometry, int index, bool selected) {
    constexpr float halfPi = juce::MathConstants<float>::halfPi;
    constexpr float rad = float(radius);
    const float startY = float(verticalSpace + index * geometry.tabHeight);
    const float endY = startY + float(geometry.tabHeight) - 2;
    const float endX = float(geometry.width - 2);
    juce::Path path;
    path.startNewSubPath(0, startY);
    if (selected && index > 0) {
        path.addCentredArc(rad, startY - 2 * rad, rad, 2 * rad, 0, 3 * halfPi, 2 * halfPi, false);
    }
    path.lineTo(endX - rad, startY);
    path.addCentredArc(endX - rad - 1, startY + rad, rad, rad, 0, 0, halfPi, false);
    path.lineTo(endX - 1, endY - rad);
    path.addCentredArc(endX - rad - 1, endY - rad, rad, rad, 0, halfPi, 2 * halfPi, false);
    path.lineTo(selected ? rad : 0, endY);
    if (selected && index < geometry.tabCount - 1) {
        path.addCentredArc(rad, endY + 2 * rad, rad, 2 * rad, 0, 4 * halfPi, 3 * halfPi, false);
    } else if (selected) {
        path.lineTo(0, endY);
    }
    if (selected) {
        path.lineTo(0, float(geometry.height));
    }
    path.closeSubPath();
    return path;
}

Shape shape(const Geometry& geometry, int index, int selectedTab, int hoveredTab) {
    Shape result;
    result.selected = index == selectedTab;
    result.path = tabPath(geometry, index, result.selected);
    result.fill = result.selected ? juce::Colour(0.60f, 0.35f, 0.25f, 1.f)
                                  : juce::Colour::greyLevel(index == hoveredTab ? 0.20f : 0.15f);
    result.outline = juce::Colour(0.60f, 0.35f, 0.40f, 1.f);
    if (result.selected) {
        juce::PathStrokeType(1.f).createStrokedPath(result.outlinePath, result.path,
                                                  juce::AffineTransform::translation(-0.5f, -0.5f));
    }
    return result;
}

juce::AffineTransform labelTransform(const Geometry& geometry, const Label& label, float scale) {
    return juce::AffineTransform::rotation(juce::MathConstants<float>::halfPi)
            .scaled(1.f, scale).translated(4, float(label.startY)).translated(float(geometry.width - 6), 0);
}

}

Geometry geometry(int width, int height, int tabCount) {
    const int tabHeight = tabCount == 0 ? 1 : int(float(height - verticalSpace * 2) / float(tabCount) - 0.5f);
    return { width, height, tabCount, tabHeight };
}

juce::Rectangle<int> tabBounds(const Geometry& geometry, int index) {
    if (!juce::isPositiveAndBelow(index, geometry.tabCount)) {
        return {};
    }
    return { 0, index * geometry.tabHeight, geometry.width, geometry.tabHeight };
}

int hitTest(const Geometry& geometry, juce::Point<int> position) {
    for (int index = 0; index < geometry.tabCount; ++index) {
        if (tabBounds(geometry, index).contains(position)) {
            return index;
        }
    }
    return -1;
}

Frame frame(const Geometry& geometry, const juce::StringArray& names, int selectedTab, int hoveredTab) {
    Frame result;
    result.geometry = geometry;
    result.shapes.reserve(std::size_t(geometry.tabCount));
    result.labels.reserve(std::size_t(names.size()));
    for (int index = 0; index < geometry.tabCount; ++index) {
        if (index != selectedTab) {
            result.shapes.push_back(shape(geometry, index, selectedTab, hoveredTab));
        }
    }
    if (juce::isPositiveAndBelow(selectedTab, geometry.tabCount)) {
        result.shapes.push_back(shape(geometry, selectedTab, selectedTab, hoveredTab));
    }
    for (int index = 0; index < names.size(); ++index) {
        const bool selected = index == selectedTab;
        const float brightness = 0.3f + (selected ? 0.28f : index == hoveredTab ? 0.18f : 0.f);
        result.labels.push_back({ names[index].toUpperCase(), { 0, 0, geometry.tabHeight, geometry.width },
            InsetLabelPresentation::coloured(selected ? 0.45f : 0.f, brightness, { -0.8f, 0.8f }),
            verticalSpace + index * geometry.tabHeight });
    }
    return result;
}

juce::AffineTransform textTransform(const Geometry& geometry, const Label& label, int measuredNameWidth) {
    const float scale = measuredNameWidth == 0 ? 1.f
            : float(juce::jmin(geometry.tabHeight - 20, measuredNameWidth)) / float(measuredNameWidth);
    return labelTransform(geometry, label, scale);
}

juce::AffineTransform unscaledTextTransform(const Geometry& geometry, const Label& label) {
    return labelTransform(geometry, label, 1.f);
}

void paint(juce::Graphics& graphics, const Frame& frame) {
    graphics.fillAll(frame.background);
    for (const auto& shape : frame.shapes) {
        graphics.setColour(shape.fill);
        graphics.fillPath(shape.path);
        if (shape.selected) {
            graphics.setColour(shape.outline);
            graphics.fillPath(shape.outlinePath);
        }
    }
    const juce::Font measureFont(juce::FontOptions(measurementFontHeight, juce::Font::bold));
    const juce::Font labelFont(juce::FontOptions(InsetLabelPresentation::fontHeight, juce::Font::bold));
    graphics.setFont(measureFont);
    for (const auto& label : frame.labels) {
        if (label.bounds.isEmpty() || label.text.isEmpty()) {
            continue;
        }
        const int nameWidth = juce::roundToInt(Util::getStringWidth(measureFont, label.text));
        juce::Image image(juce::Image::ARGB, label.bounds.getWidth(), label.bounds.getHeight(), true);
        juce::Graphics temporary(image);
        InsetLabelPresentation::paint(temporary, label.bounds, label.text, label.style, labelFont);
        graphics.drawImageTransformed(image, textTransform(frame.geometry, label, nameWidth));
    }
}

}
