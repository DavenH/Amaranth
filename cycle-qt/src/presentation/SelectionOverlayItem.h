#pragma once

#include <memory>

#include <QImage>
#include <QPointer>
#include <QPolygonF>
#include <QQuickPaintedItem>

#include "../PointOverlaySource.h"
#include "../WaveformViewportModel.h"

namespace CycleQt {

// Toolkit submission of original point-authoring selection and pencil passes.
class SelectionOverlayItem : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(CycleQt::PointOverlaySource* source READ source WRITE setSource NOTIFY sourceChanged)
    Q_PROPERTY(CycleQt::WaveformViewportModel* viewport READ viewport WRITE setViewport NOTIFY viewportChanged)
    Q_PROPERTY(qulonglong sourceReads READ sourceReads NOTIFY frameChanged)
    Q_PROPERTY(qulonglong projections READ projections NOTIFY frameChanged)
    Q_PROPERTY(qulonglong pathProjections READ pathProjections NOTIFY frameChanged)

public:
    explicit SelectionOverlayItem(QQuickItem* parent = nullptr);

    PointOverlaySource* source() const { return m_source.data(); }
    WaveformViewportModel* viewport() const { return m_viewport.data(); }
    qulonglong sourceReads() const { return m_sourceReads; }
    qulonglong projections() const { return m_projections; }
    qulonglong pathProjections() const { return m_pathProjections; }
    std::shared_ptr<const SelectionOverlayPresentation::Frame> frame() const { return m_frame; }
    std::shared_ptr<const PencilPathPresentation::Frame> pencilFrame() const { return m_pencilFrame; }
    void setSource(PointOverlaySource* source);
    void setViewport(WaveformViewportModel* viewport);
    void paint(QPainter* painter) override;

Q_SIGNALS:
    void sourceChanged();
    void viewportChanged();
    void frameChanged();

private:
    void synchronizeSource();
    void projectFrame();
    void prepareSelection(std::shared_ptr<const SelectionOverlayPresentation::State> state, bool viewChanged);
    void preparePencil(std::shared_ptr<const PencilPathPresentation::State> state, bool viewChanged);

    bool m_haveProjection {};
    bool m_haveGripTint {};
    qulonglong m_sourceSerial {};
    qulonglong m_sourceReads {};
    qulonglong m_projections {};
    qulonglong m_pathProjections {};
    QPointer<PointOverlaySource> m_source;
    QPointer<WaveformViewportModel> m_viewport;
    ViewportGeometry::Bounds m_bounds { 0, 0 };
    ZoomRect m_zoom;
    Color m_gripColour;
    QImage m_grip;
    QPolygonF m_pencilPolygon;
    std::optional<std::array<Vertex2, 4>> m_corners;
    std::shared_ptr<const PointOverlayProduct> m_product;
    std::shared_ptr<const SelectionOverlayPresentation::State> m_state;
    std::shared_ptr<const SelectionOverlayPresentation::Frame> m_frame;
    std::shared_ptr<const PencilPathPresentation::State> m_pencilState;
    std::shared_ptr<const PointOverlayPresentation::Points> m_path;
    std::shared_ptr<const PencilPathPresentation::Frame> m_pencilFrame;
};

}
