#pragma once

#include <memory>
#include <optional>

#include <QQuickItem>
#include <QPointer>
#include <QRectF>

#include <UI/Layout/CycleLayout.h>
#include <UI/Layout/DraggerGesture.h>
#include <App/CycleLayoutDocument.h>

#include "LayoutDocumentModel.h"

namespace CycleQt {

// Literal Qt projection of the original shared composition; no second layout policy.
class CycleLayoutItem :
        public QQuickItem
    ,   private CycleLayoutDocument::Listener {
    Q_OBJECT
    Q_PROPERTY(CycleQt::LayoutDocumentModel* model READ model WRITE setModel NOTIFY modelChanged)
    Q_PROPERTY(qulonglong layoutRevision READ layoutRevision NOTIFY regionsChanged)
    Q_PROPERTY(int splitterCount READ splitterCount CONSTANT)
    Q_PROPERTY(bool splitterDragging READ splitterDragging NOTIFY splitterGestureChanged)
    Q_PROPERTY(qulonglong splitterGestureId READ splitterGestureId NOTIFY splitterGestureChanged)
    Q_PROPERTY(int bottomSelection READ bottomSelection NOTIFY bottomSelectionChanged)
    Q_PROPERTY(int topSelection READ topSelection NOTIFY topSelectionChanged)
    Q_PROPERTY(QRectF bottomTabBounds READ bottomTabBounds NOTIFY regionsChanged)
    Q_PROPERTY(QRectF topTabBounds READ topTabBounds NOTIFY regionsChanged)
    Q_PROPERTY(QRectF guideBounds READ guideBounds NOTIFY regionsChanged)
    Q_PROPERTY(QRectF guideControlsBounds READ guideControlsBounds NOTIFY regionsChanged)
    Q_PROPERTY(QRectF morphBounds READ morphBounds NOTIFY regionsChanged)
    Q_PROPERTY(QRectF waveformBounds READ waveformBounds NOTIFY regionsChanged)
    Q_PROPERTY(QRectF envelopeBounds READ envelopeBounds NOTIFY regionsChanged)
    Q_PROPERTY(bool envelopeSurface READ envelopeSurface WRITE setEnvelopeSurface NOTIFY regionsChanged)
    Q_PROPERTY(QRectF envelopeControlsBounds READ envelopeControlsBounds NOTIFY regionsChanged)
    Q_PROPERTY(QRectF spectrogramBounds READ spectrogramBounds NOTIFY regionsChanged)
    Q_PROPERTY(QRectF spectrumControlsBounds READ spectrumControlsBounds NOTIFY regionsChanged)
    Q_PROPERTY(QRectF spectrum2DBounds READ spectrum2DBounds NOTIFY regionsChanged)
    Q_PROPERTY(QRectF waveformSurfaceBounds READ waveformSurfaceBounds NOTIFY regionsChanged)
    Q_PROPERTY(QRectF playbackBounds READ playbackBounds NOTIFY regionsChanged)
    Q_PROPERTY(QRectF waveformSurfaceControlsBounds READ waveformSurfaceControlsBounds NOTIFY regionsChanged)
    Q_PROPERTY(int graphicPreparationWidth READ graphicPreparationWidth NOTIFY regionsChanged)
    Q_PROPERTY(QRectF oscillatorBounds READ oscillatorBounds NOTIFY regionsChanged)
    Q_PROPERTY(QRectF generalControlsBounds READ generalControlsBounds NOTIFY regionsChanged)
    Q_PROPERTY(QRectF propsBounds READ propsBounds NOTIFY regionsChanged)
    Q_PROPERTY(QRectF delayBounds READ delayBounds NOTIFY regionsChanged)
    Q_PROPERTY(QRectF reverbBounds READ reverbBounds NOTIFY regionsChanged)
    Q_PROPERTY(QRectF equalizerBounds READ equalizerBounds NOTIFY regionsChanged)
    Q_PROPERTY(QRectF unisonBounds READ unisonBounds NOTIFY regionsChanged)
    Q_PROPERTY(QRectF keyboardBounds READ keyboardBounds NOTIFY regionsChanged)
    Q_PROPERTY(QRectF menuBounds READ menuBounds NOTIFY regionsChanged)
    Q_PROPERTY(QRectF consoleBounds READ consoleBounds NOTIFY regionsChanged)
    Q_PROPERTY(QRectF waveshaperControlsBounds READ waveshaperControlsBounds NOTIFY regionsChanged)
    Q_PROPERTY(QRectF waveshaperBounds READ waveshaperBounds NOTIFY regionsChanged)
    Q_PROPERTY(QRectF irModellerControlsBounds READ irModellerControlsBounds NOTIFY regionsChanged)
    Q_PROPERTY(QRectF irModellerBounds READ irModellerBounds NOTIFY regionsChanged)

public:
    enum class BottomSelection {
        Waveform = static_cast<int>(CycleLayout::Bottom::Waveform),
        Effects = static_cast<int>(CycleLayout::Bottom::Effects)
    };
    Q_ENUM(BottomSelection)

    enum class TopSelection {
        Spectrum = static_cast<int>(CycleLayout::Top::Spectrum),
        GuideCurves = static_cast<int>(CycleLayout::Top::GuideCurves)
    };
    Q_ENUM(TopSelection)

    explicit CycleLayoutItem(QQuickItem* parent = nullptr);
    LayoutDocumentModel* model() const { return m_model.data(); }
    void setModel(LayoutDocumentModel* model);
    void setDocument(CycleLayoutDocument* document);
    bool hasDocument() const { return m_document.get() != nullptr; }

    qulonglong layoutRevision() const { return m_layoutRevision; }
    int splitterCount() const { return static_cast<int>(CycleLayout::draggerCount); }
    bool splitterDragging() const { return m_splitterGestureId != 0; }
    qulonglong splitterGestureId() const { return m_splitterGestureId; }
    int bottomSelection() const { return static_cast<int>(m_state.bottom); }
    int topSelection() const { return static_cast<int>(m_state.top); }

    bool envelopeSurface() const { return m_state.envelope == CycleLayout::Envelope::ThreeD; }
    void setEnvelopeSurface(bool enabled);

    Q_INVOKABLE bool selectBottom(int selection);
    Q_INVOKABLE bool selectTop(int selection);

    Q_INVOKABLE QRectF splitterBounds(int id) const;
    Q_INVOKABLE bool splitterSideBySide(int id) const;
    // UI gesture identity, not a model revision. Notifications may retire or replace it before begin returns.
    Q_INVOKABLE qulonglong beginSplitterDrag(int id);
    Q_INVOKABLE bool updateSplitterDrag(qulonglong token, int pixelDelta);
    Q_INVOKABLE void endSplitterDrag(qulonglong token);
    Q_INVOKABLE void cancelSplitterDrag(qulonglong token);

    // Borrowed only for synchronous GUI-thread publication, never a render-thread input.
    const CycleLayout::Evaluation* evaluation() const;

    QRectF bottomTabBounds() const;
    QRectF topTabBounds() const;
    QRectF guideBounds() const;
    QRectF guideControlsBounds() const;
    QRectF morphBounds() const;
    QRectF waveformBounds() const;
    QRectF envelopeBounds() const;
    QRectF envelopeControlsBounds() const;
    QRectF spectrogramBounds() const;
    QRectF spectrumControlsBounds() const;
    QRectF spectrum2DBounds() const;
    QRectF waveformSurfaceBounds() const;
    QRectF playbackBounds() const;
    QRectF waveformSurfaceControlsBounds() const;
    int graphicPreparationWidth() const;
    QRectF oscillatorBounds() const;
    QRectF generalControlsBounds() const;
    QRectF propsBounds() const;
    QRectF delayBounds() const;
    QRectF reverbBounds() const;
    QRectF equalizerBounds() const;
    QRectF unisonBounds() const;
    QRectF keyboardBounds() const;
    QRectF menuBounds() const;
    QRectF consoleBounds() const;
    QRectF waveshaperControlsBounds() const;
    QRectF waveshaperBounds() const;
    QRectF irModellerControlsBounds() const;
    QRectF irModellerBounds() const;

Q_SIGNALS:
    void modelChanged();
    void regionsChanged();
    void splitterGestureChanged();
    void bottomSelectionChanged();
    void topSelectionChanged();

protected:
    void geometryChange(const QRectF& next, const QRectF& previous) override;

private:
    void layoutRatiosChanged(const CycleLayoutDocument::Change& change) override;
    void contentSelectionChanged(bool top);
    QRectF region(CycleLayout::Leaf leaf) const;
    const CycleLayout::Rect* bounds(CycleLayout::Region region) const;

    qulonglong m_layoutRevision {};
    qulonglong m_splitterGestureId {};
    qulonglong m_nextSplitterGestureId { 1 };
    CycleLayout::Dragger m_dragger { CycleLayout::Dragger::Count };
    CycleLayout::State m_state;
    QPointer<LayoutDocumentModel> m_model;
    QMetaObject::Connection m_modelDestruction;
    juce::WeakReference<CycleLayoutDocument> m_document;
    std::unique_ptr<CycleLayoutDocument::Subscription> m_documentSubscription;
    std::uint64_t m_documentGeneration {};
    std::uint64_t m_bindingGeneration {};
    DraggerGesture m_gesture;
    std::optional<CycleLayout::Evaluation> m_layout;
};

}
