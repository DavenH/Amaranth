#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstring>
#include <utility>

// JUCE's GL declarations must precede Qt's optional native texture headers.
#include "ScalarSurfaceItem.h"

#include <QQuickWindow>
#include <QSGGeometryNode>
#include <QSGMaterial>
#include <QSGMaterialShader>
#include <QSGTexture>
#include <QThread>
#include <QtGui/private/qrhi_p.h>

#include "ScalarSurfaceUpload.h"

namespace CycleQt {

QImage ScalarSurfaceUpload::retainHeights(std::shared_ptr<const ScalarSurfacePresentation::Prepared> prepared) {
    if (!prepared || !prepared->isValid()) {
        return {};
    }
    using Owner = std::shared_ptr<const ScalarSurfacePresentation::Prepared>;
    auto cleanupOwner = std::make_unique<Owner>(std::move(prepared));
    const auto& heights = (*cleanupOwner)->heights;
    const QImage image(reinterpret_cast<const uchar*>(heights.packedValues.data()),
            heights.rows, heights.columns, qsizetype(heights.rows) * 4 * qsizetype(sizeof(float)),
            QImage::Format_RGBA32FPx4, [](void* owner) {
                delete static_cast<Owner*>(owner);
            }, cleanupOwner.get());
    if (!image.isNull()) {
        static_cast<void>(cleanupOwner.release());
    }
    return image;
}

struct ScalarSurfaceRenderCounters {
    std::atomic<qulonglong> geometryUploads {};
    std::atomic<qulonglong> textureUploads {};
    std::atomic<qulonglong> heightPreparations {};
    std::atomic<qulonglong> heightValuesPrepared {};
    std::atomic<qulonglong> paletteUploads {};
    std::atomic<qulonglong> textureAllocations {};
    std::atomic<int> textureStatus {};
};

namespace {

using Frame = ScalarSurfacePresentation::Frame;
using Recipe = ScalarSurfacePresentation::Recipe;
using Float4 = std::array<float, 4>;
namespace Observation = GraphicPreparationObservation;

Observation::Handle observedRecipe(const Observation::Handle& setup,
                                   const Recipe& recipe, qulonglong projection) {
    auto result = setup;
    if (result) {
        result.facts.productIdentity = reinterpret_cast<std::uintptr_t>(&recipe);
        result.facts.frameIdentity = 0;
        result.facts.projectionOrdinal = projection;
        result.facts.payloadBytes = std::uint64_t(recipe.columns) * std::uint64_t(recipe.rows) * 4 * sizeof(float);
        result.facts.payloadWidth = recipe.rows;
        result.facts.payloadHeight = recipe.columns;
    }
    return result;
}

bool sameBounds(const ViewportGeometry::Bounds& a, const ViewportGeometry::Bounds& b) {
    return a.width == b.width && a.height == b.height && a.paddingLeft == b.paddingLeft
            && a.paddingRight == b.paddingRight && a.verticalPadding == b.verticalPadding;
}

void unsupported(const std::shared_ptr<ScalarSurfaceRenderCounters>& counters) {
    if (counters->textureStatus.exchange(2, std::memory_order_relaxed) != 2) {
        qWarning("ScalarSurfaceItem requires native RHI RGBA32F sampled textures; no colour fallback is substituted.");
    }
}

// Qt 6.5 exposes native texture commit hooks, but float uploads require QRhi's
// private API. This is storage/lifecycle translation only, never image evaluation.
class SurfaceTexture final : public QSGTexture {
public:
    SurfaceTexture(QRhiTexture::Format format, Filtering filtering,
                   std::shared_ptr<ScalarSurfaceRenderCounters> counters) :
            m_format   (format)
        ,   m_counters (std::move(counters)) {
        setFiltering(filtering);
        setHorizontalWrapMode(ClampToEdge);
        setVerticalWrapMode(ClampToEdge);
    }

