#pragma once

#include <memory>

#include <QSGNode>
#include <QSizeF>

#include <UI/Presentation/CurvePresentation.h>

class QSGGeometryNode;

namespace CycleQt {

// Render-thread translation of an immutable, already projected curve product.
// Retains the original fill and opaque outline submission without domain policy.
class CurveGeometryNode : public QSGNode {
public:
    explicit CurveGeometryNode(bool drawOutline = true) : m_drawOutline(drawOutline) {}
    bool drawsOutline() const { return m_drawOutline; }

    bool synchronize(std::shared_ptr<const CurvePresentation::Product> product, const QSizeF& size,
                     float outlineWidth = 1.f);

private:
    void clearDrawables();
    void createDrawables();
    void updateVertices();
    void setOutlineWidth(float width);

    const bool m_drawOutline;
    float m_outlineWidth { 1.f };
    QSizeF m_size;
    std::shared_ptr<const CurvePresentation::Product> m_product;
    QSGGeometryNode* m_fill {};
    QSGGeometryNode* m_outline {};
};

}
