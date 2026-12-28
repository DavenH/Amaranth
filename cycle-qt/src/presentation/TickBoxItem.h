#pragma once

#include <QQuickPaintedItem>
#include <QRectF>

namespace CycleQt {

// Paint only. Qt CheckBox retains focus/input/state; callers supply original bounds.
class TickBoxItem : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(QRectF tickBounds READ tickBounds WRITE setTickBounds NOTIFY styleChanged)
    Q_PROPERTY(bool ticked READ ticked WRITE setTicked NOTIFY styleChanged)

public:
    explicit TickBoxItem(QQuickItem* parent = nullptr);

    QRectF tickBounds() const { return m_tickBounds; }
    bool ticked() const { return m_ticked; }
    void setTickBounds(const QRectF& bounds);
    void setTicked(bool ticked);
    void paint(QPainter* painter) override;

Q_SIGNALS:
    void styleChanged();

private:
    QRectF m_tickBounds;
    bool m_ticked {};
};

}
