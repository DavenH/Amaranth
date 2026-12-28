#include <QPainter>
#include <QPainterPath>

#include <Util/Util.h>
#include <UI/Presentation/JustifiedTextPresentation.h>
#include <UI/Presentation/HSliderPresentation.h>
#include <UI/Presentation/OscillatorLayerParameterPresentation.h>

#include "OscillatorLayerControlsItem.h"
#include "NativeCaptionPolicy.h"
#include "NativeControlText.h"

namespace CycleQt {
namespace {

template<typename T>
QRectF nativeRect(const juce::Rectangle<T>& bounds) {
    return { qreal(bounds.getX()), qreal(bounds.getY()), qreal(bounds.getWidth()), qreal(bounds.getHeight()) };
}

void drawOutline(QPainter& painter, const PanelControlsPresentation::Outline& outline) {
    QPainterPath path;
    path.addRoundedRect(nativeRect(outline.bounds), outline.cornerRadius, outline.cornerRadius);
    painter.strokePath(path, QPen(QColor::fromRgba(outline.ink.getARGB()), outline.thickness));
}

int scratchLabelExtent() {
    const auto family = NativeControlText::layout(QStringLiteral("s.ch"), 7.4f).metrics.family;
    const juce::Font original(juce::FontOptions(juce::String(family.toStdString()), 7.4f, juce::Font::plain));
    return juce::jmax(7, juce::roundToInt(Util::getStringWidth(original, "s.ch")));
}

void drawLabel(QPainter& painter, const QString& value, const juce::Rectangle<int>& bounds,
               bool centred, bool legible, const juce::Rectangle<int>& paintBounds,
               NativeControlText::FittedText& fitted) {
    const auto available = nativeRect(paintBounds);
    const int baselineY = centred ? JustifiedTextPresentation::captionBaselineY(bounds) :
                                   JustifiedTextPresentation::leftBaseline(bounds).y;
    const auto caption = legible ? NativeCaptionPolicy::boundedCaptionLayout(value,
            JustifiedTextPresentation::captionHeight, NativeCaptionPolicy::sourceHeaderHeight,
            baselineY, available) : NativeCaptionPolicy::CaptionLayout {
                    NativeControlText::layout(value, JustifiedTextPresentation::captionHeight), false };
    const auto& text = caption.text;
    const auto position = centred ? JustifiedTextPresentation::baseline(bounds, qRound(text.metrics.advance), true) :
                                    JustifiedTextPresentation::leftBaseline(bounds);
    const QPointF baseline(position.x, position.y);
    if (legible) {
        NativeCaptionPolicy::drawCaption(painter, fitted, value, caption, baseline,
                                         JustifiedTextPresentation::captionHeight, available);
    } else {
        NativeControlText::draw(painter, text, baseline + QPointF(1, 1), QColor::fromRgbF(0.04f, 0.04f, 0.04f));
        NativeControlText::draw(painter, text, baseline, QColor::fromRgbF(0.65f, 0.65f, 0.65f));
    }
}

}

OscillatorLayerControlsItem::OscillatorLayerControlsItem(QQuickItem* parent) :
        QQuickPaintedItem    (parent)
    ,   m_scratchLabelExtent (scratchLabelExtent())
    ,   m_background         (QStringLiteral(":/cycle-native/resources/cycle-v1/blackground.png")) {
    setImplicitWidth(64);
    setAcceptedMouseButtons(Qt::NoButton);
    setClip(true);
    setOpaquePainting(true);
    Q_ASSERT_X(!m_background.isNull(), "OscillatorLayerControlsItem", "Original Cycle blackground is not registered");
}

void OscillatorLayerControlsItem::setSpectral(bool spectral) {
    if (m_spectral == spectral) {
        return;
    }
    m_spectral = spectral;
    setOpaquePainting(!spectral);
    refreshLayout();
    Q_EMIT spectralChanged();
}

void OscillatorLayerControlsItem::setLegibleText(bool legible) {
    if (m_legibleText == legible) {
        return;
    }
    m_legibleText = legible;
    update();
    Q_EMIT legibleTextChanged();
}

QRectF OscillatorLayerControlsItem::layerLabelRect() const {
    return nativeRect(m_frame.layerLabel);
}

QRectF OscillatorLayerControlsItem::enableRect() const {
    return m_frame.leftItems.empty() ? QRectF {} : nativeRect(m_frame.leftItems[1]);
}

QRectF OscillatorLayerControlsItem::additiveRect() const {
    return m_spectral && m_frame.leftItems.size() > 3
            ? nativeRect(m_frame.leftItems[3].withHeight(24)) : QRectF {};
}

QRectF OscillatorLayerControlsItem::filteringRect() const {
    return m_spectral && m_frame.leftItems.size() > 3
            ? nativeRect(m_frame.leftItems[3].withHeight(24).translated(0, 24)) : QRectF {};
}

QRectF OscillatorLayerControlsItem::scratchRect() const {
    const std::size_t index = m_spectral ? 5 : 7;
    return m_frame.leftItems.size() > index ? nativeRect(m_frame.leftItems[index]) : QRectF {};
}

QRectF OscillatorLayerControlsItem::scratchLabelRect() const {
    return m_frame.leftItems.empty() ? QRectF {} : nativeRect(m_frame.leftItems.back());
}

QVariantList OscillatorLayerControlsItem::sliderRects() const {
    QVariantList result;
    for (const auto& bounds : m_frame.sliders) {
        result.push_back(nativeRect(bounds));
    }
    return result;
}

QColor OscillatorLayerControlsItem::sliderColor() const {
    return QColor::fromRgba(HSliderPresentation::defaultColour().getARGB());
}

qreal OscillatorLayerControlsItem::sliderInterval() const {
    return OscillatorLayerParameterPresentation::interval;
}

QRectF OscillatorLayerControlsItem::selectorRect() const {
    const std::size_t index = m_spectral ? 4 : 2;
    return m_frame.rightItems.size() > index ? nativeRect(m_frame.rightItems[index]) : QRectF {};
}

QRectF OscillatorLayerControlsItem::addRemoveRect() const {
    return m_frame.rightItems.empty() ? QRectF {} : nativeRect(m_frame.rightItems.front());
}

QRectF OscillatorLayerControlsItem::addLayerRect() const {
    return m_frame.rightItems.empty() ? QRectF {}
            : nativeRect(PanelControlsPresentation::verticalButtonPair(m_frame.rightItems.front()).first);
}

QRectF OscillatorLayerControlsItem::removeLayerRect() const {
    return m_frame.rightItems.empty() ? QRectF {}
            : nativeRect(PanelControlsPresentation::verticalButtonPair(m_frame.rightItems.front()).second);
}

QRectF OscillatorLayerControlsItem::moverRect() const {
    return m_spectral && m_frame.rightItems.size() > 2 ? nativeRect(m_frame.rightItems[2]) : QRectF {};
}

QRectF OscillatorLayerControlsItem::moveUpRect() const {
    return m_spectral && m_frame.rightItems.size() > 2
            ? nativeRect(PanelControlsPresentation::verticalButtonPair(m_frame.rightItems[2]).first) : QRectF {};
}

QRectF OscillatorLayerControlsItem::moveDownRect() const {
    return m_spectral && m_frame.rightItems.size() > 2
            ? nativeRect(PanelControlsPresentation::verticalButtonPair(m_frame.rightItems[2]).second) : QRectF {};
}

QRectF OscillatorLayerControlsItem::meshSelectorRect() const {
    return nativeRect(m_frame.meshSelector);
}

void OscillatorLayerControlsItem::geometryChange(const QRectF& next, const QRectF& previous) {
    QQuickPaintedItem::geometryChange(next, previous);
    if (next.size() != previous.size()) {
        refreshLayout();
    }
}

void OscillatorLayerControlsItem::refreshLayout() {
    PanelControlsPresentation::Spec spec;
    spec.drawLabel = true;
    spec.haveDomains = m_spectral;
    spec.haveMeshSelector = true;
    spec.leftItems = { { 1 }, { 27 }, { 6 } };
    if (m_spectral) {
        spec.leftItems.push_back({ 51 });
        spec.leftItems.push_back({ 6 });
    } else {
        // Original deconvolve/model slots retain their space until those controls migrate.
        for (const int height : { 26, 8, 26, 8 }) {
            spec.leftItems.push_back({ height });
        }
    }
    spec.leftItems.push_back({ 26, 26 });
    spec.leftItems.push_back({ 2 });
    spec.leftItems.push_back({ m_scratchLabelExtent });
    spec.rightItems = m_spectral
            ? std::vector<PanelControlsPresentation::Slot> { { 36 }, { 8 }, { 36 }, { 6 }, { 36 }, { 2 } }
            : std::vector<PanelControlsPresentation::Slot> { { 36 }, { 8 }, { 36 }, { 2 } };
    spec.sliderCount = m_spectral ? 2 : 1;
    m_frame = width() > 0 && height() > 0
            ? PanelControlsPresentation::frame(int(width()), int(height()), spec) : PanelControlsPresentation::Frame {};
    update();
    Q_EMIT layoutChanged();
}

void OscillatorLayerControlsItem::paint(QPainter* painter) {
    if (m_frame.bounds.isEmpty()) {
        return;
    }
    painter->save();
    painter->setClipRect(boundingRect(), Qt::IntersectClip);
    painter->setOpacity(1);
    if (!m_spectral) {
        painter->fillRect(boundingRect(), Qt::black);
        painter->setRenderHint(QPainter::SmoothPixmapTransform);
        painter->drawImage(boundingRect(), m_background);
    }
    painter->setRenderHint(QPainter::Antialiasing);
    drawOutline(*painter, PanelControlsPresentation::outline(m_frame.leftItems[1], true));
    if (m_spectral) {
        drawOutline(*painter, PanelControlsPresentation::outline(m_frame.leftItems[3], true));
        drawOutline(*painter, PanelControlsPresentation::outline(m_frame.rightItems[2]));
    }
    const std::size_t selectorIndex = m_spectral ? 4 : 2;
    drawOutline(*painter, PanelControlsPresentation::outline(m_frame.rightItems.front()));
    drawOutline(*painter, PanelControlsPresentation::outline(m_frame.rightItems[selectorIndex]));

    painter->setRenderHint(QPainter::TextAntialiasing);
    drawLabel(*painter, QStringLiteral("layer"), m_frame.layerLabel, true, m_legibleText,
              m_frame.layerCaptionBounds.getIntersection(m_frame.bounds), m_captions[0]);
    const auto scratchArea = m_frame.leftItems.back().getUnion(m_frame.leftItems[m_frame.leftItems.size() - 2]);
    drawLabel(*painter, QStringLiteral("s.ch"), m_frame.leftItems.back(), false, m_legibleText,
              scratchArea.getIntersection(m_frame.bounds), m_captions[1]);
    painter->restore();
}

}
