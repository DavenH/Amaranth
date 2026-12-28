#include "MiddleZoomCapture.h"
#include "AuthoredPointInputTarget.h"

namespace CycleQt {

struct MiddleZoomCapture::Capture {
    QPointer<QObject> owner;
    QPointer<WaveformViewportModel> viewport;
    QPointer<NumericCurveSource> source;
    float previousWorldY {};
    std::function<bool()> valid;
    Update update;

    bool current() const {
        return owner && viewport && source && viewport->source() == source && valid && valid();
    }
};

MiddleZoomCapture::~MiddleZoomCapture() {
    if (m_listenerViewport) {
        m_listenerViewport->clearViewListener(m_listenerOwner);
    }
}

void MiddleZoomCapture::bind(QObject* owner, QObject* model, AuthoredPointInputTarget* target,
                              WaveformViewportModel* viewport) {
    const QPointer<QObject> source(model);
    const QPointer<WaveformViewportModel> viewOwner(viewport);
    const QPointer<NumericCurveSource> curve(source && target ? target->curveSource() : nullptr);
    setListener(owner, viewport, source && target ? WaveformViewportModel::ViewListener(
            [source, target, viewOwner, curve](const WaveformViewportSnapshot& view, WaveformViewportModel::ViewChange change) {
        if (!source || !viewOwner || !curve || viewOwner->source() != curve) {
            return;
        }
        PointInteractionContext context;
        context.bounds = view.bounds;
        context.zoom = view.zoom;
        if (change == WaveformViewportModel::ViewChange::DirectNavigation) {
            target->directViewChanged(context);
        } else {
            target->notifyingViewChanged(context);
        }
    }) : WaveformViewportModel::ViewListener {});
}

bool MiddleZoomCapture::begin(QObject* owner, QObject* model, AuthoredPointInputTarget* target,
                               WaveformViewportModel* viewport, const PointInteractionContext& context) {
    const QPointer<QObject> alive(owner);
    const QPointer<QObject> source(model);
    const QPointer<WaveformViewportModel> viewOwner(viewport);
    if (!source || !target || !viewOwner || viewOwner->source() != target->curveSource()) {
        return false;
    }
    const auto serial = m_serial;
    const auto capture = target->captureView(context);
    if (!alive || !source || !viewOwner || !capture || serial != m_serial
            || viewOwner->source() != target->curveSource()) {
        return false;
    }
    const auto captured = capture->first;
    return start(owner, viewOwner, capture->second.y,
            [source, target, captured] { return source && target->viewTargetCurrent(captured); },
            [source, target, captured](const PointInteractionContext& pointer, const Install& install) {
        return source && target->updateView(pointer, captured, install);
    });
}

void MiddleZoomCapture::setListener(QObject* owner, WaveformViewportModel* viewport,
                                    WaveformViewportModel::ViewListener listener) {
    if (m_listenerViewport) {
        m_listenerViewport->clearViewListener(m_listenerOwner);
    }
    m_listenerOwner = owner;
    m_listenerViewport = viewport;
    if (viewport && listener) {
        viewport->setViewListener(owner, std::move(listener));
    }
}

bool MiddleZoomCapture::start(QObject* owner, WaveformViewportModel* viewport, float previousWorldY,
                              std::function<bool()> valid, Update update) {
    auto captured = std::make_shared<Capture>(Capture { owner, viewport, viewport ? viewport->source() : nullptr, previousWorldY,
                                                        std::move(valid), std::move(update) });
    if (!captured->current()) {
        return false;
    }
    m_capture = std::move(captured);
    ++m_serial;
    return true;
}

bool MiddleZoomCapture::current() const {
    return m_capture && m_capture->current();
}

bool MiddleZoomCapture::update(const PointInteractionContext& context) {
    const auto captured = m_capture;
    if (!captured || !captured->current()) {
        return false;
    }
    const int localX = juce::roundToInt(context.pointer.localPosition.x);
    return captured->update(context, [captured, localX](Vertex2 world) {
        if (captured->current()) {
            const float previous = captured->previousWorldY;
            captured->previousWorldY = world.y;
            captured->viewport->middleZoom(localX, previous, world.y);
        }
    });
}

void MiddleZoomCapture::finish() {
    m_capture.reset();
    ++m_serial;
}

}
