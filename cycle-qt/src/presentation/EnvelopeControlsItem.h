#pragma once

#include <QImage>
#include <QQuickPaintedItem>
#include <QRectF>
#include <QStringList>
#include <QVariantList>

#include <UI/Presentation/EnvelopeControlsPresentation.h>

namespace CycleQt {

// Original expanded control-strip backdrop/geometry. SelectorItem owns the
// separate numeric readout and original selector input/presentation.
class EnvelopeControlsItem : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(bool layerSelectorVisible READ layerSelectorVisible WRITE setLayerSelectorVisible NOTIFY layerSelectorVisibleChanged)
    Q_PROPERTY(QRectF enableRect READ enableRect NOTIFY layoutChanged)
    Q_PROPERTY(QRectF meshChooserRect READ meshChooserRect NOTIFY layoutChanged)
    Q_PROPERTY(QRectF groupSelectorRect READ groupSelectorRect NOTIFY layoutChanged)
    Q_PROPERTY(QVariantList groupRects READ groupRects NOTIFY layoutChanged)
    Q_PROPERTY(QVariantList loopRects READ loopRects NOTIFY layoutChanged)
    Q_PROPERTY(QRectF addLayerRect READ addLayerRect NOTIFY layoutChanged)
    Q_PROPERTY(QRectF removeLayerRect READ removeLayerRect NOTIFY layoutChanged)
    Q_PROPERTY(QRectF layerSelectorRect READ layerSelectorRect NOTIFY layoutChanged)
    Q_PROPERTY(QRectF layerNextRect READ layerNextRect NOTIFY layoutChanged)
    Q_PROPERTY(QRectF layerPreviousRect READ layerPreviousRect NOTIFY layoutChanged)
    Q_PROPERTY(QRectF configurationRect READ configurationRect NOTIFY layoutChanged)
    Q_PROPERTY(QRectF configurationPulloutRect READ configurationPulloutRect NOTIFY layoutChanged)
    Q_PROPERTY(QRect configurationPulloutSource READ configurationPulloutSource CONSTANT)
    Q_PROPERTY(QVariantList actionCells READ actionCells CONSTANT)
    Q_PROPERTY(QStringList actionHints READ actionHints CONSTANT)

public:
    explicit EnvelopeControlsItem(QQuickItem* parent = nullptr);

    bool layerSelectorVisible() const { return m_layerSelectorVisible; }
    void setLayerSelectorVisible(bool visible);

    QRectF enableRect() const;
    QRectF meshChooserRect() const;
    QRectF groupSelectorRect() const;
    QVariantList groupRects() const;
    QVariantList loopRects() const;
    QRectF addLayerRect() const;
    QRectF removeLayerRect() const;
    QRectF layerSelectorRect() const;
    QRectF layerNextRect() const;
    QRectF layerPreviousRect() const;
    QRectF configurationRect() const;
    QRectF configurationPulloutRect() const;
    static QRect configurationPulloutSource();
    // Stable roles: Enable, Add, Remove, Configuration, Loop, Sustain.
    QVariantList actionCells() const { return m_actionCells; }
    QStringList actionHints() const { return m_actionHints; }
    void paint(QPainter* painter) override;

Q_SIGNALS:
    void layerSelectorVisibleChanged();
    void layoutChanged();

protected:
    void geometryChange(const QRectF& next, const QRectF& previous) override;

private:
    void refreshLayout();

    bool m_layerSelectorVisible {};
    EnvelopeControlsPresentation::Frame m_frame;
    QVariantList m_actionCells;
    QStringList m_actionHints;
    QImage m_background;
};

}
