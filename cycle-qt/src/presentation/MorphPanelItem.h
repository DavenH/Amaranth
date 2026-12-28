#pragma once

#include <array>

#include <QImage>
#include <QQuickPaintedItem>
#include <QRectF>
#include <QVariantList>

#include <UI/Presentation/MorphPanelPresentation.h>

#include "NativeControlText.h"

namespace CycleQt {

// Static original panel chrome and child rectangles, independent of model updates.
class MorphPanelItem : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(QVariantList sliderRects READ sliderRects NOTIFY layoutChanged)
    Q_PROPERTY(QVariantList calloutRects READ calloutRects NOTIFY layoutChanged)
    Q_PROPERTY(QRectF cubeRect READ cubeRect NOTIFY layoutChanged)
    Q_PROPERTY(qreal compactTextHeight READ compactTextHeight CONSTANT)

public:
    explicit MorphPanelItem(QQuickItem* parent = nullptr);
    QVariantList sliderRects() const;
    QVariantList calloutRects() const;
    QRectF cubeRect() const;
    qreal compactTextHeight() const { return NativeControlText::compactCaptionHeight; }
    void paint(QPainter* painter) override;

Q_SIGNALS:
    void layoutChanged();

protected:
    void geometryChange(const QRectF& next, const QRectF& previous) override;

private:
    MorphPanelPresentation::Layout m_layout;
    QImage m_background;
    std::array<NativeControlText::FittedText, 4> m_textCache;
};

}
