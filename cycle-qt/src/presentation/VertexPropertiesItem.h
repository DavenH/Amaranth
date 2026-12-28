#pragma once

#include <array>

#include <QColor>
#include <QPainterPath>
#include <QQuickPaintedItem>
#include <QRectF>
#include <QString>
#include <QVariantList>

#include <UI/Presentation/VertexPropertiesPresentation.h>

#include "NativeControlText.h"

namespace CycleQt {

// The original scalar column; the shared layout retains the guide/gain reserve.
class VertexPropertiesItem : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(QVariantList sliderRects READ sliderRects NOTIFY layoutChanged)
    Q_PROPERTY(QVariantList guideRects READ guideRects NOTIFY layoutChanged)
    Q_PROPERTY(QVariantList gainRects READ gainRects NOTIFY layoutChanged)
    Q_PROPERTY(QVariantList displayOrder READ displayOrder CONSTANT)
    Q_PROPERTY(QColor sliderColor READ sliderColor CONSTANT)
    Q_PROPERTY(qreal compactTextHeight READ compactTextHeight CONSTANT)
    Q_PROPERTY(QString componentCaption READ componentCaption WRITE setComponentCaption NOTIFY componentCaptionChanged)

public:
    explicit VertexPropertiesItem(QQuickItem* parent = nullptr);

    QVariantList sliderRects() const;
    QVariantList guideRects() const;
    QVariantList gainRects() const;
    QVariantList displayOrder() const;
    QColor sliderColor() const;
    qreal compactTextHeight() const { return NativeControlText::compactCaptionHeight; }
    QString componentCaption() const { return m_componentCaption; }
    void setComponentCaption(const QString& caption);
    void paint(QPainter* painter) override;

Q_SIGNALS:
    void layoutChanged();
    void componentCaptionChanged();

protected:
    void geometryChange(const QRectF& next, const QRectF& previous) override;

private:
    void refreshLayout();
    void refreshLabels();

    QString m_componentCaption { QStringLiteral("component curve") };
    VertexPropertiesPresentation::Layout m_layout;
    VertexPropertiesPresentation::Labels m_labels;
    std::array<QRectF, 5> m_labelBounds;
    std::array<NativeControlText::FittedText, 5> m_textCache;
    QPainterPath m_componentOutline;
};

}
