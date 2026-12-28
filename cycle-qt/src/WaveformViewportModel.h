#pragma once

#include <functional>
#include <memory>
#include <vector>

#include <QObject>
#include <QPointF>
#include <QPointer>
#include <QRectF>
#include <QSize>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

#include <UI/Presentation/CurvePresentation.h>
#include <UI/Presentation/ViewportPresentation.h>

#include "NumericCurveSource.h"

namespace CycleQt {

struct NumericTick {
    float worldX {};
    float x {};
    juce::String text;
};

// Numeric, owning render products only; no document, engine, topology, or workspace views.
struct WaveformViewportSnapshot {
    std::shared_ptr<const ViewportPresentation::Background> background;
    std::shared_ptr<const ViewportPresentation::Background> foreground;
    std::vector<std::shared_ptr<const CurvePresentation::Product>> curves;
    // Compatibility alias, always curves.front(); there is only one build/draw path.
    std::shared_ptr<const CurvePresentation::Product> curve;
    std::shared_ptr<const std::vector<NumericTick>> ticks;
    ViewportPresentation::Layout layout;
    ViewportGeometry::Bounds bounds { 0, 0 };
    ZoomRect zoom;
    qulonglong revision {};
    int pointCount {};
    bool drawScales { true };
};

class WaveformViewportModel : public QObject {
    Q_OBJECT
    Q_PROPERTY(CycleQt::NumericCurveSource* source READ source WRITE setSource NOTIFY sourceChanged)
    Q_PROPERTY(QRectF plotRect READ plotRect NOTIFY viewportChanged)
    Q_PROPERTY(QRectF horizontalRect READ horizontalRect NOTIFY viewportChanged)
    Q_PROPERTY(QRectF verticalRect READ verticalRect NOTIFY viewportChanged)
    Q_PROPERTY(QRectF zoomRect READ zoomRect NOTIFY viewportChanged)
    Q_PROPERTY(double horizontalPosition READ horizontalPosition NOTIFY viewportChanged)
    Q_PROPERTY(double horizontalSize READ horizontalSize NOTIFY viewportChanged)
    Q_PROPERTY(double verticalPosition READ verticalPosition NOTIFY viewportChanged)
    Q_PROPERTY(double verticalSize READ verticalSize NOTIFY viewportChanged)
    Q_PROPERTY(int pointCount READ pointCount NOTIFY presentationChanged)
    Q_PROPERTY(int curvePointCount READ curvePointCount NOTIFY presentationChanged)
    Q_PROPERTY(qulonglong revision READ revision NOTIFY presentationChanged)
    Q_PROPERTY(qulonglong backgroundBuilds READ backgroundBuilds NOTIFY presentationChanged)
    Q_PROPERTY(qulonglong curveBuilds READ curveBuilds NOTIFY presentationChanged)
    Q_PROPERTY(qulonglong sourceCopies READ sourceCopies NOTIFY presentationChanged)
    Q_PROPERTY(qulonglong decorationBuilds READ decorationBuilds NOTIFY decorationsChanged)
    Q_PROPERTY(QVariantList axisTicks READ axisTicks NOTIFY decorationsChanged)
    Q_PROPERTY(QVariantMap axisTextStyle READ axisTextStyle NOTIFY decorationsChanged)
    Q_PROPERTY(bool drawScales READ drawScales NOTIFY presentationChanged)
    Q_PROPERTY(QString title READ title NOTIFY sourceChanged)
    Q_PROPERTY(QPointF titleOffset READ titleOffset NOTIFY sourceChanged)
    Q_PROPERTY(bool hasForeground READ hasForeground NOTIFY presentationChanged)

public:
    enum class ViewChange { Notifying, DirectNavigation };
    using ViewListener = std::function<void(const WaveformViewportSnapshot&, ViewChange)>;

    explicit WaveformViewportModel(QObject* parent = nullptr);
    ~WaveformViewportModel() override;

    NumericCurveSource* source() const { return m_source.data(); }
    void setSource(NumericCurveSource* source);
    std::shared_ptr<const WaveformViewportSnapshot> snapshot() const { return m_snapshot; }
    const ZoomRect& zoom() const { return m_zoom; }
    void setViewListener(QObject* owner, ViewListener listener);
    void clearViewListener(QObject* owner);
    bool middleZoom(int localX, float previousWorldY, float currentWorldY);

