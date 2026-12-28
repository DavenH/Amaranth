#include <QPainter>

#include <UI/Presentation/TextButtonPresentation.h>

#include "NativePath.h"
#include "TextButtonItem.h"

namespace CycleQt {

TextButtonItem::TextButtonItem(QQuickItem* parent) : QQuickPaintedItem(parent) {
    setAcceptedMouseButtons(Qt::NoButton);
}

template<typename T>
void TextButtonItem::assign(T& field, const T& value) {
    if (field != value) {
        field = value;
        update();
        Q_EMIT styleChanged();
    }
}

void TextButtonItem::setHovered(bool value) { assign(m_hovered, value); }
void TextButtonItem::setFocused(bool value) { assign(m_focused, value); }

void TextButtonItem::paint(QPainter* painter) {
    const auto frame = TextButtonPresentation::frame(int(width()), int(height()), m_hovered, false, m_focused);
    painter->fillRect(QRectF(frame.fill.getX(), frame.fill.getY(), frame.fill.getWidth(), frame.fill.getHeight()),
            QColor::fromRgba(frame.background.getARGB()));
    painter->setRenderHint(QPainter::Antialiasing);
    for (const auto& edge : { std::pair<const juce::Path*, juce::Colour> { &frame.inner, frame.innerInk },
                             { &frame.outer, frame.outerInk } }) {
        juce::Path outline;
        juce::PathStrokeType(frame.thickness).createStrokedPath(outline, *edge.first, frame.strokeTransform);
        painter->fillPath(nativePath(outline), QColor::fromRgba(edge.second.getARGB()));
    }
}

}
