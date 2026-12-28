#include "PresetBrowserHeaderItem.h"
#include "PresetBrowserPainting.h"

namespace CycleQt {

PresetBrowserHeaderItem::PresetBrowserHeaderItem(QQuickItem* parent) :
        QQuickPaintedItem (parent) {
    PresetBrowserPainting::initialize(*this);
    setImplicitSize(PresetBrowserPresentation::preferredWidth - 8, PresetBrowserPresentation::headerHeight);
    prepare();
}

void PresetBrowserHeaderItem::setColumns(const QVariantList& columns) {
    if (m_columns == columns) {
        return;
    }
    m_columns = columns;
    prepare();
    Q_EMIT columnsChanged();
}

void PresetBrowserHeaderItem::setSortColumn(int column) {
    if (m_sortColumn == column) {
        return;
    }
    m_sortColumn = column;
    prepare();
    Q_EMIT sortColumnChanged();
}

void PresetBrowserHeaderItem::setAscending(bool ascending) {
    if (m_ascending == ascending) {
        return;
    }
    m_ascending = ascending;
    prepare();
    Q_EMIT ascendingChanged();
}

void PresetBrowserHeaderItem::setHoveredColumn(int column) {
    if (m_hoveredColumn == column) {
        return;
    }
    m_hoveredColumn = column;
    prepare();
    Q_EMIT hoveredColumnChanged();
}

void PresetBrowserHeaderItem::setPressedColumn(int column) {
    if (m_pressedColumn == column) {
        return;
    }
    m_pressedColumn = column;
    prepare();
    Q_EMIT pressedColumnChanged();
}

void PresetBrowserHeaderItem::geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) {
    QQuickPaintedItem::geometryChange(newGeometry, oldGeometry);
    if (newGeometry.size() != oldGeometry.size()) {
        prepare();
    }
}

void PresetBrowserHeaderItem::prepare() {
    const auto columns = PresetBrowserPainting::columns(m_columns, PresetBrowserPainting::pixelExtent(width()));
    m_header = std::make_shared<const PresetBrowserPresentation::Header>(PresetBrowserPresentation::header(
            columns, PresetBrowserPainting::pixelExtent(height()), m_sortColumn, m_ascending, m_hoveredColumn, m_pressedColumn));
    update();
}

void PresetBrowserHeaderItem::paint(QPainter* painter) {
    const auto header = m_header;
    if (header != nullptr) {
        PresetBrowserPainting::header(*painter, boundingRect(), *header);
    }
}

}
