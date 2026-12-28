#pragma once

#include <QImage>
#include <QQuickPaintedItem>
#include <QRectF>
#include <QStringList>
#include <QVariantList>

#include <UI/Presentation/WaveshaperPresentation.h>

namespace CycleQt {

class WaveshaperControlsItem : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(QStringList captions READ captions NOTIFY layoutChanged)
    Q_PROPERTY(QVariantList knobRects READ knobRects NOTIFY layoutChanged)
    Q_PROPERTY(QRectF enableRect READ enableRect NOTIFY layoutChanged)
    Q_PROPERTY(QRectF selectorRect READ selectorRect NOTIFY layoutChanged)
    Q_PROPERTY(QRectF oversampleRect READ oversampleRect NOTIFY layoutChanged)
    Q_PROPERTY(QString oversampleCaption READ oversampleCaption CONSTANT)
    Q_PROPERTY(QRectF oversampleLabelRect READ oversampleLabelRect NOTIFY layoutChanged)
    Q_PROPERTY(QStringList oversampleChoices READ oversampleChoices CONSTANT)

public:
    explicit WaveshaperControlsItem(QQuickItem* parent = nullptr);

    QStringList captions() const { return m_captions; }
    QStringList oversampleChoices() const { return m_oversampleChoices; }
    QVariantList knobRects() const;
    QRectF enableRect() const;
    QRectF selectorRect() const;
    QRectF oversampleRect() const;
    QString oversampleCaption() const;
    QRectF oversampleLabelRect() const;
    Q_INVOKABLE static int selectedIndex(int factor);
    Q_INVOKABLE int factorAt(int index) const;
    void paint(QPainter* painter) override;

Q_SIGNALS:
    void layoutChanged();

protected:
    void geometryChange(const QRectF& next, const QRectF& previous) override;

private:
    void refreshLayout();

    WaveshaperPresentation::Frame m_frame;
    QStringList m_captions;
    QStringList m_oversampleChoices;
    QImage m_background;
};

}
