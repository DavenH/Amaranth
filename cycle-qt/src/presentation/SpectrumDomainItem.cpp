#include <QPainter>

#include <UI/Presentation/JustifiedTextPresentation.h>

#include "SpectrumDomainItem.h"
#include "NativeCaptionPolicy.h"
#include "NativeControlText.h"

namespace CycleQt {
namespace {

QRectF nativeRect(const juce::Rectangle<int>& bounds) {
    return { qreal(bounds.getX()), qreal(bounds.getY()), qreal(bounds.getWidth()), qreal(bounds.getHeight()) };
}

}

SpectrumDomainItem::SpectrumDomainItem(QQuickItem* parent) :
        QQuickPaintedItem (parent)
    ,   m_background      (QStringLiteral(":/cycle-native/resources/cycle-v1/blackground.png")) {
    setImplicitWidth(64);
    setAcceptedMouseButtons(Qt::NoButton);
    setClip(true);
    setOpaquePainting(true);
    Q_ASSERT_X(!m_background.isNull(), "SpectrumDomainItem", "Original Cycle blackground is not registered");
}

void SpectrumDomainItem::setLegibleText(bool legible) {
    if (m_legibleText == legible) {
        return;
    }
    m_legibleText = legible;
    update();
    Q_EMIT legibleTextChanged();
}

QRectF SpectrumDomainItem::domainLabelRect() const {
    return nativeRect(m_frame.domainLabel);
}

QRectF SpectrumDomainItem::domainCalloutRect() const {
    return nativeRect(m_frame.domainCallout);
}

void SpectrumDomainItem::geometryChange(const QRectF& next, const QRectF& previous) {
    QQuickPaintedItem::geometryChange(next, previous);
    if (next.size() != previous.size()) {
        refreshLayout();
    }
}

void SpectrumDomainItem::refreshLayout() {
    PanelControlsPresentation::Spec spec;
    spec.haveDomains = true;
    m_frame = width() > 0 && height() > 0
            ? PanelControlsPresentation::frame(int(width()), int(height()), spec) : PanelControlsPresentation::Frame {};
    update();
    Q_EMIT layoutChanged();
}

void SpectrumDomainItem::paint(QPainter* painter) {
    if (m_frame.bounds.isEmpty()) {
        return;
    }
    painter->save();
    painter->setClipRect(boundingRect(), Qt::IntersectClip);
    painter->setOpacity(1);
    painter->fillRect(boundingRect(), Qt::black);
    painter->setRenderHint(QPainter::SmoothPixmapTransform);
    painter->drawImage(boundingRect(), m_background);

    const auto source = QStringLiteral("domain");
    const auto& label = m_frame.domainLabel;
    const auto available = nativeRect(m_frame.domainCaptionBounds.getIntersection(m_frame.bounds));
    const auto caption = m_legibleText ? NativeCaptionPolicy::boundedCaptionLayout(source,
            JustifiedTextPresentation::captionHeight, NativeCaptionPolicy::sourceHeaderHeight,
            JustifiedTextPresentation::captionBaselineY(label), available) :
            NativeCaptionPolicy::CaptionLayout {
                    NativeControlText::layout(source, JustifiedTextPresentation::captionHeight), false };
    const auto& text = caption.text;
    const auto position = JustifiedTextPresentation::baseline(label, qRound(text.metrics.advance), true);
    const QPointF baseline(position.x, position.y);
    painter->setRenderHint(QPainter::TextAntialiasing);
    if (m_legibleText) {
        NativeCaptionPolicy::drawCaption(*painter, m_caption, source, caption, baseline,
                                         JustifiedTextPresentation::captionHeight, available);
    } else {
        NativeControlText::draw(*painter, text, baseline + QPointF(1, 1), QColor::fromRgbF(0.04f, 0.04f, 0.04f));
        NativeControlText::draw(*painter, text, baseline, QColor::fromRgbF(0.65f, 0.65f, 0.65f));
    }
    painter->restore();
}

}
