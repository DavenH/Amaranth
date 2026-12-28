#include <cmath>
#include <limits>
#include <utility>

#include <Array/ScopedAlloc.h>
#include <UI/Presentation/ViewportNavigation.h>

#include "WaveformViewportModel.h"

namespace CycleQt {
namespace {
    QRectF nativeRect(const juce::Rectangle<int>& rect) {
        return { qreal(rect.getX()), qreal(rect.getY()), qreal(rect.getWidth()), qreal(rect.getHeight()) };
    }
}

struct WaveformViewportModel::Layer {
    CurveLayer input;
    float activity { 1.f };
    int pointCount {};
    bool dirty { true };
    qulonglong copies {};
    qulonglong builds {};
    ScopedAlloc<float> sourceX;
    ScopedAlloc<float> sourceY;
    std::shared_ptr<const CurvePresentation::Product> product;
};

struct WaveformViewportModel::Workspace {
    std::vector<std::unique_ptr<Layer>> layers;
    ScopedAlloc<float> scaledX;
    ScopedAlloc<float> scaledY;
    ScopedAlloc<float> alpha;

    ScopedAlloc<float> verticalMajorStorage { ViewportGeometry::maxMajorLines };
    ScopedAlloc<float> verticalMinorStorage { ViewportGeometry::maxMinorLines + 1 };
    ScopedAlloc<float> horizontalMajorStorage { ViewportGeometry::maxMajorLines };
    ScopedAlloc<float> horizontalMinorStorage { ViewportGeometry::maxMinorLines };
    Buffer<float> verticalMajor { verticalMajorStorage };
    Buffer<float> verticalMinor { verticalMinorStorage };
    Buffer<float> horizontalMajor { horizontalMajorStorage };
    Buffer<float> horizontalMinor { horizontalMinorStorage };

    ViewportGeometry::GridBuffers gridBuffers() {
        return { verticalMajor, verticalMinor, horizontalMajor, horizontalMinor };
    }

