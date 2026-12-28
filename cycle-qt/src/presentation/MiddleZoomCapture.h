#pragma once

#include <functional>
#include <memory>
#include <optional>

#include <QPointer>

#include "../WaveformViewportModel.h"
#include "../domain/PointInteractionContext.h"

namespace CycleQt {

class AuthoredPointInputTarget;

// View-only native capture and the original owner-before-repaint cache callback.
// It never acquires, commits or cancels a semantic edit token.
class MiddleZoomCapture final {
public:
    ~MiddleZoomCapture();

    void bind(QObject* owner, QObject* model, AuthoredPointInputTarget* target, WaveformViewportModel* viewport);
    bool begin(QObject* owner, QObject* model, AuthoredPointInputTarget* target, WaveformViewportModel* viewport,
               const PointInteractionContext& context);

    bool active() const { return m_capture != nullptr; }
    qulonglong serial() const { return m_serial; }
    bool current() const;
    bool update(const PointInteractionContext& context);
    void finish();

private:
    using Install = std::function<void(Vertex2)>;
    using Update = std::function<bool(const PointInteractionContext&, const Install&)>;
    struct Capture;

    bool start(QObject* owner, WaveformViewportModel* viewport, float previousWorldY,
               std::function<bool()> valid, Update update);
    void setListener(QObject* owner, WaveformViewportModel* viewport, WaveformViewportModel::ViewListener listener);

    QPointer<QObject> m_listenerOwner;
    QPointer<WaveformViewportModel> m_listenerViewport;
    std::shared_ptr<Capture> m_capture;
    qulonglong m_serial {};
};

}