    qint64 comparisonKey() const override { return qint64(quintptr(this)); }
    QRhiTexture* rhiTexture() const override { return m_texture.get(); }
    QSize textureSize() const override { return m_size; }
    bool hasAlphaChannel() const override { return true; }
    bool hasMipmaps() const override { return false; }

    bool publish(QRhi* rhi, const QSize& size, QByteArray bytes, const Observation::Handle& observation = {}) {
        if (!reserve(rhi, size)) {
            return false;
        }
        m_bytes = std::move(bytes);
        m_pendingObservation = observation;
        return true;
    }

    bool publishSurface(QRhi* rhi, std::shared_ptr<const Recipe> recipe, const Observation::Handle& observation) {
        if (!reserve(rhi, QSize(recipe->rows, recipe->columns))) {
            return false;
        }
        m_pendingRecipe = std::move(recipe);
        m_pendingObservation = observation;
        return true;
    }

    void commitTextureOperations(QRhi*, QRhiResourceUpdateBatch* updates) override {
        // This render phase follows scenegraph sync. The recipe owns its samples;
        // evaluation never reads a GUI source or borrows the engine's live columns.
        QImage image;
        if (m_pendingRecipe) {
            const auto recipe = std::exchange(m_pendingRecipe, {});
            auto prepared = [&] {
                const Observation::Span evaluation(m_pendingObservation, Observation::Phase::Scalar);
                m_counters->heightPreparations.fetch_add(1, std::memory_order_relaxed);
                return ScalarSurfacePresentation::prepare(recipe->input());
            }();
            Q_ASSERT(prepared.isValid());
            if (!prepared.isValid()) {
                m_pendingObservation = {};
                return;
            }
            m_counters->heightValuesPrepared.fetch_add(
                    qulonglong(recipe->columns) * qulonglong(recipe->rows), std::memory_order_relaxed);
            const Observation::Span retain(m_pendingObservation, Observation::Phase::PayloadRetain);
            image = ScalarSurfaceUpload::retainHeights(
                    std::make_shared<const ScalarSurfacePresentation::Prepared>(std::move(prepared)));
            if (image.isNull()) {
                m_pendingObservation = {};
                return;
            }
        }
        if (image.isNull() && m_bytes.isEmpty()) {
            return;
        }
        const Observation::Span enqueue(m_pendingObservation, Observation::Phase::UploadEnqueue);
        const auto upload = image.isNull() ? QRhiTextureSubresourceUploadDescription(m_bytes)
                                          : QRhiTextureSubresourceUploadDescription(image);
        updates->uploadTexture(m_texture.get(), QRhiTextureUploadDescription { { 0, 0, upload } });
        auto& uploads = m_format == QRhiTexture::RGBA32F ? m_counters->textureUploads : m_counters->paletteUploads;
        uploads.fetch_add(1, std::memory_order_relaxed);
        m_bytes.clear();
        m_pendingObservation = {};
    }

private:
    bool reserve(QRhi* rhi, const QSize& size) {
        if (!m_texture || m_size != size) {
            if (!rhi || !rhi->isTextureFormatSupported(m_format)) {
                unsupported(m_counters);
                return false;
            }
            std::unique_ptr<QRhiTexture> next(rhi->newTexture(m_format, size, 1));
            if (!next->create()) {
                unsupported(m_counters);
                return false;
            }
            m_texture = std::move(next);
            m_size = size;
            m_counters->textureAllocations.fetch_add(1, std::memory_order_relaxed);
        }
        if (m_format == QRhiTexture::RGBA32F) {
            m_counters->textureStatus.store(1, std::memory_order_relaxed);
        }
        return true;
    }

