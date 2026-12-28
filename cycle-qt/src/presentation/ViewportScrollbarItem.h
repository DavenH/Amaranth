#pragma once

#include <memory>

#include <QQuickPaintedItem>

#include <UI/Presentation/ScrollbarPresentation.h>

namespace CycleQt {

class ViewportScrollbarItem : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(bool vertical READ vertical WRITE setVertical NOTIFY frameChanged)
    Q_PROPERTY(double position READ thumbPosition WRITE setThumbPosition NOTIFY frameChanged)
    Q_PROPERTY(double size READ thumbSize WRITE setThumbSize NOTIFY frameChanged)

public:
    explicit ViewportScrollbarItem(QQuickItem* parent = nullptr);

    bool vertical() const { return m_vertical; }
    double thumbPosition() const { return m_thumbPosition; }
    double thumbSize() const { return m_thumbSize; }
    void setVertical(bool vertical);
    void setThumbPosition(double position);
    void setThumbSize(double size);
    void paint(QPainter* painter) override;

Q_SIGNALS:
    void frameChanged();

protected:
    void geometryChange(const QRectF& next, const QRectF& previous) override;

private:
    void refreshFrame();

    bool m_vertical {};
    double m_thumbPosition {};
    double m_thumbSize { 1.0 };
    std::shared_ptr<const ScrollbarPresentation::Frame> m_frame;
};

}
