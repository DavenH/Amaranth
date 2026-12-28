#pragma once

#include <QWheelEvent>

#include "WaveformViewportModel.h"

namespace CycleQt {

struct ViewportWheelFacts {
    float deltaY {};
    bool smooth {};
    bool shift {};
    bool vertical {};
};

inline ViewportWheelFacts viewportWheelFacts(const QWheelEvent& event) {
    // JUCE uses 50/256 per notch and 0.5/256 per precise scrolling pixel.
    const bool smooth = !event.pixelDelta().isNull();
    const float deltaY = smooth ? event.pixelDelta().y() * (0.5f / 256.f)
            : event.angleDelta().y() * (50.f / (256.f * 120.f));
    const auto modifiers = event.modifiers();
    return { deltaY, smooth, modifiers.testFlag(Qt::ShiftModifier),
             modifiers.testFlag(Qt::ControlModifier) || modifiers.testFlag(Qt::MetaModifier) };
}

// Preserve the existing WaveformItem wheel transport for surfaces above it.
inline void applyViewportWheel(WaveformViewportModel* viewport, QWheelEvent& event) {
    event.setAccepted(viewport != nullptr);
    if (viewport == nullptr) {
        return;
    }
    const auto facts = viewportWheelFacts(event);
    viewport->wheel(facts.deltaY, facts.smooth, facts.shift, facts.vertical, event.position().x(), event.position().y());
}

}
