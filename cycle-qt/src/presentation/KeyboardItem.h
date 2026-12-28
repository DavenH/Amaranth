#pragma once

#include <memory>

#include <QImage>
#include <QPointer>
#include <QQuickPaintedItem>

#include "../KeyboardPanelModel.h"

class QHoverEvent;
class QMouseEvent;
class QQuickWindow;
class QWheelEvent;

namespace CycleQt {

class KeyboardItem : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(KeyboardPanelModel* model READ model WRITE setModel NOTIFY modelChanged)

public:
    explicit KeyboardItem(QQuickItem* parent = nullptr);
    ~KeyboardItem() override;

    KeyboardPanelModel* model() const { return m_model.data(); }
    void setModel(KeyboardPanelModel* model);
    void paint(QPainter* painter) override;

Q_SIGNALS:
    void modelChanged();

protected:
    void geometryChange(const QRectF& next, const QRectF& previous) override;
    void hoverEnterEvent(QHoverEvent* event) override;
    void hoverMoveEvent(QHoverEvent* event) override;
    void hoverLeaveEvent(QHoverEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseUngrabEvent() override;
    void wheelEvent(QWheelEvent* event) override;

private:
    void synchronizeSnapshot();
    void resizeModel();
    void cancelPointers();
    void observeWindow(QQuickWindow* window);
    void forward(CycleKeyboardInput::Phase phase, QPointF position, bool rightButton = false);

    QImage m_keys;
    std::shared_ptr<const KeyboardSnapshot> m_snapshot;
    QPointer<KeyboardPanelModel> m_model;
    QPointer<QQuickWindow> m_window;
    QMetaObject::Connection m_windowActive;
    QMetaObject::Connection m_windowVisible;
};

}
