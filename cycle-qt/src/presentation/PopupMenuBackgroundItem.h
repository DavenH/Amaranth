#pragma once

#include <QQuickPaintedItem>

namespace CycleQt {

class PopupMenuBackgroundItem : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(bool horizontal READ horizontal WRITE setHorizontal NOTIFY styleChanged)

public:
    explicit PopupMenuBackgroundItem(QQuickItem* parent = nullptr);
    bool horizontal() const { return m_horizontal; }
    void setHorizontal(bool horizontal);
    void paint(QPainter* painter) override;

Q_SIGNALS:
    void styleChanged();

private:
    bool m_horizontal { true };
};

}
