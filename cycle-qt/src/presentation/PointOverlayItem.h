#pragma once

#include <memory>
#include <optional>

#include <QPointer>
#include <QPolygonF>

#include "../PointOverlaySource.h"
#include "../WaveformViewportModel.h"

#include "ObservedPaintedItem.h"

namespace CycleQt {

struct PointOverlayFrame {
    QPolygonF intercepts;
    QPolygonF viewable;
    QPolygonF selected;
    QPolygonF line;
    std::optional<QPointF> current;
    std::optional<AxeOverlayPresentation::Line> axePreview;
};

// Submits shared world-point facts through the same viewport as their curve.
class PointOverlayItem : public ObservedPaintedItem {
    Q_OBJECT
    Q_PROPERTY(CycleQt::PointOverlaySource* source READ source WRITE setSource NOTIFY sourceChanged)
    Q_PROPERTY(CycleQt::WaveformViewportModel* viewport READ viewport WRITE setViewport NOTIFY viewportChanged)
    Q_PROPERTY(bool interceptLine READ interceptLine WRITE setInterceptLine NOTIFY interceptLineChanged)
    Q_PROPERTY(qulonglong sourceReads READ sourceReads NOTIFY frameChanged)
    Q_PROPERTY(qulonglong geometryProjections READ geometryProjections NOTIFY frameChanged)
    Q_PROPERTY(qulonglong selectedProjections READ selectedProjections NOTIFY frameChanged)

public:
    explicit PointOverlayItem(QQuickItem* parent = nullptr);

    PointOverlaySource* source() const { return m_source.data(); }
    WaveformViewportModel* viewport() const { return m_viewport.data(); }
    bool interceptLine() const { return m_interceptLine; }
    qulonglong sourceReads() const { return m_sourceReads; }
    qulonglong geometryProjections() const { return m_geometryProjections; }
    qulonglong selectedProjections() const { return m_selectedProjections; }
    std::shared_ptr<const PointOverlayFrame> frame() const { return m_frame; }
    void setSource(PointOverlaySource* source);
    void setViewport(WaveformViewportModel* viewport);
    void setInterceptLine(bool line);
    void paint(QPainter* painter) override;

Q_SIGNALS:
    void sourceChanged();
    void viewportChanged();
    void interceptLineChanged();
    void frameChanged();

private:
    void synchronizeSource();
    void projectFrame();
    void paintPoints(QPainter& painter, float rasterScale);

    bool m_interceptLine {};
    bool m_haveProjection {};
    bool m_frameVisible {};
    int m_framePointSizeScale { 1 };
    float m_frameInterceptScale { 1.f };
    qulonglong m_sourceSerial {};
    qulonglong m_sourceReads {};
    qulonglong m_geometryProjections {};
    qulonglong m_selectedProjections {};
    QPointer<PointOverlaySource> m_source;
    QPointer<WaveformViewportModel> m_viewport;
    ViewportGeometry::Bounds m_bounds { 0, 0 };
    ZoomRect m_zoom;
    std::optional<Vertex2> m_current;
    std::optional<AxeOverlayPresentation::Line> m_axePreview;
    std::shared_ptr<const PointOverlayProduct> m_product;
    std::shared_ptr<const PointOverlayPresentation::Geometry> m_geometry;
    std::shared_ptr<const PointOverlayPresentation::Points> m_selected;
    std::shared_ptr<const PointOverlayFrame> m_frame;
};

}
