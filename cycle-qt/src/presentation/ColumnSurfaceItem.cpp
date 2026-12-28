#include <cstring>
#include <limits>

#include <QSGGeometryNode>
#include <QSGMaterial>
#include <QSGMaterialShader>
#include <QThread>

#include "ColumnSurfaceItem.h"

namespace CycleQt {
namespace {

using Product = ColumnSurfacePresentation::Product;

class SurfaceShader final : public QSGMaterialShader {
public:
    SurfaceShader() {
        setShaderFileName(VertexStage, QStringLiteral(":/cycle-native/shaders/columnsurface.vert.qsb"));
        setShaderFileName(FragmentStage, QStringLiteral(":/cycle-native/shaders/columnsurface.frag.qsb"));
    }

    bool updateUniformData(RenderState& state, QSGMaterial*, QSGMaterial* previous) override {
        auto* data = state.uniformData();
        bool changed = false;
        if (state.isMatrixDirty() || previous == nullptr) {
            const auto matrix = state.combinedMatrix();
            std::memcpy(data->data(), matrix.constData(), 64);
            changed = true;
        }
        if (state.isOpacityDirty() || previous == nullptr) {
            const float opacity = state.opacity();
            std::memcpy(data->data() + 64, &opacity, sizeof(opacity));
            changed = true;
        }
        return changed;
    }
};

class SurfaceMaterial final : public QSGMaterial {
public:
    SurfaceMaterial() {
        setFlag(Blending);
    }

    QSGMaterialType* type() const override {
        static QSGMaterialType type;
        return &type;
    }

    QSGMaterialShader* createShader(QSGRendererInterface::RenderMode) const override {
        return new SurfaceShader();
    }
};

int indexCount(const Product& product) {
    const size_t count = product.vertices.size() / 2;
    if (product.vertices.size() % 2 != 0 || count > size_t(std::numeric_limits<int>::max())
            || (product.colourStride != 3 && product.colourStride != 4)
            || product.colours.size() != count * product.colourStride) {
        return 0;
    }
    size_t quads = 0;
    for (const auto& strip : product.strips) {
        if (strip.rows <= 0 || strip.firstVertex > count
                || size_t(strip.rows) + 1 > (count - strip.firstVertex) / 2) {
            return 0;
        }
        quads += size_t(strip.rows);
    }
    return quads <= size_t(std::numeric_limits<int>::max()) / 6 ? int(6 * quads) : 0;
}

void writeVertices(QSGGeometry& geometry, const Product& product) {
    auto* destination = geometry.vertexDataAsColoredPoint2D();
    const int stride = product.colourStride;
    for (int index = 0; index < geometry.vertexCount(); ++index) {
        const auto* colour = product.colours.data() + size_t(index) * stride;
        destination[index].set(product.vertices[2 * size_t(index)], product.vertices[2 * size_t(index) + 1],
                colour[0], colour[1], colour[2], stride == 4 ? colour[3] : 255);
    }
}

void writeIndices(QSGGeometry& geometry, const Product& product) {
    auto* destination = geometry.indexDataAsUInt();
    for (const auto& strip : product.strips) {
        auto first = uint(strip.firstVertex);
        for (int row = 0; row < strip.rows; ++row) {
            // QUAD_STRIP orders each polygon L0,R0,R1,L1, not L0,R0,L1,R1.
            *destination++ = first;
            *destination++ = first + 1;
            *destination++ = first + 3;
            *destination++ = first;
            *destination++ = first + 3;
            *destination++ = first + 2;
            first += 2;
        }
    }
}

class SurfaceNode final : public QSGGeometryNode {
public:
    SurfaceNode() {
        auto* geometry = new QSGGeometry(QSGGeometry::defaultAttributes_ColoredPoint2D(), 0, 0,
                QSGGeometry::UnsignedIntType);
        geometry->setDrawingMode(QSGGeometry::DrawTriangles);
        setGeometry(geometry);
        setFlag(OwnsGeometry);
        setMaterial(new SurfaceMaterial());
        setFlag(OwnsMaterial);
    }

