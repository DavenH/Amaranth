#pragma once

#include <memory>

#include <QPointF>
#include <QPointer>
#include <QQuickPaintedItem>
#include <QString>

#include <UI/Presentation/DraggerPresentation.h>

#include "../CycleLayoutItem.h"

class QQuickWindow;

namespace CycleQt {

// Native capture/lifecycle only; CycleLayoutItem owns the original DraggerGesture mapping.
class WorkspaceSplitterItem : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(CycleQt::CycleLayoutItem* model READ model WRITE setModel NOTIFY modelChanged)
    Q_PROPERTY(int splitterId READ splitterId WRITE setSplitterId NOTIFY splitterIdChanged)

public:
    explicit WorkspaceSplitterItem(QQuickItem* parent = nullptr);
    ~WorkspaceSplitterItem() override;

    CycleLayoutItem* model() const { return m_model.data(); }
    int splitterId() const { return m_splitterId; }
    void setModel(CycleLayoutItem* model);
    void setSplitterId(int id);
    void paint(QPainter* painter) override;

Q_SIGNALS:
    void modelChanged();
    void splitterIdChanged();
    void feedback(const QString& text);

protected:
    void geometryChange(const QRectF& next, const QRectF& previous) override;
    void hoverEnterEvent(QHoverEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseUngrabEvent() override { finishDrag(true); }
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void synchronizeModel();
    void refreshFrame();
    void observeWindow(QQuickWindow* window);
    void finishDrag(bool cancelled);
    static void finishGesture(QPointer<CycleLayoutItem> source, qulonglong token, bool cancelled);
    static bool ownsGesture(const QPointer<CycleLayoutItem>& source, qulonglong token) {
        return token != 0 && source != nullptr && source->splitterGestureId() == token;
    }

    bool m_dragging {};
    bool m_acquiring {}; // begin must return before this clears, even if capture was retired.
    bool m_sideBySide {};
    int m_splitterId { -1 };
    qulonglong m_token {};
    QPointF m_pressGlobal;
    std::shared_ptr<const DraggerPresentation::Frame> m_frame;
    QPointer<CycleLayoutItem> m_model;
    QPointer<CycleLayoutItem> m_dragModel;
    QPointer<QQuickWindow> m_window;
};

}