    QRhiTexture::Format m_format;
    QSize m_size;
    QByteArray m_bytes;
    Observation::Handle m_pendingObservation;
    std::shared_ptr<const Recipe> m_pendingRecipe;
    std::unique_ptr<QRhiTexture> m_texture;
    std::shared_ptr<ScalarSurfaceRenderCounters> m_counters;
};

// std140 binding representation of scalarsurface_uniforms.glsl. The shared
// presenter owns all sampling/colour policy; padding here is a Qt shader ABI fact.
struct alignas(16) Uniforms {
    std::array<float, 16> matrix;
    float qtOpacity {};
    std::array<float, 3> qtPadding;
    std::array<Float4, 8> anchors;
    std::array<Float4, 9> signedPalette;
    std::array<Float4, 9> signedPalettePositions;
    std::array<Float4, 3> directionalDetailColours;
    std::array<float, 2> textureStep;
    std::array<float, 2> textureToDomainScale;
    std::array<float, 2> detailBoundaryStart;
    std::array<float, 2> detailBoundaryEnd;
    Float4 hillshadeWeights;
    Float4 obscuranceBiases;
    Float4 lightDirection;
    std::array<float, 23> lighting;
    std::array<int, 5> kinds;
};

static_assert(offsetof(Uniforms, anchors) == 80);
static_assert(offsetof(Uniforms, textureStep) == 544);
static_assert(offsetof(Uniforms, lighting) == 624);
static_assert(sizeof(Uniforms) == 736);

void copyColours(Uniforms& uniforms, const ScalarSurfacePresentation::ColourUniforms& colours) {
    const std::array<std::array<float, 3>, 8> anchors {
        colours.negativeAnchor, colours.neutralAnchor, colours.positiveAnchor, colours.negativePearlTint,
        colours.neutralPearlTint, colours.positivePearlTint, colours.negativeEdgeTint, colours.positiveEdgeTint
    };
    for (size_t index = 0; index < anchors.size(); ++index) {
        std::copy(anchors[index].begin(), anchors[index].end(), uniforms.anchors[index].begin());
    }
    for (size_t index = 0; index < uniforms.signedPalette.size(); ++index) {
        std::copy_n(colours.signedPalette.data() + 3 * index, 3, uniforms.signedPalette[index].begin());
        uniforms.signedPalettePositions[index][0] = colours.signedPalettePositions[index];
    }
    for (size_t index = 0; index < uniforms.directionalDetailColours.size(); ++index) {
        std::copy_n(colours.directionalDetailColours.data() + 3 * index, 3, uniforms.directionalDetailColours[index].begin());
    }
}

Uniforms nativeUniforms(const Frame& frame) {
    Uniforms result {};
    const auto& material = frame.recipe->material;
    copyColours(result, frame.recipe->colours);
    result.textureStep = frame.sampling.textureStep;
    result.textureToDomainScale = frame.sampling.textureToDomainScale;
    result.detailBoundaryStart = frame.sampling.detailBoundaryStart;
    result.detailBoundaryEnd = frame.sampling.detailBoundaryEnd;
    result.hillshadeWeights = material.hillshadeWeights;
    std::copy(material.obscuranceBiases.begin(), material.obscuranceBiases.end(), result.obscuranceBiases.begin());
    result.lightDirection = { material.lightX, material.lightY, material.lightZ, 0.f };
    result.lighting = { frame.sampling.surfaceAspectRatio, material.opacity, material.opacityValueScale,
        material.reliefScale, material.ambientStrength, material.diffuseStrength, material.specularStrength,
        material.pearlTintStrength, material.obscuranceStrength, material.obscuranceScale, material.exposureStrength,
        material.exposureScale, material.exposureBias, material.detailReliefScale, material.embossLimit,
        material.embossStrength, material.detailGradientKnee, material.detailEnergyKnee, material.edgeTintStrength,
        material.neutralAccentWidth, material.shadedSlopeScale, material.shadedHighlightStrength, material.shadedShadowStrength };
    result.kinds = { int(material.palette), int(material.relief), int(material.detailColour),
        material.opacityPower, material.specularPower };
    return result;
}

class SurfaceMaterial;

class SurfaceShader final : public QSGMaterialShader {
public:
    SurfaceShader() {
        setShaderFileName(VertexStage, QStringLiteral(":/cycle-native/shaders/scalarsurface.vert.qsb"));
        setShaderFileName(FragmentStage, QStringLiteral(":/cycle-native/shaders/scalarsurface.frag.qsb"));
    }

