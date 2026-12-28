#pragma once

#include <QImage>
#include <QQuickPaintedItem>
#include <QSize>

#include <UI/Presentation/CornerResizePresentation.h>

namespace CycleQt {

class CornerResizeItem : public QQuickPaintedItem {
    Q_OBJECT

public:
    explicit CornerResizeItem(QQuickItem* parent = nullptr);
    void paint(QPainter* painter) override;

protected:
    void geometryChange(const QRectF& next, const QRectF& previous) override;
    void itemChange(ItemChange change, const ItemChangeData& value) override;

private:
    void refreshArtwork(qreal devicePixelRatio);

    QSize m_artworkSize;
    qreal m_artworkScale {};
    QImage m_artwork;
};

}
