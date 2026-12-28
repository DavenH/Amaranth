#pragma once

#include <cstdint>
#include <functional>

#include <QPointF>
#include <QPointer>
#include <QQuickItem>

#include "AuthoredPointInputTarget.h"
#include "MiddleZoomCapture.h"
#include "../PointOverlaySource.h"

namespace CycleQt {

// One toolkit capture lifecycle shared by authored point inputs. Domain actions
// and source-specific keys stay in the typed model and concrete input item.
class AuthoredPointInputItem : public QQuickItem {
    Q_OBJECT
    Q_PROPERTY(CycleQt::WaveformViewportModel* viewport READ viewport WRITE setViewport NOTIFY viewportChanged)
    Q_PROPERTY(bool pressed READ pressed NOTIFY pressedChanged)
    Q_PROPERTY(QPointF pointerPosition READ pointerPosition)

public:
    explicit AuthoredPointInputItem(QQuickItem* parent = nullptr);
    ~AuthoredPointInputItem() override;

    WaveformViewportModel* viewport() const { return m_viewport; }
    bool pressed() const { return m_token != 0 || m_middle.active(); }
    QPointF pointerPosition() const { return m_pointer; }
    void setViewport(WaveformViewportModel* viewport);
    Q_INVOKABLE void hoverAt(qreal x, qreal y, int modifiers);
    Q_INVOKABLE void leave();
    Q_INVOKABLE void cancelInput();

Q_SIGNALS:
    void modelChanged();
    void viewportChanged();
    void pressedChanged();

protected:
    struct CaptureStamp {
        std::uint64_t binding {};
        std::uint64_t capture {};
        qulonglong middle {};
    };

    PointOverlaySource* targetObject() const { return m_target.object; }
    PointOverlaySource* capturedObject() const { return m_captured.object; }
    std::uint64_t capturedToken() const { return m_token; }
    bool middleActive() const { return m_middle.active(); }
    CaptureStamp captureStamp() const;
    bool captureUnchanged(const CaptureStamp& stamp) const;
    void setTarget(PointOverlaySource* source);
    void clearCapture(bool notify = true);
    void discardCapture(const CaptureStamp& stamp);
    bool handleToolKey(QKeyEvent* event, const std::function<bool(int)>& selectTool,
                       const std::function<int()>& currentTool = {});
    bool handleEraseKey(QKeyEvent* event, const std::function<bool()>& eraseSelected);
    bool handleConnectKey(QKeyEvent* event, const std::function<bool()>& connectSelected);
    bool handleExtrudeKey(QKeyEvent* event, const std::function<bool()>& extrudeSelected);

    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void mouseUngrabEvent() override;
    void focusOutEvent(QFocusEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;

private:
    struct Target {
        QPointer<PointOverlaySource> object;
        AuthoredPointInputTarget* input {};

        explicit operator bool() const { return object && input != nullptr; }
    };

    bool handleSelectionCommandKey(QKeyEvent* event, int key, const std::function<bool()>& command);
    void updateCursor();
    void clearViewInput();
    void bindMiddle();
    bool captureCurrent() const;
    bool pressMiddle(QMouseEvent* event, const PointInteractionContext& context, const CaptureStamp& stamp);
    void releaseMiddle(QMouseEvent* event);

    Target m_target;
    Target m_captured;
    QPointer<WaveformViewportModel> m_viewport;
    QPointF m_pointer;
    std::uint64_t m_token {};
    std::uint64_t m_bindingSerial {};
    std::uint64_t m_captureSerial {};
    MiddleZoomCapture m_middle;
};

}
