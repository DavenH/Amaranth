#include <limits>

#include <QFont>
#include <QFontMetricsF>
#include <QLinearGradient>
#include <QPainter>
#include <QPolygonF>
#include <QVariantMap>

#include "NativeControlText.h"
#include "PresetBrowserPainting.h"

namespace CycleQt::PresetBrowserPainting {
namespace {

QColor colour(juce::Colour value) {
    const auto pixel = value.getPixelARGB();
    const float alpha = pixel.getAlpha();
    if (alpha == 0) {
        return Qt::transparent;
    }
    // Preserve JUCE's 8-bit premultiplication instead of rounding straight RGBA again in Qt.
    return QColor::fromRgbF(float(pixel.getRed()) / alpha, float(pixel.getGreen()) / alpha,
                            float(pixel.getBlue()) / alpha, alpha / 255.f);
}

QString string(const juce::String& value) {
    return QString::fromUtf8(value.toRawUTF8());
}

void baseline(QPainter& painter, const juce::String& text, float height, const QPointF& position,
              juce::Colour ink, juce::Colour shadowInk) {
    const auto glyphs = NativeControlText::layout(string(text), height, NativeControlText::Face::DefaultSans);
    if (!shadowInk.isTransparent()) {
        NativeControlText::draw(painter, glyphs, position + QPointF(1, 1), colour(shadowInk));
    }
    NativeControlText::draw(painter, glyphs, position, colour(ink));
}

void text(QPainter& painter, const PresetBrowserPresentation::Text& text) {
    using PresetBrowserPresentation::TextAlignment;
    if (text.alignment == TextAlignment::Baseline) {
        baseline(painter, text.text, text.fontHeight, { qreal(text.baseline.x), qreal(text.baseline.y) },
                 text.ink, text.shadow ? text.shadowInk : juce::Colours::transparentBlack);
        return;
    }
    const auto bounds = nativeRect(text.bounds);
    if (bounds.isEmpty()) {
        return;
    }
    auto glyphs = NativeControlText::layout(string(text.text), text.fontHeight, NativeControlText::Face::DefaultSans);
    if (glyphs.metrics.advance > bounds.width()) {
        QFont font(glyphs.metrics.family);
        font.setPixelSize(1024);
        const auto fitted = QFontMetricsF(font).elidedText(string(text.text), Qt::ElideRight,
                bounds.width() * 1024 / glyphs.metrics.emPixelSize);
        glyphs = NativeControlText::layout(fitted, text.fontHeight, NativeControlText::Face::DefaultSans);
    }
    const qreal x = text.alignment == TextAlignment::Right ? bounds.right() - glyphs.metrics.advance : bounds.x();
    const qreal y = bounds.y() + (bounds.height() - glyphs.metrics.height) / 2 + glyphs.metrics.ascent;
    painter.save();
    painter.setClipRect(bounds, Qt::IntersectClip);
    NativeControlText::draw(painter, glyphs, { x, y }, colour(text.ink));
    painter.restore();
}

void rating(QPainter& painter, const PresetBrowserPresentation::Rating& rating) {
    const auto background = colour(rating.background);
    const auto foreground = colour(rating.foreground);
    for (int index = 0; index < rating.lineCount; ++index) {
        const int y = index * 2 + 1;
        painter.fillRect(QRect(0, y, rating.width, 1), background);
        painter.fillRect(QRect(0, y, rating.filledWidth, 1), foreground);
    }
}

}

QRectF nativeRect(juce::Rectangle<int> bounds) {
    return { qreal(bounds.getX()), qreal(bounds.getY()), qreal(bounds.getWidth()), qreal(bounds.getHeight()) };
}

int pixelExtent(qreal extent) {
    constexpr qreal largest = qreal(std::numeric_limits<int>::max());
    return extent > 0 && extent < largest ? int(extent) : 0;
}

void initialize(QQuickPaintedItem& item) {
    item.setAcceptedMouseButtons(Qt::NoButton);
    item.setAcceptHoverEvents(false);
    item.setAcceptTouchEvents(false);
    item.setActiveFocusOnTab(false);
    item.setFocus(false);
    item.setClip(true);
    item.setOpaquePainting(true);
}

QVariantList columnValues(const std::vector<PresetBrowserPresentation::ColumnPlacement>& columns) {
    QVariantList result;
    for (const auto& column : columns) {
        result.push_back(QVariantMap {
            { QStringLiteral("id"), column.id },
            { QStringLiteral("title"), string(column.title) },
            { QStringLiteral("x"), column.x },
            { QStringLiteral("width"), column.width },
            { QStringLiteral("minimumWidth"), column.minimumWidth },
            { QStringLiteral("maximumWidth"), column.maximumWidth }
        });
    }
    return result;
}

std::vector<PresetBrowserPresentation::ColumnPlacement> columns(const QVariantList& values, int fallbackWidth) {
    if (values.isEmpty()) {
        return PresetBrowserPresentation::localColumns(fallbackWidth);
    }
    std::vector<PresetBrowserPresentation::ColumnPlacement> result;
    result.reserve(std::size_t(values.size()));
    for (const auto& value : values) {
        const auto column = value.toMap();
        result.push_back({ juce::String::fromUTF8(column.value(QStringLiteral("title")).toString().toUtf8().constData()),
            column.value(QStringLiteral("id")).toInt(), column.value(QStringLiteral("x")).toInt(),
            qMax(0, column.value(QStringLiteral("width")).toInt()),
            column.value(QStringLiteral("minimumWidth")).toInt(), column.value(QStringLiteral("maximumWidth")).toInt() });
    }
    return result;
}


void frame(QPainter& painter, const QRectF& bounds, const PresetBrowserPresentation::Frame& frame) {
    painter.save();
    painter.setClipRect(bounds, Qt::IntersectClip);
    painter.setOpacity(1);
    painter.setRenderHint(QPainter::TextAntialiasing);
    painter.fillRect(bounds, colour(frame.background));
    for (const auto& caption : frame.captions) {
        const auto glyphs = NativeControlText::layout(string(caption.text), frame.captionFontHeight);
        const int x = caption.area.getX() + (caption.area.getWidth() - qRound(glyphs.metrics.advance)) / 2;
        NativeControlText::draw(painter, glyphs, { qreal(x + 1), qreal(caption.baseline + 1) }, colour(frame.captionShadow));
        NativeControlText::draw(painter, glyphs, { qreal(x), qreal(caption.baseline) }, colour(frame.captionInk));
    }
    painter.restore();
}

void header(QPainter& painter, const QRectF& bounds, const PresetBrowserPresentation::Header& header) {
    painter.save();
    painter.setClipRect(bounds, Qt::IntersectClip);
    painter.setOpacity(1);
    painter.setRenderHint(QPainter::TextAntialiasing);
    painter.setRenderHint(QPainter::Antialiasing, false);
    painter.fillRect(bounds, colour(header.background));
    for (const auto& column : header.columns) {
        painter.save();
        painter.setClipRect(nativeRect(column.bounds), Qt::IntersectClip);
        painter.translate(column.bounds.getX(), column.bounds.getY());
        const auto& paint = column.paint;
        painter.fillRect(nativeRect(paint.fill), colour(paint.background));
        if (paint.sorted) {
            QPolygonF triangle;
            for (const auto& point : paint.arrow) {
                triangle << QPointF(point.x, point.y);
            }
            painter.setRenderHint(QPainter::Antialiasing);
            painter.setPen(Qt::NoPen);
            painter.setBrush(colour(paint.arrowInk));
            painter.drawPolygon(triangle);
        }
        baseline(painter, paint.title, paint.fontHeight, { qreal(paint.baseline.x), qreal(paint.baseline.y) },
                 paint.textInk, paint.shadowInk);
        painter.restore();
    }
    painter.restore();
}

void row(QPainter& painter, const QRectF& bounds, const PresetBrowserPresentation::Row& row) {
    painter.save();
    painter.setClipRect(bounds, Qt::IntersectClip);
    painter.setOpacity(1);
    painter.setRenderHint(QPainter::TextAntialiasing);
    QLinearGradient gradient(0, 0, 0, row.background.height);
    gradient.setColorAt(0, colour(row.background.stops[0]));
    gradient.setColorAt(0.5, colour(row.background.stops[1]));
    gradient.setColorAt(1, colour(row.background.stops[2]));
    painter.fillRect(bounds, gradient);
    for (const auto& cell : row.cells) {
        painter.save();
        painter.setClipRect(nativeRect(cell.bounds), Qt::IntersectClip);
        painter.translate(cell.bounds.getX(), cell.bounds.getY());
        for (const auto& label : cell.texts) {
            text(painter, label);
        }
        painter.fillRect(nativeRect(cell.divider), colour(cell.dividerInk));
        if (cell.rating) {
            rating(painter, *cell.rating);
        }
        painter.restore();
    }
    painter.restore();
}

}
