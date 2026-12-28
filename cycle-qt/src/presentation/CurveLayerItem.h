#pragma once

#include <atomic>
#include <memory>

#include <QQuickItem>
#include <QSizeF>

#include <UI/Presentation/CurvePresentation.h>

namespace CycleQt {

class SmoothLineItem;

// One ordered fill/outline pair. Authored outlines use cached native strokes of
// the projected RGB strip; the original vertex material remains an explicit mode.
class CurveLayerItem : public QQuickItem {
public:
    enum class Outline { Native, Antialiased };
    using UploadCounter = std::shared_ptr<std::atomic<qulonglong>>;

    explicit CurveLayerItem(QQuickItem* parent = nullptr, Outline outline = Outline::Native,
                            UploadCounter uploads = {});
    void publish(std::shared_ptr<const CurvePresentation::Product> product);
    void setOutlineWidth(float width);

protected:
    QSGNode* updatePaintNode(QSGNode* previous, UpdatePaintNodeData*) override;
    void geometryChange(const QRectF& next, const QRectF& previous) override;
    void itemChange(ItemChange change, const ItemChangeData& data) override;

private:
    void prepareOutline();
    void refreshWidth();

    bool m_drawOutline { true };
    float m_outlineWidth { 1.f };
    QSizeF m_size;
    std::shared_ptr<const CurvePresentation::Product> m_product;
    UploadCounter m_uploads;
    SmoothLineItem* m_smooth {};
};

}