    bool synchronize(std::shared_ptr<const Product> next) {
        if (product == next) {
            return false;
        }
        product = std::move(next);
        const int indices = indexCount(*product);
        geometry()->allocate(indices > 0 ? int(product->vertices.size() / 2) : 0, indices);
        if (indices > 0) {
            writeVertices(*geometry(), *product);
            writeIndices(*geometry(), *product);
        }
        markDirty(DirtyGeometry);
        return true;
    }

private:
    std::shared_ptr<const Product> product;
};

}

ColumnSurfaceItem::ColumnSurfaceItem(QQuickItem* parent) : QQuickItem(parent) {
    setFlag(ItemHasContents);
    setClip(true);
    setAcceptedMouseButtons(Qt::NoButton);
}

void ColumnSurfaceItem::setSource(ColumnSurfaceSource* source) {
    Q_ASSERT(!source || source->thread() == thread());
    if (m_source == source) {
        return;
    }
    if (m_source) {
        disconnect(m_source, nullptr, this, nullptr);
    }
    m_source = source;
    if (m_source) {
        connect(m_source, &ColumnSurfaceSource::columnsChanged, this, &ColumnSurfaceItem::synchronizeSurface);
        connect(m_source, &QObject::destroyed, this, [this] {
            m_source = nullptr;
            const QPointer<ColumnSurfaceItem> alive(this);
            synchronizeSurface();
            if (alive) {
                Q_EMIT sourceChanged();
            }
        });
    }
    const QPointer<ColumnSurfaceItem> alive(this);
    synchronizeSurface();
    if (alive) {
        Q_EMIT sourceChanged();
    }
}

void ColumnSurfaceItem::setViewport(WaveformViewportModel* viewport) {
    Q_ASSERT(!viewport || viewport->thread() == thread());
    if (m_viewport == viewport) {
        return;
    }
    if (m_viewport) {
        disconnect(m_viewport, nullptr, this, nullptr);
    }
    m_viewport = viewport;
    if (m_viewport) {
        connect(m_viewport, &WaveformViewportModel::viewportChanged, this, &ColumnSurfaceItem::synchronizeSurface);
        connect(m_viewport, &QObject::destroyed, this, [this] {
            m_viewport = nullptr;
            const QPointer<ColumnSurfaceItem> alive(this);
            synchronizeSurface();
            if (alive) {
                Q_EMIT viewportChanged();
            }
        });
    }
    const QPointer<ColumnSurfaceItem> alive(this);
    synchronizeSurface();
    if (alive) {
        Q_EMIT viewportChanged();
    }
}

void ColumnSurfaceItem::setSyncObservation(const GraphicPreparationObservation::Handle& observation) {
    Q_ASSERT(QThread::currentThread() == thread());
    m_syncObservation = observation;
}

void ColumnSurfaceItem::synchronizeSurface() {
    Q_ASSERT(QThread::currentThread() == thread());
    const auto serial = ++m_projectionSerial;
    const auto snapshot = m_viewport ? m_viewport->snapshot() : nullptr;
    std::shared_ptr<const Product> next;
    const QPointer<ColumnSurfaceItem> alive(this);
    if (m_source && snapshot && snapshot->bounds.width > 0 && snapshot->bounds.height > 0) {
        ++m_projectionRequests;
        next = m_source->projectSurface(snapshot->bounds, snapshot->zoom);
    }
    if (!alive || serial != m_projectionSerial) {
        return;
    }
    if (m_product != next) {
        m_product = std::move(next);
        update();
    }
    Q_EMIT surfaceChanged();
}

void ColumnSurfaceItem::geometryChange(const QRectF& next, const QRectF& previous) {
    QQuickItem::geometryChange(next, previous);
    if (next.size() != previous.size()) {
        m_size = next.size();
        update();
    }
}

QSGNode* ColumnSurfaceItem::updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData*) {
    const auto observation = m_syncObservation;
    const GraphicPreparationObservation::Span synchronization(observation,
            GraphicPreparationObservation::Phase::ColumnItemSync);
    // Qt blocks the GUI thread during sync. No provider or viewport is read here.
    const auto product = m_product;
    if (!product || product->status != ColumnSurfacePresentation::Status::Ready || product->vertices.empty()
            || m_size.width() <= 0 || m_size.height() <= 0) {
        delete oldNode;
        return nullptr;
    }
    auto* node = static_cast<SurfaceNode*>(oldNode);
    if (!node) {
        node = new SurfaceNode();
    }
    m_geometryUploads.fetch_add(node->synchronize(product) ? 1 : 0, std::memory_order_relaxed);
    return node;
}

}
