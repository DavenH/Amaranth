#pragma once

#include <memory>

#include <QQuickPaintedItem>
#include <QVariantList>

#include <UI/Presentation/PresetBrowserPresentation.h>

namespace CycleQt {

class PresetBrowserFrameItem : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(int scrollbarWidth READ scrollbarWidth WRITE setScrollbarWidth NOTIFY layoutChanged)
    Q_PROPERTY(QRectF navigationBounds READ navigationBounds NOTIFY layoutChanged)
    Q_PROPERTY(QRectF searchBounds READ searchBounds NOTIFY layoutChanged)
    Q_PROPERTY(QRectF tagsBounds READ tagsBounds NOTIFY layoutChanged)
    Q_PROPERTY(QRectF tableBounds READ tableBounds NOTIFY layoutChanged)
    Q_PROPERTY(QVariantList columns READ columns NOTIFY layoutChanged)
    Q_PROPERTY(int rowHeight READ rowHeight CONSTANT)
    Q_PROPERTY(int headerHeight READ headerHeight CONSTANT)

public:
    explicit PresetBrowserFrameItem(QQuickItem* parent = nullptr);

    int scrollbarWidth() const { return m_scrollbarWidth; }
    int rowHeight() const { return PresetBrowserPresentation::rowHeight; }
    int headerHeight() const { return PresetBrowserPresentation::headerHeight; }
    QRectF navigationBounds() const;
    QRectF searchBounds() const;
    QRectF tagsBounds() const;
    QRectF tableBounds() const;
    QVariantList columns() const { return m_columns; }

    void setScrollbarWidth(int width);
    void paint(QPainter* painter) override;

Q_SIGNALS:
    void layoutChanged();

protected:
    void geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) override;

private:
    void prepare();

    int m_scrollbarWidth {};
    QVariantList m_columns;
    std::shared_ptr<const PresetBrowserPresentation::Frame> m_frame;
};

}
