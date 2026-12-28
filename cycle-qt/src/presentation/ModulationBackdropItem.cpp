#include <cmath>
#include <limits>

#include <QPainter>

#include <UI/Presentation/HSliderPresentation.h>

#include "ModulationBackdropItem.h"

namespace CycleQt {
namespace {

QRectF nativeRect(juce::Rectangle<int> bounds) {
    return { qreal(bounds.getX()), qreal(bounds.getY()), qreal(bounds.getWidth()), qreal(bounds.getHeight()) };
}

QColor nativeColour(juce::Colour colour) {
    return QColor::fromRgba(colour.getARGB());
}

QPointF textBaseline(const NativeControlText::Layout& text, const QRectF& bounds, bool rightAligned) {
    const qreal x = rightAligned ? bounds.right() - text.metrics.advance :
                                  bounds.x() + (bounds.width() - text.metrics.advance) / 2;
    return { x, bounds.y() + (bounds.height() - text.metrics.height) / 2 + text.metrics.ascent };
}

}

ModulationBackdropItem::ModulationBackdropItem(QQuickItem* parent) :
        QQuickPaintedItem (parent)
    ,   m_background      (QStringLiteral(":/cycle-native/resources/cycle-v1/blackground.png")) {
    setAcceptedMouseButtons(Qt::NoButton);
    setClip(true);
    setOpaquePainting(true);
    Q_ASSERT_X(!m_background.isNull(), "ModulationBackdropItem", "Original Cycle blackground is not registered");
}

void ModulationBackdropItem::setInputNames(const QStringList& names) {
    if (m_inputNames == names) {
        return;
    }
    m_inputNames = names;
    update();
    Q_EMIT inputNamesChanged();
}

void ModulationBackdropItem::setOutputNames(const QStringList& names) {
    if (m_outputNames == names) {
        return;
    }
    m_outputNames = names;
    update();
    Q_EMIT outputNamesChanged();
}

void ModulationBackdropItem::setScrollOffset(const QPointF& offset) {
    constexpr int largest = std::numeric_limits<int>::max();
    if (!std::isfinite(offset.x()) || !std::isfinite(offset.y())
            || offset.x() <= -largest || offset.y() <= -largest
            || offset.x() >= largest || offset.y() >= largest || m_scrollOffset == offset) {
        return;
    }
    m_scrollOffset = offset;
    update();
    Q_EMIT scrollOffsetChanged();
}

QColor ModulationBackdropItem::utilityColor() {
    return nativeColour(HSliderPresentation::defaultColour());
}

QString ModulationBackdropItem::utilityDescription(int index, double value) const {
    if (index < 0 || index >= utilityCount() || !std::isfinite(value)) {
        return {};
    }
    const auto text = m_consoleString.toString(value) + " - Utility parameter " + juce::String(index + 1);
    return QString::fromUtf8(text.toRawUTF8());
}

void ModulationBackdropItem::TextCache::prepare(const QString& source, qreal fontHeight) {
    const auto currentThread = std::this_thread::get_id();
    if (paintThread == currentThread && text == source && height == fontHeight) {
        return;
    }
    paintThread = currentThread;
    text = source;
    height = fontHeight;
    shaped = NativeControlText::layout(source, fontHeight);
}

void ModulationBackdropItem::drawTitles(QPainter& painter, const ModMatrixPresentation::Labels& labels) {
    m_titles[0].prepare(QStringLiteral("Destination"), labels.titleFontHeight);
    m_titles[1].prepare(QStringLiteral("Source"), labels.titleFontHeight);
    m_titles[2].prepare(QStringLiteral("Utility Params"), labels.titleFontHeight);
    const auto ink = nativeColour(labels.titleInk);
    const auto& destination = m_titles[0].shaped;
    NativeControlText::draw(painter, destination, textBaseline(destination, nativeRect(labels.destinationTitle), false), ink);
    NativeControlText::draw(painter, m_titles[1].shaped,
            QPointF(labels.sourceTitle.x, labels.sourceTitle.y), ink, labels.titleRotation);
    NativeControlText::draw(painter, m_titles[2].shaped,
            QPointF(labels.utilityTitle.x, labels.utilityTitle.y), ink, labels.titleRotation);
}

void ModulationBackdropItem::drawSources(QPainter& painter, const ModMatrixPresentation::Labels& labels) {
    m_sources.resize(std::size_t(m_inputNames.size()));
    auto bounds = nativeRect(labels.firstSource);
    painter.save();
    painter.setClipRect(nativeRect(labels.sourceClip), Qt::IntersectClip);
    for (qsizetype index = 0; index < m_inputNames.size(); ++index) {
        auto& text = m_sources[std::size_t(index)];
        text.prepare(m_inputNames[index], labels.headerFontHeight);
        NativeControlText::draw(painter, text.shaped, textBaseline(text.shaped, bounds, true), nativeColour(labels.headerInk));
        bounds.translate(0, ModMatrixPresentation::gridSize);
    }
    painter.restore();
}

void ModulationBackdropItem::drawDestinations(QPainter& painter, const ModMatrixPresentation::Labels& labels) {
    m_destinations.resize(std::size_t(m_outputNames.size()));
    QPointF baseline(labels.firstDestination.x, labels.firstDestination.y);
    painter.save();
    painter.setClipRect(nativeRect(labels.destinationClip), Qt::IntersectClip);
    for (qsizetype index = 0; index < m_outputNames.size(); ++index) {
        auto& text = m_destinations[std::size_t(index)];
        text.prepare(m_outputNames[index], labels.headerFontHeight);
        NativeControlText::draw(painter, text.shaped, baseline, nativeColour(labels.headerInk), labels.destinationRotation);
        baseline.rx() += ModMatrixPresentation::gridSize;
    }
    painter.restore();
}

void ModulationBackdropItem::paint(QPainter* painter) {
    constexpr int largest = std::numeric_limits<int>::max();
    if (!std::isfinite(width()) || !std::isfinite(height())
            || width() < 1 || height() < 1 || width() >= largest || height() >= largest) {
        return;
    }
    const auto frame = ModMatrixPresentation::frame(int(width()), int(height()));
    const auto labels = ModMatrixPresentation::labels(frame, { int(m_scrollOffset.x()), int(m_scrollOffset.y()) });
    painter->save();
    painter->setClipRect(boundingRect(), Qt::IntersectClip);
    painter->setOpacity(1);
    painter->fillRect(boundingRect(), Qt::black);
    painter->setRenderHint(QPainter::SmoothPixmapTransform);
    painter->drawImage(nativeRect(frame.bounds), m_background, m_background.rect());
    painter->setRenderHint(QPainter::TextAntialiasing);
    drawTitles(*painter, labels);
    drawSources(*painter, labels);
    drawDestinations(*painter, labels);
    painter->restore();
}

}
