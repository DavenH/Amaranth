#pragma once

#include "HSliderItem.h"

namespace CycleQt {

class MorphSliderItem : public HSliderItem {
    Q_OBJECT
    Q_PROPERTY(double depth READ depth WRITE setDepth NOTIFY depthChanged)

public:
    explicit MorphSliderItem(QQuickItem* parent = nullptr);

    double depth() const { return m_depth; }
    void setDepth(double depth);
    Q_INVOKABLE double depthFromPointer(float x) const;

    void paint(QPainter* painter) override;

Q_SIGNALS:
    void depthChanged();

private:
    void paintDepth(QPainter* painter);

    double m_depth {};
    QImage m_eye;
};

}
