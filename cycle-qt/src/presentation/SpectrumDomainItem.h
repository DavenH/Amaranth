#pragma once

#include <QImage>
#include <QQuickPaintedItem>
#include <QRectF>

#include <UI/Presentation/PanelControlsPresentation.h>

#include "NativeControlText.h"

namespace CycleQt {

// Original DOMAIN band only. The production 64px strip displays both icons;
// compact selector retraction awaits its shared interaction extraction.
class SpectrumDomainItem : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(bool legibleText READ legibleText WRITE setLegibleText NOTIFY legibleTextChanged)
    Q_PROPERTY(QRectF domainLabelRect READ domainLabelRect NOTIFY layoutChanged)
    Q_PROPERTY(QRectF domainCalloutRect READ domainCalloutRect NOTIFY layoutChanged)

public:
    explicit SpectrumDomainItem(QQuickItem* parent = nullptr);

    bool legibleText() const { return m_legibleText; }
    void setLegibleText(bool legible);

    QRectF domainLabelRect() const;
    QRectF domainCalloutRect() const;
    void paint(QPainter* painter) override;

Q_SIGNALS:
    void layoutChanged();
    void legibleTextChanged();

protected:
    void geometryChange(const QRectF& next, const QRectF& previous) override;

private:
    void refreshLayout();

    bool m_legibleText {};

    PanelControlsPresentation::Frame m_frame;
    QImage m_background;
    NativeControlText::FittedText m_caption;
};

}