    bool updateUniformData(RenderState& state, QSGMaterial* material, QSGMaterial*) override;
    void updateSampledImage(RenderState& state, int binding, QSGTexture** texture,
                            QSGMaterial* material, QSGMaterial*) override;
};

class SurfaceMaterial final : public QSGMaterial {
public:
    explicit SurfaceMaterial(const std::shared_ptr<ScalarSurfaceRenderCounters>& counters) :
            heights (QRhiTexture::RGBA32F, QSGTexture::Linear, counters)
        ,   palette (QRhiTexture::RGBA8, QSGTexture::Nearest, counters) {
        setFlag(Blending);
    }

    QSGMaterialType* type() const override {
        static QSGMaterialType type;
        return &type;
    }

    int compare(const QSGMaterial* other) const override {
        if (this == other) {
            return 0;
        }
        return quintptr(this) < quintptr(other) ? -1 : 1;
    }

    QSGMaterialShader* createShader(QSGRendererInterface::RenderMode) const override {
        return new SurfaceShader();
    }

    bool publish(std::shared_ptr<const Frame> next, QRhi* rhi, const Observation::Handle& observation) {
        const Observation::Span material(observation, Observation::Phase::Material);
        if (!frame || frame->recipe != next->recipe) {
            if (!heights.publishSurface(rhi, next->recipe, observation)) {
                return false;
            }
        }
        if (!palette.rhiTexture()) {
            const auto& data = ScalarSurfacePresentation::palettePixels();
            if (data.rgba.empty() || !palette.publish(rhi, QSize(data.width, data.height),
                    QByteArray(reinterpret_cast<const char*>(data.rgba.data()), qsizetype(data.rgba.size())))) {
                return false;
            }
        }
        frame = std::move(next);
        return true;
    }

    SurfaceTexture heights;
    SurfaceTexture palette;
    std::shared_ptr<const Frame> frame;
};

bool SurfaceShader::updateUniformData(RenderState& state, QSGMaterial* material, QSGMaterial*) {
    const auto* surface = static_cast<SurfaceMaterial*>(material);
    auto uniforms = nativeUniforms(*surface->frame);
    const auto matrix = state.combinedMatrix();
    std::memcpy(uniforms.matrix.data(), matrix.constData(), 64);
    uniforms.qtOpacity = state.opacity();
    Q_ASSERT(state.uniformData()->size() >= qsizetype(sizeof(uniforms)));
    std::memcpy(state.uniformData()->data(), &uniforms, sizeof(uniforms));
    return true;
}

void SurfaceShader::updateSampledImage(RenderState& state, int binding, QSGTexture** texture,
                                       QSGMaterial* material, QSGMaterial*) {
    auto* surface = static_cast<SurfaceMaterial*>(material);
    *texture = binding == 1 ? &surface->heights : &surface->palette;
    (*texture)->commitTextureOperations(state.rhi(), state.resourceUpdateBatch());
}

class SurfaceNode final : public QSGGeometryNode {
public:
    explicit SurfaceNode(std::shared_ptr<ScalarSurfaceRenderCounters> counters) :
            m_counters (std::move(counters)) {
        auto* geometry = new QSGGeometry(QSGGeometry::defaultAttributes_TexturedPoint2D(), 4, 6);
        geometry->setDrawingMode(QSGGeometry::DrawTriangles);
        constexpr std::array<quint16, 6> indices { 0, 1, 2, 0, 2, 3 };
        std::memcpy(geometry->indexDataAsUShort(), indices.data(), sizeof(indices));
        setGeometry(geometry);
        setFlag(OwnsGeometry);
        setMaterial(new SurfaceMaterial(m_counters));
        setFlag(OwnsMaterial);
    }

