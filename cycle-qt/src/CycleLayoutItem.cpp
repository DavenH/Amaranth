#include <QPointer>
#include <QThread>

#include <UI/Presentation/ViewportPresentation.h>

#include "CycleLayoutItem.h"

namespace CycleQt {

CycleLayoutItem::CycleLayoutItem(QQuickItem* parent) : QQuickItem(parent) {
}

void CycleLayoutItem::setModel(LayoutDocumentModel* model) {
    if (m_model == model) {
        return;
    }
    disconnect(m_modelDestruction);
    m_model = model;
    if (model != nullptr) {
        m_modelDestruction = connect(model, &QObject::destroyed, this, [this] {
            m_model = nullptr;
            const QPointer<CycleLayoutItem> alive(this);
            setDocument(nullptr);
            if (alive && m_model.isNull()) {
                Q_EMIT modelChanged();
            }
        });
    }
    const QPointer<CycleLayoutItem> alive(this);
    setDocument(model != nullptr ? model->document() : nullptr);
    if (alive && m_model.data() == model) {
        Q_EMIT modelChanged();
    }
}

void CycleLayoutItem::setDocument(CycleLayoutDocument* document) {
    if (m_document.get() == document && (document != nullptr || m_documentSubscription == nullptr)) {
        return;
    }
    const auto gesture = m_splitterGestureId;
    const auto binding = ++m_bindingGeneration;
    m_documentSubscription.reset();
    m_document = document;
    m_documentGeneration = 0;
    if (document != nullptr) {
        m_state.ratios = document->ratios();
        m_documentSubscription = document->subscribe(*this);
    }
    const bool placed = m_layout.has_value();
    if (placed) {
        m_layout.emplace(CycleLayout::evaluate(int(width()), int(height()), m_state));
        ++m_layoutRevision;
    }
    const QPointer<CycleLayoutItem> alive(this);
    endSplitterDrag(gesture);
    if (alive && binding == m_bindingGeneration && placed) {
        Q_EMIT regionsChanged();
    }
}

void CycleLayoutItem::layoutRatiosChanged(const CycleLayoutDocument::Change& change) {
    if (change.generation <= m_documentGeneration) {
        return;
    }
    m_documentGeneration = change.generation;
    m_state.ratios = change.ratios;
    if (!m_layout) {
        return;
    }
    if (!change.fromRestore) {
        const auto pair = CycleLayout::draggerBinding(change.dragger).pair;
        if (!m_layout->pairs[static_cast<std::size_t>(pair)]) {
            return;
        }
        CycleLayout::reevaluateSubtree(*m_layout, pair, m_state);
        ++m_layoutRevision;
        Q_EMIT regionsChanged();
        return;
    }
    const auto gesture = m_splitterGestureId;
    const auto binding = m_bindingGeneration;
    m_layout.emplace(CycleLayout::evaluate(int(width()), int(height()), m_state));
    ++m_layoutRevision;
    const QPointer<CycleLayoutItem> alive(this);
    endSplitterDrag(gesture);
    if (alive && binding == m_bindingGeneration) {
        Q_EMIT regionsChanged();
    }
}

void CycleLayoutItem::setEnvelopeSurface(bool enabled) {
    if (enabled == envelopeSurface()) {
        return;
    }
    m_state.envelope = enabled ? CycleLayout::Envelope::ThreeD : CycleLayout::Envelope::TwoD;
    const auto gesture = m_splitterGestureId;
    m_layout.emplace(CycleLayout::evaluate(int(width()), int(height()), m_state));
    ++m_layoutRevision;
    const QPointer<CycleLayoutItem> alive(this);
    endSplitterDrag(gesture);
    if (alive) {
        Q_EMIT regionsChanged();
    }
}

bool CycleLayoutItem::selectBottom(int selection) {
    if ((selection != static_cast<int>(CycleLayout::Bottom::Waveform)
            && selection != static_cast<int>(CycleLayout::Bottom::Effects)) || selection == bottomSelection()) {
        return false;
    }

    m_state.bottom = static_cast<CycleLayout::Bottom>(selection);
    contentSelectionChanged(false);
    return true;
}

bool CycleLayoutItem::selectTop(int selection) {
    if ((selection != static_cast<int>(CycleLayout::Top::Spectrum)
            && selection != static_cast<int>(CycleLayout::Top::GuideCurves)) || selection == topSelection()) {
        return false;
    }
    m_state.top = static_cast<CycleLayout::Top>(selection);
    contentSelectionChanged(true);
    return true;
}

void CycleLayoutItem::contentSelectionChanged(bool top) {
    const auto gestureId = m_splitterGestureId;
    m_layout.emplace(CycleLayout::evaluate(int(width()), int(height()), m_state));
    ++m_layoutRevision;

    const QPointer<CycleLayoutItem> retained(this);
    endSplitterDrag(gestureId);
    if (retained != nullptr) {
        if (top) {
            Q_EMIT topSelectionChanged();
        } else {
            Q_EMIT bottomSelectionChanged();
        }
    }
    if (retained != nullptr) {
        Q_EMIT regionsChanged();
    }
}

void CycleLayoutItem::geometryChange(const QRectF& next, const QRectF& previous) {
    QQuickItem::geometryChange(next, previous);
    if (next.size() == previous.size()) {
        return;
    }

    const int width = int(next.width());
    const int height = int(next.height());
    const bool switchedView = m_layout && m_layout->frame.view != CycleLayout::frame(width, height).view;
    const qulonglong gestureId = m_splitterGestureId;
    m_layout.emplace(CycleLayout::evaluate(width, height, m_state));
    ++m_layoutRevision;

    const QPointer<CycleLayoutItem> retained(this);
    if (switchedView) {
        endSplitterDrag(gestureId);
    }
    if (retained != nullptr) {
        Q_EMIT regionsChanged();
    }
}

QRectF CycleLayoutItem::splitterBounds(int id) const {
    if (!m_layout || id < 0 || id >= splitterCount()) {
        return {};
    }
    const auto& bounds = m_layout->draggers[static_cast<std::size_t>(id)];
    return bounds ? QRectF(bounds->x, bounds->y, bounds->width, bounds->height) : QRectF();
}

bool CycleLayoutItem::splitterSideBySide(int id) const {
    if (id < 0 || id >= splitterCount()) {
        return false;
    }
    const auto binding = CycleLayout::draggerBinding(static_cast<CycleLayout::Dragger>(id));
    return CycleLayout::specification(binding.pair, m_state).sideBySide;
}

qulonglong CycleLayoutItem::beginSplitterDrag(int id) {
    if (!hasDocument() || splitterDragging() || !m_layout || id < 0 || id >= splitterCount()
            || !m_layout->draggers[static_cast<std::size_t>(id)]) {
        return 0;
    }

    const auto dragger = static_cast<CycleLayout::Dragger>(id);
    const auto binding = CycleLayout::draggerBinding(dragger);
    const auto split = CycleLayout::specification(binding.pair, m_state);
    const auto* first = bounds(split.first);
    const auto* second = bounds(split.second);
    if (first == nullptr || second == nullptr) {
        return 0;
    }

    const int firstExtent = split.sideBySide ? first->width : first->height;
    const int secondExtent = split.sideBySide ? second->width : second->height;
    if (firstExtent + secondExtent == 0) {
        return 0;
    }

    const qulonglong token = m_nextSplitterGestureId++;
    if (m_nextSplitterGestureId == 0) {
        m_nextSplitterGestureId = 1;
    }
    m_gesture.begin(firstExtent, secondExtent);
    m_dragger = dragger;
    m_splitterGestureId = token;
    Q_EMIT splitterGestureChanged();
    return token;
}

bool CycleLayoutItem::updateSplitterDrag(qulonglong token, int pixelDelta) {
    if (token == 0 || token != m_splitterGestureId || !m_layout
            || !m_layout->draggers[static_cast<std::size_t>(m_dragger)]) {
        return false;
    }

    const float portion = m_gesture.portion(pixelDelta);
    auto* document = m_document.get();
    return document != nullptr && document->setPortion(m_dragger, portion);
}

void CycleLayoutItem::endSplitterDrag(qulonglong token) {
    if (token != 0 && token == m_splitterGestureId) {
        m_splitterGestureId = 0;
        m_dragger = CycleLayout::Dragger::Count;
        Q_EMIT splitterGestureChanged();
    }
}

void CycleLayoutItem::cancelSplitterDrag(qulonglong token) {
    endSplitterDrag(token);
}

const CycleLayout::Evaluation* CycleLayoutItem::evaluation() const {
    Q_ASSERT(QThread::currentThread() == thread());
    return m_layout ? &*m_layout : nullptr;
}

const CycleLayout::Rect* CycleLayoutItem::bounds(CycleLayout::Region region) const {
    if (!m_layout) {
        return nullptr;
    }
    const auto* leaf = std::get_if<CycleLayout::Leaf>(&region);
    const auto& bounds = leaf != nullptr ? m_layout->leaves[static_cast<std::size_t>(*leaf)]
                                       : m_layout->pairs[static_cast<std::size_t>(std::get<CycleLayout::Pair>(region))];
    return bounds ? &*bounds : nullptr;
}

QRectF CycleLayoutItem::region(CycleLayout::Leaf leaf) const {
    const auto* placed = bounds(leaf);
    return placed != nullptr ? QRectF(placed->x, placed->y, placed->width, placed->height) : QRectF();
}

QRectF CycleLayoutItem::bottomTabBounds() const { return region(CycleLayout::Leaf::cv_botTabBounds); }
QRectF CycleLayoutItem::topTabBounds() const { return region(CycleLayout::Leaf::cv_topTabBounds); }
QRectF CycleLayoutItem::guideBounds() const { return region(CycleLayout::Leaf::guideCurvePanel); }
QRectF CycleLayoutItem::guideControlsBounds() const { return region(CycleLayout::Leaf::guideCtrlBounds); }
QRectF CycleLayoutItem::morphBounds() const { return region(CycleLayout::Leaf::modBounds); }
QRectF CycleLayoutItem::waveformBounds() const { return region(CycleLayout::Leaf::waveform2D); }
QRectF CycleLayoutItem::envelopeBounds() const {
    return region(envelopeSurface() ? CycleLayout::Leaf::envelope3D : CycleLayout::Leaf::envelope2D);
}
QRectF CycleLayoutItem::envelopeControlsBounds() const { return region(CycleLayout::Leaf::envCtrlBounds); }
QRectF CycleLayoutItem::spectrogramBounds() const { return region(CycleLayout::Leaf::spectrum3D); }
QRectF CycleLayoutItem::spectrumControlsBounds() const { return region(CycleLayout::Leaf::spectCtrlBounds); }
QRectF CycleLayoutItem::spectrum2DBounds() const { return region(CycleLayout::Leaf::spectrum2D); }
QRectF CycleLayoutItem::waveformSurfaceBounds() const { return region(CycleLayout::Leaf::waveform3D); }
QRectF CycleLayoutItem::playbackBounds() const { return region(CycleLayout::Leaf::playbackBounds); }
QRectF CycleLayoutItem::waveformSurfaceControlsBounds() const { return region(CycleLayout::Leaf::surfCtrlBounds); }

int CycleLayoutItem::graphicPreparationWidth() const {
    const auto outer = region(CycleLayout::Leaf::waveform3D);
    const auto plot = ViewportPresentation::layout(int(outer.width()), int(outer.height()), false, true).plot;
    const int padding = ViewportPresentation::defaultPanelPadding;
    const ViewportGeometry::Bounds bounds { plot.getWidth(), plot.getHeight(), padding, padding, padding };
    // Match Waveform3D::getWindowWidthPixels, including its original no-zoom operation order.
    return qMax(0, int(ViewportGeometry::scaleXNoZoom(1.f, bounds) - ViewportGeometry::scaleXNoZoom(0.f, bounds)));
}
QRectF CycleLayoutItem::oscillatorBounds() const { return region(CycleLayout::Leaf::oscCtrlBounds); }
QRectF CycleLayoutItem::generalControlsBounds() const { return region(CycleLayout::Leaf::genBounds); }
QRectF CycleLayoutItem::propsBounds() const { return region(CycleLayout::Leaf::propsBounds); }
QRectF CycleLayoutItem::delayBounds() const { return region(CycleLayout::Leaf::delayBounds); }
QRectF CycleLayoutItem::reverbBounds() const { return region(CycleLayout::Leaf::reverbBounds); }
QRectF CycleLayoutItem::equalizerBounds() const { return region(CycleLayout::Leaf::eqBounds); }
QRectF CycleLayoutItem::unisonBounds() const { return region(CycleLayout::Leaf::unisonBounds); }
QRectF CycleLayoutItem::keyboardBounds() const { return region(CycleLayout::Leaf::keybBounds); }
QRectF CycleLayoutItem::menuBounds() const { return region(CycleLayout::Leaf::menuBounds); }
QRectF CycleLayoutItem::consoleBounds() const { return region(CycleLayout::Leaf::consBounds); }
QRectF CycleLayoutItem::waveshaperControlsBounds() const { return region(CycleLayout::Leaf::wsCtrlBounds); }
QRectF CycleLayoutItem::waveshaperBounds() const { return region(CycleLayout::Leaf::waveshaperUI); }
QRectF CycleLayoutItem::irModellerControlsBounds() const { return region(CycleLayout::Leaf::tubeCtrlBoundsB); }
QRectF CycleLayoutItem::irModellerBounds() const { return region(CycleLayout::Leaf::irModelUI); }

}
