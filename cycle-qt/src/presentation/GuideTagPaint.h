#pragma once

#include <vector>

#include <QColor>
#include <QFont>
#include <QPointF>
#include <QString>

#include <UI/Presentation/SurfaceOverlayPresentation.h>

class QPainter;

namespace CycleQt {

// Toolkit text metrics and submission shared by the existing surface and curve tags.
class GuideTagPaint final {
public:
    const SurfaceOverlayPresentation::TagMetrics& metrics(int rawPointSize);
    void prepare(const std::vector<SurfaceOverlayPresentation::Tag>& tags);
    void clear();
    void paint(QPainter* painter) const;

private:
    struct Tag {
        QPointF position;
        QString number;
        QColor colour;
    };

    SurfaceOverlayPresentation::TagMetrics m_metrics;
    QFont m_font;
    qreal m_ascent {};
    std::vector<Tag> m_tags;
    int m_pointScale {};
};

}