    QRectF plotRect() const;
    QRectF horizontalRect() const;
    QRectF verticalRect() const;
    QRectF zoomRect() const;
    QSize minorGridLineCounts() const;
    double horizontalPosition() const;
    double horizontalSize() const;
    double verticalPosition() const;
    double verticalSize() const;
    int pointCount() const { return m_pointCount; }
    int curvePointCount() const;
    qulonglong revision() const { return m_revision; }
    qulonglong backgroundBuilds() const { return m_backgroundBuilds; }
    qulonglong curveBuilds() const { return m_curveBuilds; }
    qulonglong sourceCopies() const { return m_sourceCopies; }
    qulonglong decorationBuilds() const { return m_decorationBuilds; }
    qulonglong layerCurveBuilds(int index) const;
    qulonglong layerSourceCopies(int index) const;
    QVariantList axisTicks() const { return m_axisTicks; }
    QVariantMap axisTextStyle() const;
    bool drawScales() const { return m_snapshot->drawScales; }
    QString title() const;
    QPointF titleOffset() const;
    bool hasForeground() const { return m_foreground != nullptr; }

    Q_INVOKABLE void setExtent(int width, int height);
    Q_INVOKABLE bool wheel(float deltaY, bool smooth, bool shift, bool vertical, double x, double y);
    // Basic ScrollBar positions are normalized starts, not fractions of the remaining travel.
    Q_INVOKABLE bool setHorizontalStart(double normalizedStart);
    Q_INVOKABLE bool setVerticalStart(double normalizedStart);
    Q_INVOKABLE bool zoomToAttack();
    Q_INVOKABLE bool zoomToFull();
    Q_INVOKABLE bool copyHorizontalZoom(CycleQt::WaveformViewportModel* source);

Q_SIGNALS:
    void sourceChanged();
    void viewportChanged();
    void presentationChanged();
    void curvesChanged();
    void decorationsChanged();

private:
    struct Layer;
    struct Workspace;

    void synchronizeSource(bool resetPresentation = false);
    void synchronizeLayer(Layer& layer, const CurveLayer& next, bool active);
    void copySource(Layer& layer);
    void updateLayout();
    bool applyZoom(ZoomRect zoom, ViewChange viewChange = ViewChange::Notifying);
    void refresh(bool backgroundChanged, bool viewportChanged, bool metadataChanged = false,
                 ViewChange viewChange = ViewChange::Notifying);
    void buildDecorations();
    WaveformViewportSnapshot buildSnapshot(bool rebuildCurves);
    void publishSnapshot(bool viewportChanged, bool curvesChanged, bool decorationsChanged);
    ViewportGeometry::Bounds viewportBounds() const;
    std::shared_ptr<const ViewportPresentation::Background> buildBackground();
    std::shared_ptr<const CurvePresentation::Product> buildCurve(Layer& layer);

    int m_pointCount {};
    qulonglong m_revision {};
    qulonglong m_backgroundBuilds {};
    qulonglong m_curveBuilds {};
    qulonglong m_sourceCopies {};
    qulonglong m_decorationBuilds {};
    QSize m_extent;
    ZoomRect m_zoom;
    // Direct navigation bypasses the original scrollbar notification boundary.
    ZoomRect m_scrollZoom;
    ViewportPresentation::Layout m_layout;
    CurveState m_state;
    CurveMetadata m_metadata;
    CurveViewportPresentation m_presentation;
    QVariantList m_axisTicks;

    QPointer<NumericCurveSource> m_source;
    QPointer<QObject> m_viewListenerOwner;
    ViewListener m_viewListener;
    std::shared_ptr<const ViewportPresentation::Background> m_background;
    std::shared_ptr<const ViewportPresentation::Background> m_foreground;
    std::shared_ptr<const std::vector<NumericTick>> m_ticks;
    std::shared_ptr<const WaveformViewportSnapshot> m_snapshot;
    std::unique_ptr<Workspace> m_workspace;
};

}
