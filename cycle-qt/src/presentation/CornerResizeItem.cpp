#include <cmath>
#include <cstring>

#include <QPainter>
#include <QQuickWindow>

#include "CornerResizeItem.h"

namespace CycleQt {

CornerResizeItem::CornerResizeItem(QQuickItem* parent) : QQuickPaintedItem(parent) {
    setImplicitSize(CornerResizePresentation::windowSize, CornerResizePresentation::windowSize);
    setAcceptedMouseButtons(Qt::NoButton);
    setClip(true);
}

void CornerResizeItem::geometryChange(const QRectF& next, const QRectF& previous) {
    QQuickPaintedItem::geometryChange(next, previous);
    if (next.size() != previous.size()) {
        refreshArtwork(window() != nullptr ? window()->effectiveDevicePixelRatio() : 1);
    }
}

void CornerResizeItem::itemChange(ItemChange change, const ItemChangeData& value) {
    QQuickPaintedItem::itemChange(change, value);
    if (change == ItemSceneChange) {
        refreshArtwork(value.window != nullptr ? value.window->effectiveDevicePixelRatio() : 1);
    } else if (change == ItemDevicePixelRatioHasChanged) {
        refreshArtwork(value.realValue);
    }
}

void CornerResizeItem::refreshArtwork(qreal devicePixelRatio) {
    if (!(devicePixelRatio > 0) || !std::isfinite(devicePixelRatio)) {
        return;
    }
    const QSize logicalSize { int(width()), int(height()) };
    if (m_artworkSize == logicalSize && m_artworkScale == devicePixelRatio) {
        return;
    }
    m_artworkSize = logicalSize;
    m_artworkScale = devicePixelRatio;
    const auto artwork = CornerResizePresentation::rasterImage(logicalSize.width(), logicalSize.height(),
            float(devicePixelRatio));
    if (artwork.isNull()) {
        m_artwork = {};
    } else {
        m_artwork = QImage(artwork.getWidth(), artwork.getHeight(), QImage::Format_ARGB32_Premultiplied);
        m_artwork.setDevicePixelRatio(devicePixelRatio);
        const juce::Image::BitmapData pixels(artwork, juce::Image::BitmapData::readOnly);
        static_assert(sizeof(juce::PixelARGB) == sizeof(QRgb));
        // Both formats own native-order premultiplied ARGB pixels. Copy the
        // fixed artwork once; native paint never forwards to JUCE graphics.
        for (int row = 0; row < artwork.getHeight(); ++row) {
            std::memcpy(m_artwork.scanLine(row), pixels.getLinePointer(row),
                    std::size_t(artwork.getWidth()) * sizeof(juce::PixelARGB));
        }
    }
    update();
}

void CornerResizeItem::paint(QPainter* painter) {
    painter->drawImage(QPoint(), m_artwork);
}

}
