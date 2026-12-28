#pragma once

#include <atomic>
#include <memory>
#include <vector>

#include <QPointer>
#include <QQuickItem>
#include <QSizeF>

#include "WaveformViewportModel.h"

namespace CycleQt {

class CurveLayerItem;

class WaveformItem : public QQuickItem {
    Q_OBJECT
    Q_PROPERTY(CycleQt::WaveformViewportModel* viewport READ viewport WRITE setViewport NOTIFY viewportChanged)
    Q_PROPERTY(qulonglong revision READ revision NOTIFY snapshotChanged)
    Q_PROPERTY(int pointCount READ pointCount NOTIFY snapshotChanged)
    Q_PROPERTY(bool hovered READ hovered WRITE setHovered NOTIFY hoveredChanged)
    Q_PROPERTY(float outlineWidth READ outlineWidth WRITE setOutlineWidth NOTIFY outlineWidthChanged)
    Q_PROPERTY(qulonglong geometryUploads READ geometryUploads)

public:
    explicit WaveformItem(QQuickItem* parent = nullptr);

    WaveformViewportModel* viewport() const { return m_viewport.data(); }
    qulonglong revision() const;
    int pointCount() const;
    bool hovered() const { return m_hovered; }
    float outlineWidth() const { return m_outlineWidth; }
    void setOutlineWidth(float width);
    // Canvas bindings provide one passive chart hover owner above input overlays;
    // standalone items retain native hover events until this setter is used.
    void setHovered(bool hovered);
    qulonglong geometryUploads() const { return m_geometryUploads->load(std::memory_order_relaxed); }

    // GUI-only native font measurement; only value-owned metrics return to QML.
    void setViewport(WaveformViewportModel* viewport);

Q_SIGNALS:
    void viewportChanged();
    void snapshotChanged();
    void hoveredChanged();
    void outlineWidthChanged();

protected:
    void geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) override;
    void wheelEvent(QWheelEvent* event) override;
    void hoverEnterEvent(QHoverEvent* event) override;
    void hoverLeaveEvent(QHoverEvent* event) override;

private:
    void synchronizeCurve();
    void synchronizeLayers();
    void updateHovered(bool hovered);

    bool m_hovered {};
    float m_outlineWidth { 1.f };
    std::shared_ptr<std::atomic<qulonglong>> m_geometryUploads { std::make_shared<std::atomic<qulonglong>>(0) };
    std::vector<CurveLayerItem*> m_layers;
    QSizeF m_size;
    QPointer<WaveformViewportModel> m_viewport;
    std::shared_ptr<const WaveformViewportSnapshot> m_snapshot;
};

}
