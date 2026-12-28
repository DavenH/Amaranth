#include <QPainter>

#include <UI/Presentation/PointOverlayPresentation.h>

#include "GuideTagPaint.h"
#include "NativeControlText.h"

namespace CycleQt {

const SurfaceOverlayPresentation::TagMetrics& GuideTagPaint::metrics(int rawPointSize) {
    if (m_pointScale == rawPointSize && !m_metrics.empty()) {
        return m_metrics;
    }
    m_pointScale = rawPointSize;
    const qreal height = PointOverlayPresentation::fontStyle(rawPointSize).height;
    m_metrics.clear();
    int offset = 0;
    for (int channel = 0; channel < 32; ++channel) {
        const auto text = NativeControlText::layout(QString::number(channel + 1), height);
        const int width = qRound(text.metrics.advance) + 1;
        m_metrics.emplace_back(float(offset), 0.f, float(width), float(height));
        offset += width;
        if (channel == 0) {
            m_font = NativeControlText::qmlFont(text.metrics);
            m_ascent = text.metrics.ascent;
        }
    }
    return m_metrics;
}

void GuideTagPaint::prepare(const std::vector<SurfaceOverlayPresentation::Tag>& tags) {
    m_tags.clear();
    for (const auto& tag : tags) {
        const auto& colour = tag.colour;
        m_tags.push_back({ { tag.bounds.getX(), tag.bounds.getY() }, QString::number(tag.channel + 1),
                          QColor::fromRgbF(colour.v[0], colour.v[1], colour.v[2], colour.alpha()) });
    }
}

void GuideTagPaint::clear() {
    m_tags.clear();
}

void GuideTagPaint::paint(QPainter* painter) const {
    painter->setFont(m_font);
    for (const auto& tag : m_tags) {
        const auto baseline = tag.position + QPointF(0, m_ascent);
        painter->setPen(Qt::black);
        painter->drawText(baseline + QPointF(1, 1), tag.number);
        painter->setPen(tag.colour);
        painter->drawText(baseline, tag.number);
    }
}

}
