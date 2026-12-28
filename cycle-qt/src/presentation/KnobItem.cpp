#include <cmath>
#include <limits>

#include <QImage>
#include <QPainter>
#include <QPainterPath>
#include <QRadialGradient>

#include <UI/Presentation/KnobPresentation.h>
#include <UI/Presentation/HSliderInput.h>

#include "KnobItem.h"

namespace CycleQt {
namespace {

QColor nativeColour(juce::Colour colour) {
    return { colour.getRed(), colour.getGreen(), colour.getBlue(), colour.getAlpha() };
}

QPointF nativePoint(juce::Point<float> point) {
    return { point.x, point.y };
}

QPainterPath nativePath(const juce::Path& source) {
    QPainterPath path;
    path.setFillRule(source.isUsingNonZeroWinding() ? Qt::WindingFill : Qt::OddEvenFill);
    juce::Path::Iterator element(source);
    while (element.next()) {
        switch (element.elementType) {
            case juce::Path::Iterator::startNewSubPath:
                path.moveTo(element.x1, element.y1);
                break;
            case juce::Path::Iterator::lineTo:
                path.lineTo(element.x1, element.y1);
                break;
            case juce::Path::Iterator::quadraticTo:
                path.quadTo(element.x1, element.y1, element.x2, element.y2);
                break;
            case juce::Path::Iterator::cubicTo:
                path.cubicTo(element.x1, element.y1, element.x2, element.y2, element.x3, element.y3);
                break;
            case juce::Path::Iterator::closePath:
                path.closeSubpath();
                break;
        }
    }
    return path;
}

QRadialGradient nativeGradient(const KnobPresentation::RadialGradient& source) {
    QRadialGradient gradient(nativePoint(source.centre), source.centre.getDistanceFrom(source.edge));
    // The original ColourGradient LUT interpolates straight RGBA, then premultiplies for compositing.
    gradient.setInterpolationMode(QGradient::ComponentInterpolation);
    gradient.setColorAt(0, nativeColour(source.inner));
    gradient.setColorAt(1, nativeColour(source.outer));
    return gradient;
}

QRadialGradient glowGradient(const KnobPresentation::Result& spec, qreal weight) {
    auto gradient = nativeGradient(spec.darkGradient);
    auto inner = nativeColour(spec.glow.colour);
    auto outer = inner;
    // GlowEffect blurs source alpha; a translucent band must not acquire an opaque band's shadow.
    inner.setAlphaF(inner.alphaF() * spec.darkGradient.inner.getFloatAlpha() * weight);
    outer.setAlphaF(outer.alphaF() * spec.darkGradient.outer.getFloatAlpha() * weight);
    gradient.setColorAt(0, inner);
    gradient.setColorAt(1, outer);
    return gradient;
}

void drawGlow(QPainter& painter, const QPainterPath& band, const KnobPresentation::Result& spec) {
    // Native soft outlines approximate the original zero-offset Gaussian glow without a copied blur kernel.
    // The shared source role still supplies its radius and colour; fidelity tests separately require the halo.
    painter.strokePath(band, QPen(glowGradient(spec, 0.1), spec.glow.radius * 2,
                                 Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter.strokePath(band, QPen(glowGradient(spec, 0.15), spec.glow.radius,
                                 Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter.fillPath(band, glowGradient(spec, 0.5));
}

void drawBand(QPainter& painter, const QSize& size, const KnobPresentation::Result& spec) {
    // The legacy effect rasterizes at logical size even on a scaled destination.
    QImage image(size, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    {
        QPainter layer(&image);
        layer.setRenderHint(QPainter::Antialiasing);
        const auto band = nativePath(spec.band);
        layer.fillPath(band, nativeGradient(spec.darkGradient));
        drawGlow(layer, band, spec);
    }
    // GlowEffect draws its source back onto the same band image before main-pass compositing.
    const QImage source = image;
    {
        QPainter layer(&image);
        layer.drawImage(QPoint(0, 0), source);
    }
    painter.drawImage(QPoint(0, 0), image);
}

bool hasPaintableBounds(const KnobItem& item) {
    constexpr int largest = std::numeric_limits<int>::max();
    return std::isfinite(item.width()) && std::isfinite(item.height())
            && item.width() >= 1 && item.height() >= 1 && item.width() < largest && item.height() < largest;
}

KnobPresentation::Input presentationInput(const KnobItem& item) {
    KnobPresentation::Input input;
    input.width = int(item.width());
    input.height = int(item.height());
    input.value = item.value();
    input.radii = KnobPresentation::resizedFactors(input.width, input.height);
    const auto colour = item.color();
    input.colour = juce::Colour::fromRGBA(colour.red(), colour.green(), colour.blue(), colour.alpha());
    return input;
}

}

KnobItem::KnobItem(QQuickItem* parent) :
        QQuickPaintedItem (parent)
    ,   m_color           (nativeColour(KnobPresentation::defaultColour())) {
    setAcceptedMouseButtons(Qt::NoButton);
    setClip(true);
}

int KnobItem::dragSensitivity() const {
    return KnobPresentation::dragSensitivity;
}

double KnobItem::wheelValue(double value, double deltaX, double deltaY, bool reversed) const {
    constexpr double legacyUnitsPerAngle = 50.0 / (256.0 * 120.0);
    return HSliderInput::wheelValue(value, juce::NormalisableRange<double>(0, 1),
            float(deltaX * legacyUnitsPerAngle), float(deltaY * legacyUnitsPerAngle), reversed);
}

void KnobItem::setValue(double value) {
    if (!std::isfinite(value) || value < 0 || value > 1 || m_value == value) {
        return;
    }
    m_value = value;
    update();
    Q_EMIT valueChanged();
}

void KnobItem::setColor(const QColor& color) {
    if (!color.isValid() || m_color == color) {
        return;
    }
    m_color = color;
    update();
    Q_EMIT colorChanged();
}

void KnobItem::paint(QPainter* painter) {
    if (!hasPaintableBounds(*this)) {
        return;
    }
    const auto input = presentationInput(*this);
    if (!KnobPresentation::hasDefinedGeometry(input)) {
        return;
    }
    const auto spec = KnobPresentation::calculate(input);
    painter->save();
    painter->setClipRect(QRect(0, 0, input.width, input.height), Qt::IntersectClip);
    painter->setOpacity(1.0);
    painter->setRenderHint(QPainter::Antialiasing);
    painter->setRenderHint(QPainter::SmoothPixmapTransform);
    drawBand(*painter, QSize(input.width, input.height), spec);
    painter->fillPath(nativePath(spec.light), nativeGradient(spec.lightGradient));
    painter->fillPath(nativePath(spec.divider.shape), nativeColour(spec.divider.ink));
    painter->restore();
}

}
