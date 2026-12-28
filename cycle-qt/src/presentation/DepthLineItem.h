#pragma once

#include <memory>
#include <vector>

#include <QBrush>
#include <QColor>
#include <QPointer>
#include <QPolygonF>

#include "../DepthLineSource.h"
#include "../WaveformViewportModel.h"

#include "ObservedPaintedItem.h"

namespace CycleQt {

// Literal submission of the shared ordered depth-line and endpoint recipe.
class DepthLineItem : public ObservedPaintedItem {
    Q_OBJECT
    Q_PROPERTY(CycleQt::DepthLineSource* source READ source WRITE setSource NOTIFY sourceChanged)
    Q_PROPERTY(CycleQt::WaveformViewportModel* viewport READ viewport WRITE setViewport NOTIFY viewportChanged)
    Q_PROPERTY(qulonglong sourceReads READ sourceReads NOTIFY frameChanged)
    Q_PROPERTY(qulonglong projections READ projections NOTIFY frameChanged)

public:
    explicit DepthLineItem(QQuickItem* parent = nullptr);

    DepthLineSource* source() const { return m_source; }
    WaveformViewportModel* viewport() const { return m_viewport; }
    qulonglong sourceReads() const { return m_sourceReads; }
    qulonglong projections() const { return m_projections; }
    std::shared_ptr<const DepthLinePresentation::Frame> frame() const { return m_frame; }
    void setSource(DepthLineSource* source);
    void setViewport(WaveformViewportModel* viewport);
    void paint(QPainter* painter) override;

Q_SIGNALS:
    void sourceChanged();
    void viewportChanged();
    void frameChanged();

private:
    struct Stroke {
        DepthLinePresentation::Primitive primitive;
        QPolygonF points;
        QBrush brush;
    };

    struct Endpoint {
        QPointF point;
        QColor colour;
    };

    void synchronizeSource();
    void projectFrame();
    void preparePaint();
    void clearFrame();

    bool m_haveProjection {};
    bool m_frameVisible {};
    qulonglong m_sourceSerial {};
    qulonglong m_sourceReadSerial {};
    qulonglong m_sourceReads {};
    qulonglong m_projections {};
    QPointer<DepthLineSource> m_source;
    QPointer<WaveformViewportModel> m_viewport;
    DepthLineSource::State m_state;
    ViewportGeometry::Bounds m_bounds { 0, 0 };
    ZoomRect m_zoom;
    std::shared_ptr<const DepthLinePresentation::Prepared> m_prepared;
    std::shared_ptr<const DepthLinePresentation::Prepared> m_projected;
    std::shared_ptr<const DepthLinePresentation::Frame> m_frame;
    std::vector<Stroke> m_strokes;
    std::vector<Endpoint> m_endpoints;
};

}
