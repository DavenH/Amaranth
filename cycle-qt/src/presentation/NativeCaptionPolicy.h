#pragma once

#include <QColor>
#include <QPointF>
#include <QRectF>
#include <QtGlobal>

#include "NativeControlText.h"

class QPainter;

namespace CycleQt::NativeCaptionPolicy {

// Explicit product roles. Primitive defaults retain original text rendering.
// These are ascent-plus-descent heights, not QML pixel-em font sizes.
inline constexpr qreal navigationHeight = 9.5;
inline constexpr qreal sourceHeaderHeight = 9.5;

inline QColor ink() {
    return QColor(184, 184, 184);
}

// NativeControlText maps design metrics linearly for a fixed face. Preserve the
// original caption line top while allowing its larger descender area below.
inline qreal preserveCaptionTop(qreal ascent, qreal height, qreal originalHeight) {
    return ascent * (1 - originalHeight / height);
}

struct CaptionLayout {
    NativeControlText::Layout text;
    bool usesRequestedHeight {};
};

// Call on the paint thread, with available area supplied by the owning shared frame.
CaptionLayout boundedCaptionLayout(const QString& source, qreal originalHeight,
        qreal requestedHeight, qreal baselineY, const QRectF& available);

void drawCaption(QPainter& painter, NativeControlText::FittedText& fitted, const QString& source,
        const CaptionLayout& caption, const QPointF& originalBaseline, qreal originalHeight,
        const QRectF& available);

}
