#pragma once

#include <memory>

#include <QQuickPaintedItem>
#include <QVariantList>

#include <UI/Presentation/PresetBrowserPresentation.h>

namespace CycleQt {

class PresetBrowserHeaderItem : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(QVariantList columns READ columns WRITE setColumns NOTIFY columnsChanged)
    Q_PROPERTY(int sortColumn READ sortColumn WRITE setSortColumn NOTIFY sortColumnChanged)
    Q_PROPERTY(bool ascending READ ascending WRITE setAscending NOTIFY ascendingChanged)
    Q_PROPERTY(int hoveredColumn READ hoveredColumn WRITE setHoveredColumn NOTIFY hoveredColumnChanged)
    Q_PROPERTY(int pressedColumn READ pressedColumn WRITE setPressedColumn NOTIFY pressedColumnChanged)

public:
    explicit PresetBrowserHeaderItem(QQuickItem* parent = nullptr);

    QVariantList columns() const { return m_columns; }
    int sortColumn() const { return m_sortColumn; }
    bool ascending() const { return m_ascending; }
    int hoveredColumn() const { return m_hoveredColumn; }
    int pressedColumn() const { return m_pressedColumn; }

    void setColumns(const QVariantList& columns);
    void setSortColumn(int column);
    void setAscending(bool ascending);
    void setHoveredColumn(int column);
    void setPressedColumn(int column);
    void paint(QPainter* painter) override;

Q_SIGNALS:
    void columnsChanged();
    void sortColumnChanged();
    void ascendingChanged();
    void hoveredColumnChanged();
    void pressedColumnChanged();

protected:
    void geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) override;

private:
    void prepare();

    bool m_ascending { true };
    int m_sortColumn {};
    int m_hoveredColumn {};
    int m_pressedColumn {};
    QVariantList m_columns;
    std::shared_ptr<const PresetBrowserPresentation::Header> m_header;
};

}
