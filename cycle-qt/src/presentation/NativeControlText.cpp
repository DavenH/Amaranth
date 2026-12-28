#include <QFont>
#include <QFontMetricsF>
#include <QFontInfo>
#include <QPainter>
#include <QPolygonF>
#include <QRawFont>
#include <QTextLayout>
#include <QTextOption>
#include <QTransform>
#include <QtMath>

#include "NativeControlText.h"

namespace CycleQt::NativeControlText {
namespace {

QFont fontQuery(Face face) {
  #if defined(Q_OS_WIN)
    QFont query(QStringLiteral("Verdana"));
  #elif defined(Q_OS_MACOS)
    QFont query(QStringLiteral("Helvetica"));
  #else
    QFont query(QStringLiteral("Ubuntu"));
  #endif
    query.setStyle(QFont::StyleNormal);
    if (face != Face::Small) {
        query.setFamily(QStringLiteral("sans-serif"));
    }
    query.setWeight(face == Face::DefaultSansBold ? QFont::Bold : QFont::Normal);
    query.setHintingPreference(QFont::PreferVerticalHinting);
    return query;
}

Layout shape(const QString& text, const QFont& query, qreal unitScale) {
    QTextLayout layout(text, query);
    QTextOption options;
    options.setUseDesignMetrics(true);
    options.setWrapMode(QTextOption::NoWrap);
    layout.setTextOption(options);
    layout.beginLayout();
    auto line = layout.createLine();
    line.setNumColumns(text.size());
    layout.endLayout();
    Layout result;
    result.metrics.advance = line.horizontalAdvance() * unitScale;
    const QTransform fontUnitsToPixels(unitScale, 0, 0, unitScale, 0, -line.ascent() * unitScale);
    result.runs = layout.glyphRuns();
    for (auto& run : result.runs) {
        result.metrics.glyphCount += run.glyphIndexes().size();
        const auto bounds = fontUnitsToPixels.mapRect(run.boundingRect());
        run.setPositions(fontUnitsToPixels.map(QPolygonF(run.positions())));
        run.setBoundingRect(bounds);
        auto font = run.rawFont();
        font.setPixelSize(font.pixelSize() * unitScale);
        run.setRawFont(font);
    }
    return result;
}

QString nativeElided(const QString& text, const Metrics& metrics, qreal width) {
    // Measure at a large em to retain the fractional native size used by the shared text helper.
    constexpr int metricPixels = 1024;
    QFont font(metrics.family);
    font.setStyle(QFont::StyleNormal);
    font.setWeight(QFont::Normal);
    font.setPixelSize(metricPixels);
    font.setHintingPreference(QFont::PreferVerticalHinting);
    return QFontMetricsF(font).elidedText(text, Qt::ElideRight, width * metricPixels / metrics.emPixelSize);
}

}

Layout layout(const QString& text, qreal ascentDescentHeight, Face face) {
    auto query = fontQuery(face);
    auto designFont = QRawFont::fromFont(query);
    designFont.setPixelSize(designFont.unitsPerEm());
    // JUCE height is ascent + descent, not Qt's em size. Shape in font units to avoid
    // QFont's integer pixel-size rounding, then rasterize native glyphs at the fractional em.
    const qreal unitScale = ascentDescentHeight / (designFont.ascent() + designFont.descent());
    query.setPixelSize(int(designFont.unitsPerEm()));
    auto result = text.isEmpty() ? Layout() : shape(text, query, unitScale);
    auto rasterFont = designFont;
    rasterFont.setPixelSize(designFont.unitsPerEm() * unitScale);
    result.metrics.family = designFont.familyName();
    result.metrics.height = (designFont.ascent() + designFont.descent()) * unitScale;
    result.metrics.ascent = designFont.ascent() * unitScale;
    result.metrics.emPixelSize = rasterFont.pixelSize();
    result.metrics.rasterHeight = rasterFont.ascent() + rasterFont.descent();
    return result;
}

QRectF glyphInkBounds(const Layout& text, qreal deviceScale) {
    Q_ASSERT(deviceScale > 0);
    const auto toLogical = QTransform::fromScale(1 / deviceScale, 1 / deviceScale);
    QRectF result;
    for (const auto& run : text.runs) {
        auto font = run.rawFont();
        if (deviceScale != 1) {
            font.setPixelSize(font.pixelSize() * deviceScale);
        }
        const auto indexes = run.glyphIndexes();
        const auto positions = run.positions();
        Q_ASSERT(indexes.size() == positions.size());
        for (int glyph = 0; glyph < indexes.size(); ++glyph) {
            result = result.united(toLogical.mapRect(font.boundingRect(indexes[glyph])).translated(positions[glyph]));
        }
    }
    return result;
}

QFont qmlFont(const Metrics& metrics) {
    QFont probe(metrics.family);
    probe.setPixelSize(100);
    const qreal pointSize = QFontInfo(probe).pointSizeF() * metrics.emPixelSize / 100.;
    probe.setPointSizeF(pointSize);
    probe.setHintingPreference(QFont::PreferVerticalHinting);
    return probe;
}

void draw(QPainter& painter, const Layout& text, const QPointF& baseline, const QColor& ink, float rotationRadians) {
    painter.save();
    painter.setPen(ink);
    painter.translate(baseline);
    painter.rotate(qRadiansToDegrees(rotationRadians));
    for (const auto& run : text.runs) {
        painter.drawGlyphRun(QPointF(0, 0), run);
    }
    painter.restore();
}

void FittedText::fit(const QString& text, qreal nextHeight, qreal nextWidth, Face nextFace, qreal nextMinimumScale) {
    const auto currentThread = std::this_thread::get_id();
    if (paintThread != currentThread || source != text || height != nextHeight || face != nextFace) {
        paintThread = currentThread;
        source = text;
        height = nextHeight;
        face = nextFace;
        singleLine = text;
        singleLine.replace(QLatin1Char('\r'), QLatin1Char(' '));
        singleLine.replace(QLatin1Char('\n'), QLatin1Char(' '));
        singleLine.replace(QChar::LineSeparator, QLatin1Char(' '));
        singleLine.replace(QChar::ParagraphSeparator, QLatin1Char(' '));
        full = NativeControlText::layout(singleLine, height, face);
        width = -1;
    }
    if (width == nextWidth && minimumScale == nextMinimumScale) {
        return;
    }
    width = nextWidth;
    minimumScale = nextMinimumScale;
    fitted = full;
    if (full.metrics.advance * minimumScale > width) {
        const auto elided = nativeElided(singleLine, full.metrics, width / minimumScale);
        fitted = NativeControlText::layout(elided, height, face);
    }
    horizontalScale = fitted.metrics.advance > 0
            ? qBound(minimumScale, width / fitted.metrics.advance, qreal(1)) : 1;
    fittedInk = {};
    for (const auto& run : fitted.runs) {
        fittedInk = fittedInk.united(run.boundingRect());
    }
}

QRectF FittedText::draw(QPainter& painter, const QString& text, const QRectF& bounds, qreal fontHeight,
                        const QColor& ink, bool rightAligned, Face face, qreal minimumScale) {
    return drawAligned(painter, text, bounds, fontHeight, ink,
                       rightAligned ? Qt::AlignRight : Qt::AlignLeft, face, minimumScale);
}

QRectF FittedText::drawAligned(QPainter& painter, const QString& text, const QRectF& bounds, qreal fontHeight,
                               const QColor& ink, Qt::Alignment alignment, Face face, qreal minimumScale) {
    if (bounds.isEmpty()) {
        return {};
    }
    fit(text, fontHeight, bounds.width(), face, minimumScale);
    const qreal advance = fitted.metrics.advance * horizontalScale;
    const qreal x = alignment.testFlag(Qt::AlignRight) ? bounds.right() - advance
            : alignment.testFlag(Qt::AlignHCenter) ? bounds.x() + (bounds.width() - advance) / 2 : bounds.x();
    const qreal baseline = bounds.y() + (bounds.height() - fitted.metrics.height) / 2 + fitted.metrics.ascent;
    painter.save();
    painter.setClipRect(bounds, Qt::IntersectClip);
    painter.translate(x, baseline);
    painter.scale(horizontalScale, 1);
    NativeControlText::draw(painter, fitted, QPointF(), ink);
    painter.restore();
    return QTransform(horizontalScale, 0, 0, 1, x, baseline).mapRect(fittedInk).intersected(bounds);
}

}