    bool synchronize(const std::shared_ptr<const Frame>& next, QRhi* rhi, const Observation::Handle& observation) {
        auto* surface = static_cast<SurfaceMaterial*>(material());
        if (surface->frame == next) {
            return true;
        }
        if (!surface->publish(next, rhi, observation)) {
            return false;
        }
        auto* vertices = geometry()->vertexDataAsTexturedPoint2D();
        for (size_t index = 0; index < next->vertices.size(); ++index) {
            const auto& vertex = next->vertices[index];
            vertices[index].set(vertex.x, vertex.y, vertex.u, vertex.v);
        }
        markDirty(DirtyGeometry | DirtyMaterial);
        m_counters->geometryUploads.fetch_add(1, std::memory_order_relaxed);
        return true;
    }

private:
    std::shared_ptr<ScalarSurfaceRenderCounters> m_counters;
};

}

ScalarSurfaceItem::ScalarSurfaceItem(QQuickItem* parent) :
        QQuickItem (parent)
    ,   m_counters (std::make_shared<ScalarSurfaceRenderCounters>()) {
    setFlag(ItemHasContents);
    setClip(true);
    setAcceptedMouseButtons(Qt::NoButton);
}

ScalarSurfaceItem::~ScalarSurfaceItem() = default;

qulonglong ScalarSurfaceItem::geometryUploads() const {
    return m_counters->geometryUploads.load(std::memory_order_relaxed);
}

qulonglong ScalarSurfaceItem::textureUploads() const {
    return m_counters->textureUploads.load(std::memory_order_relaxed);
}

qulonglong ScalarSurfaceItem::heightPreparations() const {
    return m_counters->heightPreparations.load(std::memory_order_relaxed);
}

qulonglong ScalarSurfaceItem::heightValuesPrepared() const {
    return m_counters->heightValuesPrepared.load(std::memory_order_relaxed);
}

qulonglong ScalarSurfaceItem::paletteUploads() const {
    return m_counters->paletteUploads.load(std::memory_order_relaxed);
}

qulonglong ScalarSurfaceItem::textureAllocations() const {
    return m_counters->textureAllocations.load(std::memory_order_relaxed);
}

int ScalarSurfaceItem::textureStatus() const {
    return m_counters->textureStatus.load(std::memory_order_relaxed);
}

void ScalarSurfaceItem::setSource(ScalarSurfaceSource* source) {
    Q_ASSERT(!source || source->thread() == thread());
    if (m_source == source) {
        return;
    }
    if (m_source) {
        disconnect(m_source, nullptr, this, nullptr);
    }
    m_source = source;
    if (source) {
        connect(source, &ScalarSurfaceSource::surfaceChanged, this, &ScalarSurfaceItem::synchronizeSource);
        connect(source, &QObject::destroyed, this, [this] {
            m_source = nullptr;
            const QPointer<ScalarSurfaceItem> alive(this);
            synchronizeSource();
            if (alive) {
                Q_EMIT sourceChanged();
            }
        });
    }
    const QPointer<ScalarSurfaceItem> alive(this);
    synchronizeSource();
    if (alive) {
        Q_EMIT sourceChanged();
    }
}

void ScalarSurfaceItem::setViewport(WaveformViewportModel* viewport) {
    Q_ASSERT(!viewport || viewport->thread() == thread());
    if (m_viewport == viewport) {
        return;
    }
    if (m_viewport) {
        disconnect(m_viewport, nullptr, this, nullptr);
    }
    m_viewport = viewport;
    if (viewport) {
        connect(viewport, &WaveformViewportModel::viewportChanged, this, &ScalarSurfaceItem::projectFrame);
        connect(viewport, &QObject::destroyed, this, [this] {
            m_viewport = nullptr;
            const QPointer<ScalarSurfaceItem> alive(this);
            projectFrame();
            if (alive) {
                Q_EMIT viewportChanged();
            }
        });
    }
    const QPointer<ScalarSurfaceItem> alive(this);
    projectFrame();
    if (alive) {
        Q_EMIT viewportChanged();
    }
}

void ScalarSurfaceItem::synchronizeSource() {
    Q_ASSERT(QThread::currentThread() == thread());
    const auto serial = ++m_sourceSerial;
    const QPointer<ScalarSurfaceItem> alive(this);
    std::shared_ptr<const Recipe> next;
    if (m_source) {
        ++m_sourceReads;
        next = m_source->surfaceRecipe();
    }
    if (!alive || serial != m_sourceSerial) {
        return;
    }
    if (m_recipe == next) {
        Q_EMIT frameChanged();
        return;
    }
    m_recipe = std::move(next);
    projectFrame();
}

void ScalarSurfaceItem::setRenderObservation(const Observation::Handle& observation) {
    Q_ASSERT(QThread::currentThread() == thread());
    m_renderObservation = observation;
    // An attachment observes the next projection, never relabels the retained frame.
    m_frameObservation = {};
}

void ScalarSurfaceItem::projectFrame() {
    Q_ASSERT(QThread::currentThread() == thread());
    const auto snapshot = m_viewport ? m_viewport->snapshot() : nullptr;
    if (!m_recipe || !m_recipe->isValid() || !snapshot
            || snapshot->bounds.width <= 0 || snapshot->bounds.height <= 0) {
        publishFrame(nullptr);
        return;
    }
    if (m_frame && m_frame->recipe == m_recipe && sameBounds(m_projectedBounds, snapshot->bounds)
            && m_projectedZoom == snapshot->zoom) {
        return;
    }
    m_projectedBounds = snapshot->bounds;
    m_projectedZoom = snapshot->zoom;
    ++m_projectionBuilds;
    auto observation = observedRecipe(m_renderObservation, *m_recipe, m_projectionBuilds);
    auto frame = [&] {
        const Observation::Span projection(observation, Observation::Phase::Projection);
        return std::make_shared<const Frame>(ScalarSurfacePresentation::project(m_recipe,
                snapshot->bounds, snapshot->zoom));
    }();
    if (observation) {
        observation.facts.frameIdentity = reinterpret_cast<std::uintptr_t>(frame.get());
    }
    Observation::mark(observation, Observation::Phase::FrameReady);
    m_frameObservation = observation;
    publishFrame(std::move(frame));
}

void ScalarSurfaceItem::publishFrame(std::shared_ptr<const Frame> frame) {
    if (m_frame == frame) {
        return;
    }
    m_frame = std::move(frame);
    if (!m_frame) {
        m_frameObservation = {};
    }
    update();
    Q_EMIT frameChanged();
}

void ScalarSurfaceItem::geometryChange(const QRectF& next, const QRectF& previous) {
    QQuickItem::geometryChange(next, previous);
    if (next.size() != previous.size()) {
        m_size = next.size();
        update();
    }
}

QSGNode* ScalarSurfaceItem::updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData*) {
    // Qt blocks the GUI thread during sync. Only the immutable frame and Qt's own
    // RHI context cross this boundary; no source, viewport, engine or provider reads.
    const auto frame = m_frame;
    if (!frame || !frame->isValid() || m_size.width() <= 0 || m_size.height() <= 0) {
        delete oldNode;
        return nullptr;
    }
    const auto observation = m_frameObservation;
    const Observation::Span synchronization(observation, Observation::Phase::ItemSync);
    auto* host = window();
    auto* rhi = host ? static_cast<QRhi*>(host->rendererInterface()->getResource(host, QSGRendererInterface::RhiResource)) : nullptr;
    if (!rhi) {
        unsupported(m_counters);
        delete oldNode;
        return nullptr;
    }
    auto* node = static_cast<SurfaceNode*>(oldNode);
    if (!node) {
        node = new SurfaceNode(m_counters);
    }
    if (!node->synchronize(frame, rhi, observation)) {
        delete node;
        return nullptr;
    }
    return node;
}

}
