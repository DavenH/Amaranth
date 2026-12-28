#include <QPainter>
#include <QPolygonF>
#include <QtMath>

#include <UI/Presentation/MeshSelectorPresentation.h>
#include <UI/Presentation/PopupMenuPresentation.h>

#include "PopupMenuRowItem.h"
#include "NativePath.h"

namespace CycleQt {
namespace {

QRectF nativeRect(const juce::Rectangle<int>& bounds) {
    return { qreal(bounds.getX()), qreal(bounds.getY()), qreal(bounds.getWidth()), qreal(bounds.getHeight()) };
}

QColor nativeColour(juce::Colour colour) {
    return QColor::fromRgba(colour.getARGB());
}

juce::Colour originalColour(const QColor& colour) {
    return juce::Colour(colour.rgba());
}

void drawText(QPainter& painter, const QString& value, const juce::Font& font, const QRectF& bounds,
              const QColor& ink, bool rightAligned, NativeControlText::FittedText* overflow = nullptr) {
    const auto text = NativeControlText::layout(value, font.getHeight(), NativeControlText::Face::DefaultSans);
    const auto scale = font.getHorizontalScale();
    if (overflow != nullptr && text.metrics.advance * scale > bounds.width()) {
        overflow->draw(painter, value, bounds, font.getHeight(), ink,
                rightAligned, NativeControlText::Face::DefaultSans, 1.f);
        return;
    }
    const auto x = rightAligned ? bounds.right() - text.metrics.advance * scale : bounds.x();
    const auto baseline = bounds.y() + (bounds.height() - text.metrics.height) / 2 + text.metrics.ascent;
    painter.save();
    painter.translate(x, baseline);
    painter.scale(scale, 1);
    NativeControlText::draw(painter, text, {}, ink);
    painter.restore();
}

}

PopupMenuRowItem::PopupMenuRowItem(QQuickItem* parent) : QQuickPaintedItem(parent) {
    setAcceptedMouseButtons(Qt::NoButton);
    connect(this, &QQuickItem::enabledChanged, this, [this] { update(); });
    refreshImplicitSize();
}

template<typename T>
void PopupMenuRowItem::assign(T& field, const T& value, bool measure) {
    if (field != value) {
        field = value;
        if (measure) {
            refreshImplicitSize();
        }
        update();
        Q_EMIT styleChanged();
    }
}

void PopupMenuRowItem::setText(const QString& text) { assign(m_text, text, true); }
void PopupMenuRowItem::setShortcutText(const QString& text) { assign(m_shortcutText, text, true); }
void PopupMenuRowItem::setFileEntry(bool value) { assign(m_fileEntry, value, true); }
void PopupMenuRowItem::setElideLabel(bool value) { assign(m_elideLabel, value); }
void PopupMenuRowItem::setSeparator(bool value) { assign(m_separator, value, true); }
void PopupMenuRowItem::setHighlighted(bool value) { assign(m_highlighted, value); }
void PopupMenuRowItem::setHasSubMenu(bool value) { assign(m_hasSubMenu, value); }
void PopupMenuRowItem::setTicked(bool value) { assign(m_ticked, value); }
void PopupMenuRowItem::setFontHeight(qreal height) { assign(m_fontHeight, height, true); }
void PopupMenuRowItem::setTextColour(const QColor& colour) { assign(m_textColour, colour); }
void PopupMenuRowItem::setHighlightColour(const QColor& colour) { assign(m_highlightColour, colour); }
void PopupMenuRowItem::setHighlightedTextColour(const QColor& colour) { assign(m_highlightedTextColour, colour); }

void PopupMenuRowItem::refreshImplicitSize() {
    if (m_fileEntry) {
        const auto metrics = MeshSelectorPresentation::metrics();
        setImplicitSize(metrics.fileWidth, metrics.fileHeight);
        return;
    }
    const juce::Font font { juce::FontOptions(float(m_fontHeight)) };
    // PopupMenu::ItemComponent measures the label and shortcut in this order.
    const auto measured = m_shortcutText.isEmpty() ? m_text : m_text + "   " + m_shortcutText;
    const auto utf8 = measured.toUtf8();
    const auto original = PopupMenuPresentation::idealSize(juce::String::fromUTF8(utf8.constData()), m_separator, 0, font);
    int width = original.x;
    if (!m_separator) {
        const auto frame = PopupMenuPresentation::row({ 0, 0, original.x, original.y }, false,
                true, false, false, false, false, font, {}, {}, {});
        const auto text = NativeControlText::layout(measured, frame.font.getHeight(), NativeControlText::Face::DefaultSans);
        const auto padding = PopupMenuPresentation::idealSize({}, false, 0, font).x;
        width = qMax(width, qCeil(text.metrics.advance) + padding);
    }
    setImplicitSize(width, original.y);
}

void PopupMenuRowItem::paint(QPainter* painter) {
    if (m_fileEntry) {
        const auto frame = MeshSelectorPresentation::row(int(width()), int(height()), m_highlighted);
        if (frame.hovered) {
            painter->fillRect(nativeRect(frame.bounds), nativeColour(frame.fill));
        }
        m_fittedText.draw(*painter, m_text, nativeRect(frame.text), frame.fontHeight,
                nativeColour(frame.ink), false, NativeControlText::Face::DefaultSans, 1.f);
        return;
    }

    const juce::Font original { juce::FontOptions(float(m_fontHeight)) };
    const auto frame = PopupMenuPresentation::row({ 0, 0, int(width()), int(height()) }, m_separator,
            isEnabled(), m_highlighted, m_ticked, m_hasSubMenu, false, original,
            originalColour(m_textColour), originalColour(m_highlightColour), originalColour(m_highlightedTextColour));
    if (frame.separator) {
        painter->fillRect(nativeRect(frame.separatorDark), nativeColour(frame.separatorDarkInk));
        painter->fillRect(nativeRect(frame.separatorLight), nativeColour(frame.separatorLightInk));
        return;
    }
    if (frame.highlighted) {
        painter->fillRect(nativeRect(frame.highlight), nativeColour(frame.highlightInk));
    }
    painter->save();
    if (frame.opacity != 1.f) {
        painter->setOpacity(frame.opacity);
    }
    const auto ink = nativeColour(frame.textInk);
    if (frame.ticked) {
        painter->setRenderHint(QPainter::Antialiasing);
        painter->fillPath(nativePath(PopupMenuPresentation::tickShape(frame.tickSize)), ink);
    }
    if (frame.hasSubMenu) {
        QPolygonF arrow;
        for (const auto& point : frame.arrow) {
            arrow.append({ point.x, point.y });
        }
        painter->setRenderHint(QPainter::Antialiasing);
        painter->setPen(Qt::NoPen);
        painter->setBrush(ink);
        painter->drawPolygon(arrow);
    }
    const auto bounds = nativeRect(frame.text);
    painter->setClipRect(bounds, Qt::IntersectClip);
    drawText(*painter, m_text, frame.font, bounds, ink, false, m_elideLabel ? &m_fittedText : nullptr);
    if (!m_shortcutText.isEmpty()) {
        drawText(*painter, m_shortcutText, frame.shortcutFont, bounds, ink, true);
    }
    painter->restore();
}

}
