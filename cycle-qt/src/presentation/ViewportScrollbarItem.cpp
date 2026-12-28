#include <cmath>
#include <limits>

#include <QPainter>

#include "ViewportScrollbarItem.h"

namespace CycleQt {
namespace {
    QRectF nativeRect(const juce::Rectangle<float>& rect) {
        return { rect.getX(), rect.getY(), rect.getWidth(), rect.getHeight() };
    }
}

ViewportScrollbarItem::ViewportScrollbarItem(QQuickItem* parent) : QQuickPaintedItem(parent) {
    setAcceptedMouseButtons(Qt::NoButton);
    setOpaquePainting(true);
}

void ViewportScrollbarItem::setVertical(bool vertical) {
    if (m_vertical != vertical) {
        m_vertical = vertical;
        refreshFrame();
        Q_EMIT frameChanged();
    }
}

void ViewportScrollbarItem::setThumbPosition(double position) {
    if (std::isfinite(position) && m_thumbPosition != position) {
        m_thumbPosition = position;
        refreshFrame();
        Q_EMIT frameChanged();
    }
}

void ViewportScrollbarItem::setThumbSize(double size) {
    if (std::isfinite(size) && m_thumbSize != size) {
        m_thumbSize = size;
        refreshFrame();
        Q_EMIT frameChanged();
    }
}

void ViewportScrollbarItem::geometryChange(const QRectF& next, const QRectF& previous) {
    QQuickPaintedItem::geometryChange(next, previous);
    if (next.size() != previous.size()) {
        refreshFrame();
    }
}

void ViewportScrollbarItem::refreshFrame() {
    m_frame.reset();
    constexpr auto largest = std::numeric_limits<int>::max();
    if (width() > 0 && height() > 0 && width() < largest && height() < largest) {
        const int length = int(m_vertical ? height() : width());
        const int thumbStart = qRound(qBound(0.0, m_thumbPosition, 1.0) * length);
        const int thumbSize = qRound(qBound(0.0, m_thumbSize, 1.0) * length);
        m_frame = std::make_shared<const ScrollbarPresentation::Frame>(ScrollbarPresentation::frame(
                { 0, 0, int(width()), int(height()) }, m_vertical, thumbStart, thumbSize));
    }
    update();
}

void ViewportScrollbarItem::paint(QPainter* painter) {
    const auto frame = m_frame;
    painter->save();
    painter->setClipRect(boundingRect(), Qt::IntersectClip);
    painter->fillRect(boundingRect(), Qt::black);
    if (frame != nullptr) {
        painter->setRenderHint(QPainter::Antialiasing);
        painter->fillRect(nativeRect(frame->slot), QColor::fromRgba(frame->slotColour.getARGB()));
        if (!frame->thumb.isEmpty()) {
            painter->setPen(QPen(QColor::fromRgba(frame->outlineColour.getARGB()), 1));
            painter->setBrush(QColor::fromRgba(frame->thumbColour.getARGB()));
            painter->drawRect(nativeRect(frame->thumb));
        }
    }
    painter->restore();
}

}
