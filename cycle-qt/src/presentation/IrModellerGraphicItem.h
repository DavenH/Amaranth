#pragma once

#include <memory>

#include <QPointer>
#include <QQuickPaintedItem>

#include <UI/Presentation/IrModellerGraphicPresentation.h>

#include "../IrModellerCurveModel.h"
#include "../WaveformViewportModel.h"

namespace CycleQt {

// Backend translation of the shared prepared IR graphic, below the generic curve layers.
class IrModellerGraphicItem : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(CycleQt::IrModellerCurveModel* source READ source WRITE setSource NOTIFY sourceChanged)
    Q_PROPERTY(CycleQt::WaveformViewportModel* viewport READ viewport WRITE setViewport NOTIFY viewportChanged)
    Q_PROPERTY(qulonglong frameBuilds READ frameBuilds NOTIFY frameChanged)
    Q_PROPERTY(qulonglong frameUpdates READ frameUpdates NOTIFY frameChanged)

public:
    explicit IrModellerGraphicItem(QQuickItem* parent = nullptr);
    ~IrModellerGraphicItem() override;

    IrModellerCurveModel* source() const { return m_source.data(); }
    WaveformViewportModel* viewport() const { return m_viewport.data(); }
    // Builds count projections; updates also count clearing a previously published frame.
    qulonglong frameBuilds() const { return m_frameBuilds; }
    qulonglong frameUpdates() const { return m_frameUpdates; }
    std::shared_ptr<const IrModellerGraphicPresentation::Frame> frame() const;
    void setSource(IrModellerCurveModel* source);
    void setViewport(WaveformViewportModel* viewport);
    void paint(QPainter* painter) override;

Q_SIGNALS:
    void sourceChanged();
    void viewportChanged();
    void frameChanged();

private:
    struct ProjectedFrame;

    void synchronizeFrame();

    qulonglong m_frameBuilds {};
    qulonglong m_frameUpdates {};
    ViewportGeometry::Bounds m_bounds { 0, 0 };
    ZoomRect m_zoom;
    QPointer<IrModellerCurveModel> m_source;
    QPointer<WaveformViewportModel> m_viewport;
    std::shared_ptr<const IrModellerGraphicPresentation::Prepared> m_prepared;
    std::shared_ptr<const ProjectedFrame> m_frame;
};

}
