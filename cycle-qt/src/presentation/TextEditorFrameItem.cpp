#include <QPainter>

#include "TextEditorFrameItem.h"

namespace CycleQt {
namespace {

QColor nativeColour(juce::Colour colour) {
    return QColor::fromRgba(colour.getARGB());
}

}

TextEditorFrameItem::TextEditorFrameItem(QQuickItem* parent) :
        QQuickPaintedItem (parent)
    ,   m_colours         (TextEditorPresentation::defaultColours()) {
    setAcceptedMouseButtons(Qt::NoButton);
    setOpaquePainting(true);
    connect(this, &QQuickItem::enabledChanged, this, [this] { update(); });
}

QColor TextEditorFrameItem::backgroundColour() const { return nativeColour(m_colours.background); }
QColor TextEditorFrameItem::textColour() const { return nativeColour(m_colours.text); }
QColor TextEditorFrameItem::outlineColour() const { return nativeColour(m_colours.outline); }
QColor TextEditorFrameItem::focusedOutlineColour() const { return nativeColour(m_colours.focusedOutline); }
QColor TextEditorFrameItem::selectionColour() const { return nativeColour(m_colours.selection); }
QColor TextEditorFrameItem::selectedTextColour() const { return nativeColour(m_colours.selectedText); }
QColor TextEditorFrameItem::caretColour() const { return nativeColour(m_colours.caret); }

void TextEditorFrameItem::setFocused(bool focused) {
    if (m_focused != focused) {
        m_focused = focused;
        update();
        Q_EMIT styleChanged();
    }
}

void TextEditorFrameItem::setReadOnly(bool readOnly) {
    if (m_readOnly != readOnly) {
        m_readOnly = readOnly;
        update();
        Q_EMIT styleChanged();
    }
}

void TextEditorFrameItem::assignColour(juce::Colour& field, const QColor& value) {
    const juce::Colour colour(value.rgba());
    if (field != colour) {
        field = colour;
        update();
        Q_EMIT styleChanged();
    }
}

void TextEditorFrameItem::setBackgroundColour(const QColor& colour) {
    setOpaquePainting(colour.alpha() == 255);
    assignColour(m_colours.background, colour);
}

void TextEditorFrameItem::setTextColour(const QColor& colour) { assignColour(m_colours.text, colour); }
void TextEditorFrameItem::setOutlineColour(const QColor& colour) { assignColour(m_colours.outline, colour); }
void TextEditorFrameItem::setFocusedOutlineColour(const QColor& colour) { assignColour(m_colours.focusedOutline, colour); }

void TextEditorFrameItem::paint(QPainter* painter) {
    painter->fillRect(boundingRect(), backgroundColour());
    const auto outline = TextEditorPresentation::outline(int(width()), int(height()), isEnabled(), m_focused,
            m_readOnly, m_colours.outline, m_colours.focusedOutline, m_colours.shadow);
    if (!outline.enabled) {
        return;
    }
    for (const auto& fill : outline.fills) {
        const auto& bounds = fill.bounds;
        painter->fillRect(QRect(bounds.getX(), bounds.getY(), bounds.getWidth(), bounds.getHeight()), nativeColour(fill.ink));
    }
}

}