    BufferXY prepareCurve(Layer& layer, CurvePresentation::Section section) {
        scaledX.ensureSize(section.size);
        scaledY.ensureSize(section.size);
        alpha.ensureSize(section.size);
        BufferXY scaled { scaledX.withSize(section.size), scaledY.withSize(section.size) };
        auto opacity = alpha.withSize(section.size);
        layer.sourceX.section(section.start, section.size).copyTo(scaled.x);
        layer.sourceY.section(section.start, section.size).copyTo(scaled.y);
        if (layer.input.fillAlpha != nullptr) {
            for (int index = 0; index < section.size; ++index) {
                opacity[index] = (*layer.input.fillAlpha)[size_t(section.start + index)];
            }
            opacity.mul(layer.activity);
        } else {
            const float alpha = layer.input.segments ? layer.input.segments->initialColour.alpha()
                    : layer.input.style.above.alpha();
            CurvePresentation::prepareAlpha(scaled.y, opacity, alpha * layer.activity);
        }
        return scaled;
    }
};

WaveformViewportModel::WaveformViewportModel(QObject* parent) :
        QObject     (parent)
    ,   m_workspace (std::make_unique<Workspace>()) {
    setObjectName(QStringLiteral("waveformViewport"));
    m_workspace->layers.push_back(std::make_unique<Layer>());
    setExtent(0, 0);
}

WaveformViewportModel::~WaveformViewportModel() = default;

QRectF WaveformViewportModel::plotRect() const {
    return nativeRect(m_layout.plot);
}

QRectF WaveformViewportModel::horizontalRect() const {
    return nativeRect(m_layout.horizontal);
}

QRectF WaveformViewportModel::verticalRect() const {
    return nativeRect(m_layout.vertical);
}

QRectF WaveformViewportModel::zoomRect() const {
    return { m_zoom.x, m_zoom.y, m_zoom.w, m_zoom.h };
}

QSize WaveformViewportModel::minorGridLineCounts() const {
    return { m_workspace->verticalMinor.size(), m_workspace->horizontalMinor.size() };
}

double WaveformViewportModel::horizontalPosition() const {
    return (m_scrollZoom.x - m_scrollZoom.xMinimum) / double(m_scrollZoom.xMaximum - m_scrollZoom.xMinimum);
}

double WaveformViewportModel::horizontalSize() const {
    return m_scrollZoom.w / double(m_scrollZoom.xMaximum - m_scrollZoom.xMinimum);
}

double WaveformViewportModel::verticalPosition() const {
    return (m_scrollZoom.y - m_scrollZoom.yMinimum) / double(m_scrollZoom.yMaximum - m_scrollZoom.yMinimum);
}

double WaveformViewportModel::verticalSize() const {
    return m_scrollZoom.h / double(m_scrollZoom.yMaximum - m_scrollZoom.yMinimum);
}

int WaveformViewportModel::curvePointCount() const {
    return static_cast<int>(m_snapshot->curve->positions.size());
}

qulonglong WaveformViewportModel::layerCurveBuilds(int index) const {
    return index >= 0 && size_t(index) < m_workspace->layers.size() ? m_workspace->layers[size_t(index)]->builds : 0;
}

qulonglong WaveformViewportModel::layerSourceCopies(int index) const {
    return index >= 0 && size_t(index) < m_workspace->layers.size() ? m_workspace->layers[size_t(index)]->copies : 0;
}

QVariantMap WaveformViewportModel::axisTextStyle() const {
    const auto text = m_metadata.xAxis ? m_metadata.xAxis->text : AxisTextStyle {};
    return { { "height", text.height }, { "bottomOffset", text.bottomOffset }, { "brightness", text.brightness },
             { "top", text.topOffset.has_value() }, { "topOffset", text.topOffset.value_or(0.f) } };
}

QString WaveformViewportModel::title() const {
    return QString::fromUtf8(m_presentation.title.toRawUTF8());
}

QPointF WaveformViewportModel::titleOffset() const {
    return { m_presentation.nameCorner.x, m_presentation.nameCorner.y };
}

void WaveformViewportModel::setSource(NumericCurveSource* source) {
    if (m_source == source) {
        return;
    }
    if (m_source != nullptr) {
        disconnect(m_source, nullptr, this, nullptr);
    }
    m_source = source;
    if (m_source != nullptr) {
        connect(m_source, &NumericCurveSource::changed, this, [this] { synchronizeSource(); });
        connect(m_source, &QObject::destroyed, this, [this] {
            m_source = nullptr;
            const QPointer<WaveformViewportModel> alive(this);
            synchronizeSource();
            if (alive) {
                Q_EMIT sourceChanged();
            }
        });
    }
    const QPointer<WaveformViewportModel> alive(this);
    synchronizeSource(source != nullptr);
    if (alive) {
        Q_EMIT sourceChanged();
    }
}

void WaveformViewportModel::synchronizeSource(bool resetPresentation) {
    if (resetPresentation) {
        m_presentation = m_source->presentation();
        m_zoom = m_presentation.initialZoom;
        updateLayout();
    }
    const auto layers = m_source != nullptr ? m_source->layers() : std::vector<CurveLayer>(1);
    const auto metadata = m_source != nullptr ? m_source->metadata() : CurveMetadata {};
    m_revision = m_source != nullptr ? m_source->generation() : 0;
    m_state = m_source != nullptr ? m_source->state() : CurveState {};
    const bool metadataChanged = !(m_metadata == metadata);
    const bool gridChanged = !(m_metadata.horizontalGrid == metadata.horizontalGrid);
    const auto previousZoom = m_zoom;
    if (metadata.verticalView && (resetPresentation || metadata.verticalView != m_metadata.verticalView)) {
        m_zoom.y = metadata.verticalView->y;
        m_zoom.h = metadata.verticalView->height;
        ViewportGeometry::constrainZoom(m_zoom);
    }
    const bool changedView = resetPresentation || !(m_zoom == previousZoom);
    m_metadata = metadata;
    auto& cached = m_workspace->layers;
    while (cached.size() < layers.size()) {
        cached.push_back(std::make_unique<Layer>());
    }
    cached.resize(layers.size());
    for (size_t index = 0; index < layers.size(); ++index) {
        synchronizeLayer(*cached[index], layers[index], m_state.active);
    }
    m_pointCount = cached.front()->pointCount;
    refresh(changedView || gridChanged, changedView, metadataChanged);
}

void WaveformViewportModel::synchronizeLayer(Layer& layer, const CurveLayer& next, bool active) {
    const float activity = active ? 1.f : next.style.inactiveAlpha;
    const bool samplesChanged = layer.input.samples != next.samples;
    layer.dirty = layer.dirty || !(layer.input == next) || layer.activity != activity;
    layer.input = next;
    layer.activity = activity;
    if (samplesChanged) {
        copySource(layer);
    }
}

void WaveformViewportModel::copySource(Layer& layer) {
    layer.pointCount = 0;
    const auto& samples = layer.input.samples;
    if (samples == nullptr || samples->points.size() > size_t(std::numeric_limits<int>::max())) {
        return;
    }
    ++m_sourceCopies;
    ++layer.copies;
    layer.pointCount = static_cast<int>(samples->points.size());
    layer.sourceX.ensureSize(layer.pointCount);
    layer.sourceY.ensureSize(layer.pointCount);
    for (int index = 0; index < layer.pointCount; ++index) {
        layer.sourceX[index] = samples->points[size_t(index)].phase;
        layer.sourceY[index] = samples->points[size_t(index)].amplitude;
    }
}

void WaveformViewportModel::setExtent(int width, int height) {
    const QSize extent(qMax(0, width), qMax(0, height));
    if (m_extent == extent) {
        return;
    }
    m_extent = extent;
    updateLayout();
    refresh(true, true);
}

void WaveformViewportModel::updateLayout() {
    m_layout = ViewportPresentation::layout(m_extent.width(), m_extent.height(),
            m_presentation.haveHorizontalScrollbar, m_presentation.haveVerticalScrollbar);
    const juce::Rectangle<int> available(0, 0, m_extent.width(), m_extent.height());
    m_layout.plot = m_layout.plot.getIntersection(available);
    m_layout.horizontal = m_layout.horizontal.getIntersection(available);
    m_layout.vertical = m_layout.vertical.getIntersection(available);
}

ViewportGeometry::Bounds WaveformViewportModel::viewportBounds() const {
    return { m_layout.plot.getWidth(), m_layout.plot.getHeight(),
             m_presentation.paddingLeft, m_presentation.paddingRight, m_presentation.verticalPadding };
}

bool WaveformViewportModel::wheel(float deltaY, bool smooth, bool shift, bool vertical, double x, double y) {
    const auto bounds = viewportBounds();
    if (bounds.width <= 0 || bounds.height <= 0 || !std::isfinite(deltaY)
            || !std::isfinite(x) || !std::isfinite(y)) {
        return false;
    }
    const auto action = ViewportNavigation::wheelAction(deltaY, smooth, shift, vertical);
    const auto axis = action.vertical ? ViewportGeometry::Axis::Vertical : ViewportGeometry::Axis::Horizontal;
    const int mouseX = int(qBound(0.0, x, double(bounds.width)));
    const int mouseY = int(qBound(0.0, y, double(bounds.height)));
    auto zoom = m_zoom;
    switch (action.kind) {
        case ViewportNavigation::WheelKind::None:
            return false;
        case ViewportNavigation::WheelKind::Pan:
            zoom.x = ViewportNavigation::panStart(zoom, action);
            break;
        case ViewportNavigation::WheelKind::ZoomIn:
            ViewportGeometry::zoomIn(zoom, bounds, axis, mouseX, mouseY, action.ratio, m_presentation.zoomAnchors);
            break;
        case ViewportNavigation::WheelKind::ZoomOut:
            ViewportGeometry::zoomOut(zoom, bounds, axis, mouseX, mouseY, action.ratio);
            break;
    }
    return applyZoom(zoom, action.kind == ViewportNavigation::WheelKind::Pan
            ? ViewChange::DirectNavigation : ViewChange::Notifying);
}

bool WaveformViewportModel::setHorizontalStart(double normalizedStart) {
    if (!std::isfinite(normalizedStart)) {
        return false;
    }
    auto zoom = m_zoom;
    zoom.x = zoom.xMinimum + float(qBound(0.0, normalizedStart, 1.0)) * (zoom.xMaximum - zoom.xMinimum);
    return applyZoom(zoom);
}

bool WaveformViewportModel::setVerticalStart(double normalizedStart) {
    if (!std::isfinite(normalizedStart)) {
        return false;
    }
    auto zoom = m_zoom;
    zoom.y = zoom.yMinimum + float(qBound(0.0, normalizedStart, 1.0)) * (zoom.yMaximum - zoom.yMinimum);
    return applyZoom(zoom);
}

bool WaveformViewportModel::copyHorizontalZoom(WaveformViewportModel* source) {
    if (source == nullptr) {
        return false;
    }
    auto zoom = m_zoom;
    zoom.x = source->zoom().x;
    zoom.w = source->zoom().w;
    return applyZoom(zoom);
}

bool WaveformViewportModel::zoomToAttack() {
    auto zoom = m_zoom;
    ViewportGeometry::zoomToAttack(zoom);
    return applyZoom(zoom);
}

bool WaveformViewportModel::zoomToFull() {
    auto zoom = m_zoom;
    ViewportGeometry::zoomToFull(zoom, true, true);
    return applyZoom(zoom);
}

bool WaveformViewportModel::applyZoom(ZoomRect zoom, ViewChange viewChange) {
    ViewportGeometry::constrainZoom(zoom);
    if (zoom == m_zoom) {
        return false;
    }
    m_zoom = zoom;
    refresh(true, true, false, viewChange);
    return true;
}

void WaveformViewportModel::setViewListener(QObject* owner, ViewListener listener) {
    m_viewListenerOwner = owner;
    m_viewListener = std::move(listener);
}

void WaveformViewportModel::clearViewListener(QObject* owner) {
    if (m_viewListenerOwner == owner) {
        m_viewListenerOwner = nullptr;
        m_viewListener = {};
    }
}

bool WaveformViewportModel::middleZoom(int localX, float previousWorldY, float currentWorldY) {
    auto zoom = m_zoom;
    ViewportNavigation::middleZoom(zoom, viewportBounds(), localX, previousWorldY, currentWorldY);
    if (zoom == m_zoom) {
        return false;
    }
    m_zoom = zoom;
    refresh(true, true, false, ViewChange::DirectNavigation);
    return true;
}

std::shared_ptr<const ViewportPresentation::Background> WaveformViewportModel::buildBackground() {
    ++m_backgroundBuilds;
    const auto bounds = viewportBounds();
    m_foreground.reset();
    if (bounds.width <= 0 || bounds.height <= 0) {
        return std::make_shared<const ViewportPresentation::Background>();
    }
    ViewportPresentation::Spec spec;
    spec.bounds = bounds;
    spec.zoom = m_zoom;
    spec.grid = m_presentation.grid;
    spec.paintBounds = { 0, 0, bounds.width, bounds.height };
    spec.xLimits = { m_zoom.xMinimum, m_zoom.xMaximum };
    spec.yLimits = { m_zoom.yMinimum, m_zoom.yMaximum };
    const auto buffers = m_workspace->gridBuffers();
    ViewportGeometry::updateGrid(bounds, m_zoom, spec.grid, buffers, m_metadata.horizontalGrid.has_value());
    if (m_metadata.horizontalGrid) {
        ViewportGeometry::setHorizontalGrid(buffers, *m_metadata.horizontalGrid);
    }
    auto background = ViewportPresentation::background(spec, buffers);
    if (m_presentation.layers != nullptr) {
        auto layers = m_presentation.layers(bounds, m_zoom, spec.grid);
        background.overlays = std::move(layers.underlayFills);
        background.lines.insert(background.lines.end(), layers.underlayLines.begin(), layers.underlayLines.end());
        if (!layers.foreground.fills.empty() || !layers.foreground.lines.empty()
                || !layers.foreground.overlays.empty()) {
            m_foreground = std::make_shared<const ViewportPresentation::Background>(std::move(layers.foreground));
        }
    }
    return std::make_shared<const ViewportPresentation::Background>(std::move(background));
}

std::shared_ptr<const CurvePresentation::Product> WaveformViewportModel::buildCurve(Layer& layer) {
    ++m_curveBuilds;
    ++layer.builds;
    const auto bounds = viewportBounds();
    if (layer.pointCount == 0 || bounds.width <= 0 || bounds.height <= 0) {
        return std::make_shared<const CurvePresentation::Product>();
    }
    const auto& input = layer.input;
    const auto section = input.section ? *input.section : CurvePresentation::sourceSection(layer.sourceX.withSize(layer.pointCount),
            { m_zoom.xMinimum, m_zoom.xMaximum }, input.samples->zeroIndex, input.samples->oneIndex);
    if (section.start < 0 || section.size <= 0 || section.start > layer.pointCount
            || section.size > layer.pointCount - section.start
            || (input.fillAlpha != nullptr && input.fillAlpha->size() != size_t(layer.pointCount))) {
        return std::make_shared<const CurvePresentation::Product>();
    }
    auto scaled = m_workspace->prepareCurve(layer, section);
    const auto alpha = m_workspace->alpha.withSize(section.size);
    ViewportGeometry::scaleX(scaled.x, bounds, m_zoom);
    ViewportGeometry::scaleY(scaled.y, bounds, m_zoom);
    const auto& style = input.style;
    const float baseY = ViewportGeometry::scaleY(style.bipolar ? 0.5f : 0.f, bounds, m_zoom);
    if (input.segments) {
        const auto segments = CurvePresentation::scaleSegments(*input.segments, bounds, m_zoom, layer.activity);
        return std::make_shared<const CurvePresentation::Product>(
                CurvePresentation::segmentedCurve(scaled, alpha, baseY, style.bipolar, segments));
    }
    return std::make_shared<const CurvePresentation::Product>(CurvePresentation::colouredCurve(
            scaled, alpha, bounds.width, baseY, style.bipolar,
            style.above.withAlpha(style.above.alpha() * layer.activity),
            style.below.withAlpha(style.below.alpha() * layer.activity)));
}

void WaveformViewportModel::buildDecorations() {
    ++m_decorationBuilds;
    std::vector<NumericTick> ticks;
    m_axisTicks.clear();
    const auto bounds = viewportBounds();
    if (m_metadata.xAxis && m_metadata.xAxis->format != nullptr && bounds.width > 0 && bounds.height > 0) {
        const auto& axis = *m_metadata.xAxis;
        for (const float worldX : m_workspace->verticalMajor) {
            if (axis.visibleDomain && !axis.visibleDomain->contains(worldX)) {
                continue;
            }
            const auto text = axis.format(worldX * axis.multiplier, axis.extent);
            if (text.isEmpty()) {
                continue;
            }
            const float x = ViewportGeometry::scaleX(worldX, bounds, m_zoom);
            ticks.push_back({ worldX, x, text });
            m_axisTicks.append(QVariantMap { { "x", x }, { "text", QString::fromUtf8(text.toRawUTF8()) } });
        }
    }
    m_ticks = std::make_shared<const std::vector<NumericTick>>(std::move(ticks));
}

void WaveformViewportModel::refresh(bool backgroundChanged, bool changedViewport, bool metadataChanged,
                                     ViewChange viewChange) {
    if (changedViewport && viewChange == ViewChange::Notifying) {
        m_scrollZoom = m_zoom;
    }
    if (backgroundChanged) {
        m_background = buildBackground();
    }
    if (backgroundChanged || metadataChanged || m_ticks == nullptr) {
        buildDecorations();
    }
    auto next = buildSnapshot(changedViewport);
    const bool curvesChanged = m_snapshot == nullptr || next.curves != m_snapshot->curves;
    const bool decorationsChanged = m_snapshot == nullptr || next.ticks != m_snapshot->ticks;
    m_snapshot = std::make_shared<const WaveformViewportSnapshot>(std::move(next));
    const auto installed = m_snapshot;
    const QPointer<WaveformViewportModel> alive(this);
    const auto listener = m_viewListener;
    if (changedViewport && m_viewListenerOwner && listener) {
        listener(*installed, viewChange);
    }
    if (!alive || m_snapshot != installed) {
        return;
    }
    publishSnapshot(changedViewport, curvesChanged, decorationsChanged);
}

WaveformViewportSnapshot WaveformViewportModel::buildSnapshot(bool rebuildCurves) {
    WaveformViewportSnapshot next;
    next.background = m_background;
    next.foreground = m_foreground;
    for (auto& layer : m_workspace->layers) {
        if (rebuildCurves || layer->dirty) {
            layer->product = buildCurve(*layer);
            layer->dirty = false;
        }
        next.curves.push_back(layer->product);
    }
    next.curve = next.curves.front();
    next.ticks = m_ticks;
    next.layout = m_layout;
    next.bounds = viewportBounds();
    next.zoom = m_zoom;
    next.revision = m_revision;
    next.pointCount = m_pointCount;
    next.drawScales = m_state.drawScales;
    return next;
}

void WaveformViewportModel::publishSnapshot(bool changedViewport, bool changedCurves, bool changedDecorations) {
    const QPointer<WaveformViewportModel> alive(this);
    const auto installed = m_snapshot;
    Q_EMIT presentationChanged();
    if (alive && m_snapshot == installed && changedCurves) {
        Q_EMIT curvesChanged();
    }
    if (alive && m_snapshot == installed && changedDecorations) {
        Q_EMIT decorationsChanged();
    }
    if (alive && m_snapshot == installed && changedViewport) {
        Q_EMIT viewportChanged();
    }
}

}
