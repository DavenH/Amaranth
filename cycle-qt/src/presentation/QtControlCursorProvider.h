#pragma once

#include <QPointF>
#include <QPointer>

#include "JuceHeader.h"

class QQuickItem;
class QQuickWindow;

namespace CycleQt {

// Toolkit effects over the SDK's unbounded movement decisions. Coordinates are
// Qt logical global positions; initial acceptance is xcb/DPR1.
class QtControlCursorProvider final {
public:
    QtControlCursorProvider(QQuickItem& owner, const QPointF& globalPosition);
    ~QtControlCursorProvider();

    QtControlCursorProvider(const QtControlCursorProvider&) = delete;
    QtControlCursorProvider& operator=(const QtControlCursorProvider&) = delete;

    void observe(const QPointF& globalPosition);
    juce::Point<float> localPosition(const QPointF& deliveredLocal) const;
    juce::Point<float> toLocal(juce::Point<float> globalPosition) const;
    juce::Point<float> toGlobal(juce::Point<float> localPosition) const;
    juce::Point<float> mouseDownGlobal() const { return m_mouseDown; }
    juce::Rectangle<int> ownerBounds() const;
    bool ownerCurrent() const;
    bool unbounded() const { return m_unbounded; }
    bool enableUnbounded();
    bool afterDrag();
    void disableUnbounded();
    bool warp(juce::Point<float> globalPosition);

private:
    QPointer<QQuickItem> m_owner;
    QPointer<QQuickWindow> m_window;
    juce::Rectangle<int> m_initialBounds;
    juce::Point<float> m_rawPosition;
    juce::Point<float> m_offset;
    juce::Point<float> m_mouseDown;
    bool m_unbounded {};
    bool m_ownsCursor {};
};

}
