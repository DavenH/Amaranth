#include <QFontMetrics>
#include <QLineF>
#include <QPainter>
#include <QRadialGradient>

#include "EffectRowItem.h"

namespace CycleQt {
namespace {
    QRectF nativeRect(const juce::Rectangle<int>& bounds) {
        return { qreal(bounds.getX()), qreal(bounds.getY()), qreal(bounds.getWidth()), qreal(bounds.getHeight()) };
    }

    QColor nativeColour(juce::Colour colour) {
        return QColor::fromRgba(colour.getARGB());
    }
}

EffectRowItem::EffectRowItem(QQuickItem* parent) : EffectRowItem(50, parent) {
}

EffectRowItem::EffectRowItem(int minTitleSize, QQuickItem* parent) :
        QQuickPaintedItem (parent)
    ,   m_minTitleSize    (minTitleSize)
    ,   m_background      (QStringLiteral(":/cycle-native/resources/cycle-v1/blackground.png")) {
    setAcceptedMouseButtons(Qt::NoButton);
}

void EffectRowItem::setTitle(const QString& title) {
    if (m_title == title) {
        return;
    }
    m_title = title;
    refreshLayout();
    Q_EMIT titleChanged();
}

void EffectRowItem::setCaptions(const QStringList& captions) {
    if (m_captions == captions) {
        return;
    }
    const bool countChanged = m_captions.size() != captions.size();
    m_captions = captions;
    if (countChanged) {
        refreshLayout();
    }
    Q_EMIT captionsChanged();
}

void EffectRowItem::geometryChange(const QRectF& next, const QRectF& previous) {
    QQuickPaintedItem::geometryChange(next, previous);
    if (next.size() != previous.size()) {
        refreshLayout();
    }
}

void EffectRowItem::refreshLayout() {
    const auto advance = QFontMetrics(titleFont()).horizontalAdvance(m_title);
    m_frame = EffectRowPresentation::frame(int(width()), int(height()), advance, m_minTitleSize);
    layoutExtras(m_frame);
    m_knobs.clear();
    if (!m_captions.isEmpty()) {
        m_knobs = layoutKnobs(EffectRowPresentation::knobLayout(
                m_frame.remaining, int(width()), int(height()), int(m_captions.size())));
    }
    update();
    Q_EMIT layoutChanged();
}

void EffectRowItem::layoutExtras(EffectRowPresentation::Frame&) {
}

EffectRowItem::KnobRects EffectRowItem::layoutKnobs(EffectRowPresentation::KnobLayout layout) const {
    KnobRects result;
    result.reserve(m_captions.size());
    for (int index = 0; index < m_captions.size(); ++index) {
        result.push_back(layout.next());
    }
    return result;
}

QVariantList EffectRowItem::knobRects() const {
    QVariantList result;
    for (const auto& bounds : m_knobs) {
        result.append(nativeRect(bounds));
    }
    return result;
}

QRectF EffectRowItem::enableRect() const {
    return nativeRect(m_frame.enable);
}

QVariantList EffectRowItem::captionRects() const {
    QVariantList result;
    result.reserve(qsizetype(m_knobs.size()));
    for (const auto& bounds : m_knobs) {
        const auto caption = EffectRowPresentation::knobName(bounds, 0);
        result.append(QRectF(bounds.getX(), caption.baseline.y - 8, bounds.getWidth(), 13));
    }
    return result;
}

QRectF EffectRowItem::titleRect() const {
    return nativeRect(m_frame.title);
}

QFont EffectRowItem::titleFont() const { // NOLINT(readability-convert-member-functions-to-static)
    QFont font;
    font.setPixelSize(12);
    font.setBold(true);
    font.setHintingPreference(QFont::PreferFullHinting);
    return font;
}

void EffectRowItem::paint(QPainter* painter) {
    painter->drawImage(boundingRect(), m_background);
    const auto backdrop = EffectRowPresentation::backdrop(int(width()), int(height()));
    const QPointF centre(backdrop.centre.x, backdrop.centre.y);
    const QPointF edge(backdrop.edge.x, backdrop.edge.y);
    QRadialGradient gradient(centre, QLineF(centre, edge).length());
    gradient.setColorAt(0, nativeColour(backdrop.inner));
    gradient.setColorAt(1, nativeColour(backdrop.outer));
    painter->fillRect(nativeRect(backdrop.bounds), gradient);
}

}
