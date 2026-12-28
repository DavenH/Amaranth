#include <cmath>

#include <QPainter>
#include <QPainterPath>
#include <QPainterPathStroker>

#include "IndexedComboItem.h"

namespace CycleQt {
namespace {

template<typename T>
QRectF nativeRect(const juce::Rectangle<T>& bounds) {
    return { qreal(bounds.getX()), qreal(bounds.getY()), qreal(bounds.getWidth()), qreal(bounds.getHeight()) };
}

}

IndexedComboItem::IndexedComboItem(QQuickItem* parent) : QQuickPaintedItem(parent) {
    setImplicitSize(26, 26);
    setAcceptedMouseButtons(Qt::NoButton);
    setClip(true);
    setOpaquePainting(true);
    connect(this, &QQuickItem::enabledChanged, this, [this] { update(); });
}

qreal IndexedComboItem::fontHeight() const {
    const auto baseHeight = m_fontHeight > 0 ? float(m_fontHeight) : ComboBoxPresentation::defaultFontHeight(int(height()));
    return ComboBoxPresentation::textFontHeight(baseHeight, { m_indexed, m_compactIndexed, false });
}

QRectF IndexedComboItem::textRect() const {
    return nativeRect(m_frame.textBounds);
}

void IndexedComboItem::setText(const QString& text) {
    if (m_text == text) {
        return;
    }
    m_text = text;
    update();
    Q_EMIT textChanged();
}

void IndexedComboItem::setPressed(bool pressed) {
    if (m_pressed == pressed) {
        return;
    }
    m_pressed = pressed;
    update();
    Q_EMIT pressedChanged();
}

void IndexedComboItem::setIndexed(bool indexed) {
    if (m_indexed != indexed) {
        m_indexed = indexed;
        refreshLayout();
        Q_EMIT indexedChanged();
        Q_EMIT fontHeightChanged();
    }
}

void IndexedComboItem::setCompactIndexed(bool compact) {
    if (m_compactIndexed == compact) {
        return;
    }
    m_compactIndexed = compact;
    refreshLayout();
    Q_EMIT compactIndexedChanged();
    Q_EMIT fontHeightChanged();
}

void IndexedComboItem::setBackgroundColour(const QColor& colour) {
    if (m_backgroundColour == colour) {
        return;
    }
    m_backgroundColour = colour;
    setOpaquePainting(colour.alpha() == 255);
    update();
    Q_EMIT backgroundColourChanged();
}

void IndexedComboItem::setOutlineColour(const QColor& colour) {
    if (m_outlineColour == colour) {
        return;
    }
    m_outlineColour = colour;
    update();
    Q_EMIT outlineColourChanged();
}

void IndexedComboItem::setTextColour(const QColor& colour) {
    if (m_textColour == colour) {
        return;
    }
    m_textColour = colour;
    update();
    Q_EMIT textColourChanged();
}

void IndexedComboItem::setFontHeight(qreal height) {
    if (m_fontHeight == height || height < 0 || !std::isfinite(height)) {
        return;
    }
    m_fontHeight = height;
    update();
    Q_EMIT fontHeightChanged();
}

void IndexedComboItem::geometryChange(const QRectF& next, const QRectF& previous) {
    QQuickPaintedItem::geometryChange(next, previous);
    if (next.size() != previous.size()) {
        refreshLayout();
        if (m_fontHeight == 0) {
            Q_EMIT fontHeightChanged();
        }
    }
}

void IndexedComboItem::refreshLayout() {
    m_frame = ComboBoxPresentation::frame(int(width()), int(height()), { m_indexed, m_compactIndexed, false });
    QPainterPath border;
    border.addRect(nativeRect(m_frame.outline));
    QPainterPathStroker stroke;
    stroke.setWidth(m_frame.outlineThickness);
    stroke.setCapStyle(Qt::FlatCap);
    stroke.setJoinStyle(Qt::MiterJoin);
    // JUCE Graphics::strokePath fills a generated stroke outline. Preserve that
    // operation instead of Qt's drawRect fast path, including corner coverage.
    m_borderOutline = stroke.createStroke(border).translated(m_frame.outlineTranslation.x, m_frame.outlineTranslation.y);
    update();
    Q_EMIT layoutChanged();
}

void IndexedComboItem::paint(QPainter* painter) {
    if (width() <= 0 || height() <= 0) {
        return;
    }
    painter->save();
    painter->setClipRect(boundingRect(), Qt::IntersectClip);
    painter->setOpacity(1);
    painter->fillRect(boundingRect(), m_backgroundColour);
    painter->setRenderHint(QPainter::Antialiasing);
    QPainterPath arrow;
    arrow.moveTo(m_frame.arrow[0].x, m_frame.arrow[0].y);
    arrow.lineTo(m_frame.arrow[1].x, m_frame.arrow[1].y);
    arrow.lineTo(m_frame.arrow[2].x, m_frame.arrow[2].y);
    arrow.closeSubpath();
    painter->setOpacity(m_frame.arrowOpacity);
    painter->fillPath(arrow, QColor::fromRgba(m_frame.arrowInk.getARGB()));
    painter->setOpacity(1);
    painter->fillPath(m_borderOutline, m_outlineColour);

    if (m_text.isEmpty()) {
        painter->restore();
        return;
    }

    // JUCE Label's original default border is top/bottom1, left/right5.
    const auto textBounds = textRect().adjusted(5, 1, -5, -1);
    auto ink = m_textColour;
    ink.setAlphaF(ink.alphaF() * (isEnabled() ? 1.f : 0.5f));
    painter->setRenderHint(QPainter::TextAntialiasing);
    m_textCache.draw(*painter, m_text, textBounds, fontHeight(), ink, false,
            NativeControlText::Face::DefaultSans, juce::Font::getDefaultMinimumHorizontalScaleFactor());
    painter->restore();
}

}
