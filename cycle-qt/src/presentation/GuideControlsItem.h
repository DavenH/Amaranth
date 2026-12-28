#pragma once

#include <QImage>
#include <QQuickPaintedItem>
#include <QVariantList>

#include <UI/Presentation/GuideCurvePresentation.h>

namespace CycleQt {

class GuideControlsItem : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(QRectF selectorRect READ selectorRect NOTIFY layoutChanged)
    Q_PROPERTY(QVariantList sliderRects READ sliderRects NOTIFY layoutChanged)
    Q_PROPERTY(QVariantList sliderStyles READ sliderStyles CONSTANT)
    Q_PROPERTY(QRectF membershipRect READ membershipRect NOTIFY layoutChanged)
    Q_PROPERTY(QRectF addLayerRect READ addLayerRect NOTIFY layoutChanged)
    Q_PROPERTY(QRectF removeLayerRect READ removeLayerRect NOTIFY layoutChanged)
    Q_PROPERTY(QVariantList membershipStyles READ membershipStyles CONSTANT)
    Q_PROPERTY(QRectF meshSelectorRect READ meshSelectorRect NOTIFY layoutChanged)

public:
    explicit GuideControlsItem(QQuickItem* parent = nullptr);

    QRectF selectorRect() const;
    QVariantList sliderRects() const;
    QVariantList sliderStyles() const;
    QRectF membershipRect() const;
    QRectF addLayerRect() const;
    QRectF removeLayerRect() const;
    QVariantList membershipStyles() const;
    QRectF meshSelectorRect() const;
    void paint(QPainter* painter) override;

Q_SIGNALS:
    void layoutChanged();

protected:
    void geometryChange(const QRectF& next, const QRectF& previous) override;

private:
    void refreshLayout();

    GuideCurvePresentation::Controls m_frame;
    QImage m_background;
};

}
