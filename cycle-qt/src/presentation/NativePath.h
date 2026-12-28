#pragma once

#include <QPainterPath>

#include "JuceHeader.h"

namespace CycleQt {

inline QPainterPath nativePath(const juce::Path& source) {
    QPainterPath path;
    path.setFillRule(source.isUsingNonZeroWinding() ? Qt::WindingFill : Qt::OddEvenFill);
    juce::Path::Iterator element(source);
    while (element.next()) {
        switch (element.elementType) {
            case juce::Path::Iterator::startNewSubPath:
                path.moveTo(element.x1, element.y1);
                break;
            case juce::Path::Iterator::lineTo:
                path.lineTo(element.x1, element.y1);
                break;
            case juce::Path::Iterator::quadraticTo:
                path.quadTo(element.x1, element.y1, element.x2, element.y2);
                break;
            case juce::Path::Iterator::cubicTo:
                path.cubicTo(element.x1, element.y1, element.x2, element.y2, element.x3, element.y3);
                break;
            case juce::Path::Iterator::closePath:
                path.closeSubpath();
                break;
        }
    }
    return path;
}

}
