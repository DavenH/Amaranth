#include <limits>
#include <utility>

#include <QSGGeometryNode>
#include <QSGVertexColorMaterial>

#include "CurveGeometryNode.h"

namespace CycleQt {
namespace {

void setVertex(QSGGeometry::ColoredPoint2D& vertex, float x, float y, const Color& colour, float alpha) {
    const float scale = 255.f * alpha;
    vertex.set(x, y, uchar(qRound(colour.v[0] * scale)), uchar(qRound(colour.v[1] * scale)),
            uchar(qRound(colour.v[2] * scale)), uchar(qRound(255.f * alpha)));
}

class ColouredStrip : public QSGGeometryNode {
public:
    explicit ColouredStrip(unsigned int mode) {
        auto* vertices = new QSGGeometry(QSGGeometry::defaultAttributes_ColoredPoint2D(), 0);
        vertices->setDrawingMode(mode);
        vertices->setLineWidth(1.f);
        vertices->setVertexDataPattern(QSGGeometry::DynamicPattern);
        setGeometry(vertices);
        setFlag(OwnsGeometry);

        auto* colour = new QSGVertexColorMaterial();
        colour->setFlag(QSGMaterial::Blending);
        setMaterial(colour);
        setFlag(OwnsMaterial);
    }
};

}

bool CurveGeometryNode::synchronize(std::shared_ptr<const CurvePresentation::Product> product, const QSizeF& size,
                                    float outlineWidth) {
    setOutlineWidth(outlineWidth);
    if (m_product == product && m_size == size) {
        return false;
    }
    m_product = std::move(product);
    m_size = size;
    const bool valid = m_product != nullptr && m_product->positions.size() >= 2
            && m_product->positions.size() <= size_t(std::numeric_limits<int>::max() / 2);
    if (!valid) {
        clearDrawables();
        return false;
    }
    createDrawables();
    updateVertices();
    return true;
}

void CurveGeometryNode::clearDrawables() {
    delete m_fill;
    delete m_outline;
    m_fill = nullptr;
    m_outline = nullptr;
}

void CurveGeometryNode::createDrawables() {
    // Growing retained zero-vertex drawables with only DirtyGeometry leaves
    // their activation behind existing siblings in Qt's batcher. Publish a
    // structural addition/removal at this boundary so render order is rebuilt.
    if (m_fill == nullptr) {
        m_fill = new ColouredStrip(QSGGeometry::DrawTriangleStrip);
        appendChildNode(m_fill);
        if (m_drawOutline) {
            m_outline = new ColouredStrip(QSGGeometry::DrawLineStrip);
            m_outline->geometry()->setLineWidth(m_outlineWidth);
            appendChildNode(m_outline);
        }
    }
}

void CurveGeometryNode::setOutlineWidth(float width) {
    if (m_outlineWidth == width) {
        return;
    }
    m_outlineWidth = width;
    if (m_outline) {
        m_outline->geometry()->setLineWidth(width);
        m_outline->markDirty(DirtyGeometry);
    }
}

void CurveGeometryNode::updateVertices() {
    const int count = static_cast<int>(m_product->positions.size());
    m_fill->geometry()->allocate(2 * count);
    auto* fillVertices = m_fill->geometry()->vertexDataAsColoredPoint2D();
    QSGGeometry::ColoredPoint2D* outlineVertices = nullptr;
    if (m_outline) {
        m_outline->geometry()->allocate(count);
        outlineVertices = m_outline->geometry()->vertexDataAsColoredPoint2D();
    }
    for (int index = 0; index < count; ++index) {
        const auto& position = m_product->positions[size_t(index)];
        setVertex(fillVertices[2 * index], position.x, position.y, position.c, position.c.alpha());
        setVertex(fillVertices[2 * index + 1], position.x, m_product->baseY, position.c, m_product->baseAlpha);
        if (outlineVertices) {
            setVertex(outlineVertices[index], position.x, position.y, position.c, 1.f);
        }
    }
    m_fill->geometry()->markVertexDataDirty();
    m_fill->markDirty(DirtyGeometry);
    if (m_outline) {
        m_outline->geometry()->markVertexDataDirty();
        m_outline->markDirty(DirtyGeometry);
    }
}

}
