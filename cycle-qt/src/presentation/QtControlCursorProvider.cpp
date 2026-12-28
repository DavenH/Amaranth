#include <QCursor>
#include <QGuiApplication>
#include <QQuickItem>
#include <QQuickWindow>
#include <QScreen>

#include "QtControlCursorProvider.h"

namespace CycleQt {
namespace {

juce::Point<float> rawPoint(const QPointF& point) {
    return { float(point.x()), float(point.y()) };
}

}

QtControlCursorProvider::QtControlCursorProvider(QQuickItem& owner, const QPointF& globalPosition) :
        m_owner       (&owner)
    ,   m_window      (owner.window())
    ,   m_rawPosition (rawPoint(globalPosition))
    ,   m_mouseDown   (m_rawPosition) {
    m_initialBounds = ownerBounds();
}

QtControlCursorProvider::~QtControlCursorProvider() { disableUnbounded(); }

void QtControlCursorProvider::observe(const QPointF& globalPosition) {
    m_rawPosition = rawPoint(globalPosition);
}

juce::Point<float> QtControlCursorProvider::localPosition(const QPointF& deliveredLocal) const {
    const auto local = rawPoint(deliveredLocal);
    if (m_offset.isOrigin()) {
        return local;
    }
    return local + (toLocal(m_rawPosition + m_offset) - toLocal(m_rawPosition));
}

juce::Point<float> QtControlCursorProvider::toLocal(juce::Point<float> globalPosition) const {
    if (!m_owner) {
        return {};
    }
    return rawPoint(m_owner->mapFromGlobal(QPointF(globalPosition.x, globalPosition.y)));
}

juce::Point<float> QtControlCursorProvider::toGlobal(juce::Point<float> localPosition) const {
    if (!m_owner) {
        return {};
    }
    return rawPoint(m_owner->mapToGlobal(QPointF(localPosition.x, localPosition.y)));
}

bool QtControlCursorProvider::ownerCurrent() const {
    return m_owner && m_window && m_owner->window() == m_window;
}

juce::Rectangle<int> QtControlCursorProvider::ownerBounds() const {
    if (!m_owner || m_owner->window() != m_window) {
        return m_initialBounds;
    }
    const auto topLeft = m_owner->mapToGlobal(QPointF());
    const auto bottomRight = m_owner->mapToGlobal(QPointF(m_owner->width(), m_owner->height()));
    const auto bounds = QRectF(topLeft, bottomRight).normalized().toAlignedRect();
    return { bounds.x(), bounds.y(), bounds.width(), bounds.height() };
}

bool QtControlCursorProvider::enableUnbounded() {
    if (m_unbounded) {
        return true;
    }
    if (!m_owner || !m_window || !m_window->screen()
            || QGuiApplication::platformName() != QStringLiteral("xcb")) {
        return false;
    }
    m_unbounded = true;
    m_ownsCursor = true;
    QGuiApplication::setOverrideCursor(QCursor(Qt::BlankCursor));
    return m_unbounded && m_ownsCursor;
}

bool QtControlCursorProvider::afterDrag() {
    if (!m_unbounded) {
        return true;
    }
    const auto screen = m_window ? m_window->screen() : nullptr;
    if (!screen || !m_owner) {
        return false;
    }
    const auto area = screen->availableGeometry();
    const auto update = juce::MouseInputSource::getUnboundedDragUpdate(m_rawPosition, m_offset,
            { area.x(), area.y(), area.width(), area.height() }, 1.0f, false);
    bool applied = true;
    update.apply([this] {
        return ownerBounds().toFloat().getCentre();
    }, [this](juce::Point<float> offset) {
        m_offset = offset;
    }, [this, &applied](juce::Point<float> position) {
        applied = warp(position);
    });
    return applied;
}

void QtControlCursorProvider::disableUnbounded() {
    if (m_unbounded) {
        if (ownerCurrent()) {
            const auto target = juce::MouseInputSource::getUnboundedDisableTarget(
                    m_rawPosition, 1.0f, ownerBounds());
            warp(target);
        }
        m_unbounded = false;
        m_offset = {};
    }
    if (m_ownsCursor) {
        m_ownsCursor = false;
        if (qobject_cast<QGuiApplication*>(QCoreApplication::instance())) {
            QGuiApplication::restoreOverrideCursor();
        }
    }
}

bool QtControlCursorProvider::warp(juce::Point<float> globalPosition) {
    const auto screen = m_window ? m_window->screen() : nullptr;
    if (!screen || QGuiApplication::platformName() != QStringLiteral("xcb")) {
        return false;
    }
    const auto integer = globalPosition.roundToInt();
    QCursor::setPos(screen, integer.x, integer.y);
    return true;
}

}
