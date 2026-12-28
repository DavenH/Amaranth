#pragma once

#include <array>

#include <QColor>
#include <QImage>
#include <QQuickPaintedItem>
#include <QRectF>
#include <QVariantList>

#include <UI/Presentation/PanelControlsPresentation.h>

#include "NativeControlText.h"

namespace CycleQt {

// Shared original PanelControls geometry for the implemented source-layer controls.
// Spectral composition keeps DOMAIN/backdrop ownership in SpectrumDomainControls.
class OscillatorLayerControlsItem : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(bool legibleText READ legibleText WRITE setLegibleText NOTIFY legibleTextChanged)
    Q_PROPERTY(bool spectral READ spectral WRITE setSpectral NOTIFY spectralChanged)
    Q_PROPERTY(QRectF layerLabelRect READ layerLabelRect NOTIFY layoutChanged)
    Q_PROPERTY(QRectF enableRect READ enableRect NOTIFY layoutChanged)
    Q_PROPERTY(QRectF additiveRect READ additiveRect NOTIFY layoutChanged)
    Q_PROPERTY(QRectF filteringRect READ filteringRect NOTIFY layoutChanged)
    Q_PROPERTY(QRectF scratchRect READ scratchRect NOTIFY layoutChanged)
    Q_PROPERTY(QRectF scratchLabelRect READ scratchLabelRect NOTIFY layoutChanged)
    Q_PROPERTY(QVariantList sliderRects READ sliderRects NOTIFY layoutChanged)
    Q_PROPERTY(QColor sliderColor READ sliderColor CONSTANT)
    Q_PROPERTY(qreal sliderInterval READ sliderInterval CONSTANT)
    Q_PROPERTY(QRectF selectorRect READ selectorRect NOTIFY layoutChanged)
    Q_PROPERTY(QRectF addRemoveRect READ addRemoveRect NOTIFY layoutChanged)
    Q_PROPERTY(QRectF addLayerRect READ addLayerRect NOTIFY layoutChanged)
    Q_PROPERTY(QRectF removeLayerRect READ removeLayerRect NOTIFY layoutChanged)
    Q_PROPERTY(QRectF moverRect READ moverRect NOTIFY layoutChanged)
    Q_PROPERTY(QRectF moveUpRect READ moveUpRect NOTIFY layoutChanged)
    Q_PROPERTY(QRectF moveDownRect READ moveDownRect NOTIFY layoutChanged)
    Q_PROPERTY(QRectF meshSelectorRect READ meshSelectorRect NOTIFY layoutChanged)

public:
    explicit OscillatorLayerControlsItem(QQuickItem* parent = nullptr);

    bool legibleText() const { return m_legibleText; }
    void setLegibleText(bool legible);

    bool spectral() const { return m_spectral; }
    void setSpectral(bool spectral);
    QRectF layerLabelRect() const;
    QRectF enableRect() const;
    QRectF additiveRect() const;
    QRectF filteringRect() const;
    QRectF scratchRect() const;
    QRectF scratchLabelRect() const;
    QVariantList sliderRects() const;
    QColor sliderColor() const;
    qreal sliderInterval() const;
    QRectF selectorRect() const;
    QRectF addRemoveRect() const;
    QRectF addLayerRect() const;
    QRectF removeLayerRect() const;
    QRectF moverRect() const;
    QRectF moveUpRect() const;
    QRectF moveDownRect() const;
    QRectF meshSelectorRect() const;
    void paint(QPainter* painter) override;

Q_SIGNALS:
    void spectralChanged();
    void layoutChanged();
    void legibleTextChanged();

protected:
    void geometryChange(const QRectF& next, const QRectF& previous) override;

private:
    void refreshLayout();

    bool m_legibleText {};

    bool m_spectral {};
    int m_scratchLabelExtent {};
    PanelControlsPresentation::Frame m_frame;
    QImage m_background;
    std::array<NativeControlText::FittedText, 2> m_captions;
};

}
