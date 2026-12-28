#pragma once

#include <QColor>
#include <QImage>
#include <QQuickPaintedItem>
#include <QRectF>
#include <QStringList>
#include <QVariantList>

#include <UI/Presentation/IrModellerPresentation.h>

namespace CycleQt {

// Literal presentation translation only; parameter/resource ownership stays with the model.
class IrModellerControlsItem : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(QRectF enableRect READ enableRect NOTIFY layoutChanged)
    Q_PROPERTY(QRectF meshChooserRect READ meshChooserRect NOTIFY layoutChanged)
    Q_PROPERTY(QVariantList zoomRects READ zoomRects NOTIFY layoutChanged)
    Q_PROPERTY(QVariantList waveRects READ waveRects NOTIFY layoutChanged)
    Q_PROPERTY(QVariantList sliderRects READ sliderRects NOTIFY layoutChanged)
    Q_PROPERTY(QStringList parameterLabels READ parameterLabels CONSTANT)
    Q_PROPERTY(QStringList captions READ captions CONSTANT)
    Q_PROPERTY(QVariantList actionCells READ actionCells CONSTANT)
    Q_PROPERTY(QStringList actionHints READ actionHints CONSTANT)
    Q_PROPERTY(QColor sliderColor READ sliderColor CONSTANT)

public:
    explicit IrModellerControlsItem(QQuickItem* parent = nullptr);

    QRectF enableRect() const;
    QRectF meshChooserRect() const;
    QVariantList zoomRects() const;
    // Includes the reserved third slot, without exposing an unimplemented action.
    QVariantList waveRects() const;
    QVariantList sliderRects() const;
    QStringList parameterLabels() const { return m_parameterLabels; }
    QStringList captions() const { return m_captions; }
    // Stable roles: 0 Enable, 1 Attack, 2 Full, 3 Load, 4 Unload.
    QVariantList actionCells() const { return m_actionCells; }
    QStringList actionHints() const { return m_actionHints; }
    static QColor sliderColor();
    void paint(QPainter* painter) override;

Q_SIGNALS:
    void layoutChanged();

protected:
    void geometryChange(const QRectF& next, const QRectF& previous) override;

private:
    void refreshLayout();

    IrModellerPresentation::IRFrame m_frame;
    QStringList m_parameterLabels;
    QStringList m_captions;
    QVariantList m_actionCells;
    QStringList m_actionHints;
    QImage m_background;
};

}
