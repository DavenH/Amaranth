#include <utility>

#include <QPainter>

#include "NativeCaptionPolicy.h"

namespace CycleQt::NativeCaptionPolicy {

CaptionLayout boundedCaptionLayout(const QString& source, qreal originalHeight,
        qreal requestedHeight, qreal baselineY, const QRectF& available) {
    auto text = NativeControlText::layout(source, requestedHeight);
    const qreal top = baselineY + preserveCaptionTop(text.metrics.ascent, text.metrics.height, originalHeight)
            - text.metrics.ascent;
    if (text.metrics.advance > available.width() || top < available.top()
            || top + text.metrics.height > available.bottom()) {
        return { NativeControlText::layout(source, originalHeight), false };
    }
    return { std::move(text), true };
}

void drawCaption(QPainter& painter, NativeControlText::FittedText& fitted, const QString& source,
        const CaptionLayout& caption, const QPointF& originalBaseline, qreal originalHeight,
        const QRectF& available) {
    const auto& text = caption.text;
    if (!caption.usesRequestedHeight) {
        NativeControlText::draw(painter, text, originalBaseline, ink());
        return;
    }
    const qreal baselineY = originalBaseline.y() + preserveCaptionTop(
            text.metrics.ascent, text.metrics.height, originalHeight);
    const QRectF line(originalBaseline.x(), baselineY - text.metrics.ascent,
            qMax(qreal(0), available.right() - originalBaseline.x()), text.metrics.height);
    painter.save();
    painter.setClipRect(available, Qt::IntersectClip);
    if (text.metrics.advance > line.width()) {
        NativeControlText::draw(painter, text, QPointF(originalBaseline.x(), baselineY), ink());
    } else {
        fitted.drawAligned(painter, source, line, text.metrics.height, ink(), Qt::AlignLeft,
                           NativeControlText::Face::Small, 1);
    }
    painter.restore();
}

}
