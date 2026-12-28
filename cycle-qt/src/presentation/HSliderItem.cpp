#include <cmath>
#include <limits>

#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QTransform>
#include <QtMath>

#include <UI/Presentation/HSliderInput.h>
#include <UI/Presentation/HSliderPresentation.h>

#include "HSliderItem.h"

namespace CycleQt {
namespace {

QColor nativeColour(juce::Colour colour) {
    return { colour.getRed(), colour.getGreen(), colour.getBlue(), colour.getAlpha() };
}

template<typename T>
QRectF nativeRect(const juce::Rectangle<T>& rect) {
    return { qreal(rect.getX()), qreal(rect.getY()), qreal(rect.getWidth()), qreal(rect.getHeight()) };
}

bool hasPaintableBounds(const HSliderItem& item) {
    const qreal width = item.width();
    const qreal height = item.height();
    constexpr int largest = std::numeric_limits<int>::max();
    return std::isfinite(width) && std::isfinite(height)
            && width >= 1 && height >= 1 && width < largest && height < largest;
}

HSliderPresentation::Input presentationInput(const HSliderItem& item) {
    HSliderPresentation::Input input;
    input.width = int(item.width());
    input.height = int(item.height());
    input.horizontal = item.orientation() == Qt::Horizontal;
    input.value = item.value();
    input.maximum = item.maximum();
    const auto colour = item.color();
    input.colour = juce::Colour::fromRGBA(colour.red(), colour.green(), colour.blue(), colour.alpha());
    input.enabled = item.isEnabled();
    input.feedbackVisible = item.feedbackVisible();
    input.feedbackValue = item.feedbackValue();

    return input;
}

void drawFill(QPainter& painter, const HSliderPresentation::Fill& fill) {
    QLinearGradient gradient(fill.gradientStart.x, fill.gradientStart.y, fill.gradientEnd.x, fill.gradientEnd.y);
    for (const auto& stop : fill.stops) {
        gradient.setColorAt(stop.position, nativeColour(stop.colour));
    }
    painter.save();
    painter.setOpacity(fill.opacity);
    painter.fillRect(nativeRect(fill.bounds), gradient);
    painter.restore();
}

void drawBorder(QPainter& painter, const HSliderPresentation::Border& border) {
    painter.save();
    painter.translate(border.translation.x, border.translation.y);
    QPainterPath path;
    path.addRect(nativeRect(border.bounds));
    painter.strokePath(path, QPen(nativeColour(border.ink), border.thickness,
                                 Qt::SolidLine, Qt::FlatCap, Qt::MiterJoin));
    painter.restore();
}

}

HSliderItem::HSliderItem(QQuickItem* parent) :
        QQuickPaintedItem (parent)
    ,   m_color           (nativeColour(HSliderPresentation::defaultColour()))
    ,   m_blackground     (QStringLiteral(":/cycle-native/resources/cycle-v1/blackground.png")) {
    setAcceptedMouseButtons(Qt::NoButton);
    setClip(true);
    connect(this, &QQuickItem::enabledChanged, this, [this]() { update(); });
    connect(this, &QQuickItem::widthChanged, this, &HSliderItem::inputInsetChanged);
    connect(this, &QQuickItem::heightChanged, this, &HSliderItem::inputInsetChanged);
    Q_ASSERT_X(!m_blackground.isNull(), "HSliderItem", "Original Cycle blackground resource is not registered");
}

HSliderItem::LabelMetrics HSliderItem::labelMetrics() const {
    return NativeControlText::layout(m_label, labelFontHeight()).metrics;
}

qreal HSliderItem::labelFontHeight() const {
    return m_labelFontHeight > 0
            ? m_labelFontHeight : HSliderPresentation::labelMetricHeight;
}

qreal HSliderItem::inputInset() const {
    return HSliderPresentation::inputInset(int(width()), int(height()));
}

double HSliderItem::wheelValue(double value, double minimum, double maximum, double interval,
                               double deltaX, double deltaY, bool reversed) const {
    // Qt angle units are 120 per notch; the original Linux JUCE input is 50/256.
    constexpr double legacyUnitsPerAngle = 50.0 / (256.0 * 120.0);
    const juce::NormalisableRange<double> range(minimum, maximum, interval);
    return HSliderInput::wheelValue(value, range, float(deltaX * legacyUnitsPerAngle),
            float(deltaY * legacyUnitsPerAngle), reversed);
}

void HSliderItem::setValue(double value) {
    if (!std::isfinite(value) || m_value == value) {
        return;
    }
    m_value = value;
    update();
    Q_EMIT valueChanged();
}

void HSliderItem::setMaximum(double maximum) {
    if (!std::isfinite(maximum) || maximum == 0 || m_maximum == maximum) {
        return;
    }
    m_maximum = maximum;
    update();
    Q_EMIT maximumChanged();
}

void HSliderItem::setOrientation(Qt::Orientation orientation) {
    if ((orientation != Qt::Horizontal && orientation != Qt::Vertical) || m_orientation == orientation) {
        return;
    }
    m_orientation = orientation;
    update();
    Q_EMIT orientationChanged();
    Q_EMIT labelFontHeightChanged();
}

void HSliderItem::setLabel(const QString& label) {
    if (m_label == label) {
        return;
    }
    m_label = label;
    update();
    Q_EMIT labelChanged();
}

void HSliderItem::setLabelFontHeight(qreal height) {
    if (!std::isfinite(height) || height < 0 || m_labelFontHeight == height) {
        return;
    }
    m_labelFontHeight = height;
    update();
    Q_EMIT labelFontHeightChanged();
}

void HSliderItem::setColor(const QColor& color) {
    if (!color.isValid() || m_color == color) {
        return;
    }
    m_color = color;
    update();
    Q_EMIT colorChanged();
}

void HSliderItem::setFeedbackVisible(bool visible) {
    if (m_feedbackVisible == visible) {
        return;
    }
    m_feedbackVisible = visible;
    update();
    Q_EMIT feedbackVisibleChanged();
}

void HSliderItem::setFeedbackValue(float value) {
    if (!std::isfinite(value) || m_feedbackValue == value) {
        return;
    }
    m_feedbackValue = value;
    update();
    Q_EMIT feedbackValueChanged();
}

void HSliderItem::paint(QPainter* painter) {
    paintFirst(painter);
    paintSecond(painter);
}

void HSliderItem::paintFirst(QPainter* painter) {
    if (!hasPaintableBounds(*this)) {
        return;
    }
    const auto pass = HSliderPresentation::firstPass(presentationInput(*this));
    if (!pass.visible) {
        return;
    }

    painter->save();
    painter->setClipRect(nativeRect(pass.bounds), Qt::IntersectClip);
    painter->setRenderHint(QPainter::SmoothPixmapTransform);
    painter->drawImage(nativeRect(pass.bounds), m_blackground);
    const auto ink = nativeColour(pass.scanlines.ink);
    for (int i = 0; i < pass.scanlines.count; ++i) {
        const qreal offset = i * pass.scanlines.spacing;
        const QRectF strip = pass.scanlines.horizontal ? QRectF(0, offset, pass.scanlines.length, 1) :
                                                        QRectF(offset, 0, 1, pass.scanlines.length);
        painter->fillRect(strip, ink);
    }
    painter->restore();
}

void HSliderItem::paintSecond(QPainter* painter) {
    if (!hasPaintableBounds(*this)) {
        return;
    }
    auto input = presentationInput(*this);
    if (!HSliderPresentation::hasDefinedPosition(input)) {
        return;
    }
    const bool fittedLabel = m_labelFontHeight > 0 && !input.horizontal;
    const auto label = m_label.isEmpty() ? NativeControlText::Layout()
            : NativeControlText::layout(m_label, labelFontHeight());
    input.labelWidth = int(label.metrics.advance);
    const auto pass = HSliderPresentation::secondPass(input);
    painter->save();
    painter->setClipRect(QRectF(0, 0, input.width, input.height), Qt::IntersectClip);
    painter->setOpacity(1.0);
    painter->setRenderHint(QPainter::Antialiasing);
    painter->setRenderHint(QPainter::TextAntialiasing);
    drawFill(*painter, pass.fill);
    if (!m_label.isEmpty() && fittedLabel) {
        QTransform textTransform;
        textTransform.translate(pass.text.baseline.x, pass.text.baseline.y);
        textTransform.rotate(qRadiansToDegrees(pass.text.rotationRadians));
        const auto available = textTransform.inverted().mapRect(QRectF(2, 2, input.width - 4, input.height - 4));
        const QRectF line(0, -label.metrics.ascent, qMax(qreal(0), available.right()), label.metrics.height);
        painter->save();
        painter->setWorldTransform(textTransform, true);
        m_labelCache.drawAligned(*painter, m_label, line, labelFontHeight(), nativeColour(pass.text.ink),
                Qt::AlignLeft, NativeControlText::Face::Small, 1);
        painter->restore();
    } else if (!m_label.isEmpty()) {
        NativeControlText::draw(*painter, label, QPointF(pass.text.baseline.x, pass.text.baseline.y),
                                nativeColour(pass.text.ink), pass.text.rotationRadians);
    }
    drawBorder(*painter, pass.border);
    if (pass.feedback.visible && !pass.feedback.bounds.isEmpty()) {
        painter->fillRect(nativeRect(pass.feedback.bounds), nativeColour(pass.feedback.ink));
    }
    painter->restore();
}

}
