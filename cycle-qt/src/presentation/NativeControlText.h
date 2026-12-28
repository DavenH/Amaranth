#pragma once

#include <thread>

#include <QColor>
#include <QGlyphRun>
#include <QFont>
#include <QList>
#include <QPointF>
#include <QRectF>
#include <QString>

class QPainter;

namespace CycleQt::NativeControlText {

// Local compact UI role, in the same ascent-plus-descent units as layout().
inline constexpr qreal compactCaptionHeight = 12.0;

enum class Face { Small, DefaultSans, DefaultSansBold };

struct Metrics {
    QString family;
    qreal height {};
    qreal ascent {};
    qreal advance {};
    qreal emPixelSize {};
    qreal rasterHeight {};
    int glyphCount {};
};

struct Layout {
    QList<QGlyphRun> runs;
    Metrics metrics;
};

// Create/use layouts on the painting thread: QRawFont must not cross GUI/render threads.
Layout layout(const QString& text, qreal ascentDescentHeight, Face face = Face::Small);
// Unclipped native glyph ink at a positive uniform device scale, mapped back
// to logical coordinates. Shaped positions remain unchanged. Paint-thread only.
QRectF glyphInkBounds(const Layout& text, qreal deviceScale = 1);
// Literal em-size transport to native QML text editing, retaining fractional size.
QFont qmlFont(const Metrics& metrics);
void draw(QPainter& painter, const Layout& text, const QPointF& baseline, const QColor& ink,
          float rotationRadians = 0.f);

// Native single-line fitting, shared by console text and indexed combo labels.
// Shaping/cache use stays on the painting thread; no QRawFont crosses threads.
class FittedText {
public:
    // Returns fitted glyph ink in local coordinates after clipping to bounds.
    QRectF draw(QPainter& painter, const QString& text, const QRectF& bounds, qreal fontHeight,
                const QColor& ink, bool rightAligned, Face face = Face::Small, qreal minimumScale = 0.7);
    QRectF drawAligned(QPainter& painter, const QString& text, const QRectF& bounds, qreal fontHeight,
                       const QColor& ink, Qt::Alignment alignment, Face face = Face::Small, qreal minimumScale = 0.7);

private:
    void fit(const QString& text, qreal height, qreal width, Face face, qreal minimumScale);

    QString source;
    QString singleLine;
    std::thread::id paintThread;
    qreal height {};
    qreal width { -1 };
    qreal horizontalScale { 1 };
    qreal minimumScale { 0.7 };
    Face face { Face::Small };
    Layout full;
    Layout fitted;
    QRectF fittedInk;
};

}
