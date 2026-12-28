#include <utility>

#include "PresetBrowserFrameItem.h"
#include "PresetBrowserPainting.h"

namespace CycleQt {

PresetBrowserFrameItem::PresetBrowserFrameItem(QQuickItem* parent) :
        QQuickPaintedItem (parent) {
    PresetBrowserPainting::initialize(*this);
    setImplicitSize(PresetBrowserPresentation::preferredWidth, PresetBrowserPresentation::preferredHeight);
    prepare();
}

QRectF PresetBrowserFrameItem::navigationBounds() const {
    return PresetBrowserPainting::nativeRect(m_frame->navigation);
}

QRectF PresetBrowserFrameItem::searchBounds() const {
    return PresetBrowserPainting::nativeRect(m_frame->search);
}

QRectF PresetBrowserFrameItem::tagsBounds() const {
    return PresetBrowserPainting::nativeRect(m_frame->tags);
}

QRectF PresetBrowserFrameItem::tableBounds() const {
    return PresetBrowserPainting::nativeRect(m_frame->table);
}

void PresetBrowserFrameItem::setScrollbarWidth(int width) {
    width = qMax(0, width);
    if (m_scrollbarWidth == width) {
        return;
    }
    m_scrollbarWidth = width;
    prepare();
}

void PresetBrowserFrameItem::geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) {
    QQuickPaintedItem::geometryChange(newGeometry, oldGeometry);
    if (newGeometry.size() != oldGeometry.size()) {
        prepare();
    }
}

void PresetBrowserFrameItem::prepare() {
    auto frame = PresetBrowserPresentation::frame(PresetBrowserPainting::pixelExtent(width()),
                                                   PresetBrowserPainting::pixelExtent(height()));
    m_columns = PresetBrowserPainting::columnValues(
            PresetBrowserPresentation::localColumns(frame.table.getWidth() - m_scrollbarWidth));
    m_frame = std::make_shared<const PresetBrowserPresentation::Frame>(std::move(frame));
    update();
    Q_EMIT layoutChanged();
}

void PresetBrowserFrameItem::paint(QPainter* painter) {
    const auto frame = m_frame;
    if (frame != nullptr) {
        PresetBrowserPainting::frame(*painter, boundingRect(), *frame);
    }
}

}
