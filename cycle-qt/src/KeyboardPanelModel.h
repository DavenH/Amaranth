#pragma once

#include <atomic>
#include <bitset>
#include <memory>

#include <QObject>
#include <QRectF>
#include <QString>
#include <QTimer>
#include <QVariantList>

#include <App/CycleMorphDocument.h>
#include <UI/Widgets/CycleKeyboardInput.h>

class CycleEngineBootstrap;

namespace CycleQt {

struct KeyboardSnapshot {
    std::shared_ptr<const CycleKeyboardInput::Frame> frame;
    std::bitset<128> down;
    std::bitset<128> hover;
    int audition { 60 };
    int hoveredNote { -1 };
    float lowestVisibleKey { 48.0f };
};

class KeyboardPanelModel final :
        public QObject
    ,   private juce::MidiKeyboardState::Listener
    ,   private CycleMorphDocument::Listener {
    Q_OBJECT
    Q_PROPERTY(QRectF scrollDownRect READ scrollDownRect NOTIFY geometryChanged)
    Q_PROPERTY(QRectF scrollUpRect READ scrollUpRect NOTIFY geometryChanged)
    Q_PROPERTY(bool canScrollDown READ canScrollDown NOTIFY geometryChanged)
    Q_PROPERTY(bool canScrollUp READ canScrollUp NOTIFY geometryChanged)
    Q_PROPERTY(float lowestVisibleKey READ lowestVisibleKey NOTIFY geometryChanged)
    Q_PROPERTY(int auditionKey READ auditionKey NOTIFY stateChanged)
    Q_PROPERTY(int hoveredNote READ hoveredNote NOTIFY stateChanged)
    Q_PROPERTY(QVariantList downNotes READ downNotes NOTIFY stateChanged)

public:
    // One per native frontend. The engine and its real MIDI state outlive this GUI-thread projection.
    explicit KeyboardPanelModel(CycleEngineBootstrap& engine, QObject* parent = nullptr);
    ~KeyboardPanelModel() override;

    // GUI-thread handoff; the immutable numeric product may outlive this model and the engine.
    std::shared_ptr<const KeyboardSnapshot> snapshot() const { return m_snapshot; }
    QRectF scrollDownRect() const;
    QRectF scrollUpRect() const;
    bool canScrollDown() const;
    bool canScrollUp() const;
    float lowestVisibleKey() const { return m_snapshot->lowestVisibleKey; }
    int auditionKey() const { return m_snapshot->audition; }
    int hoveredNote() const { return m_snapshot->hoveredNote; }
    QVariantList downNotes() const;

    Q_INVOKABLE void scrollOctave(int direction);
    Q_INVOKABLE void cancelPointers();
    Q_INVOKABLE QRectF keyRect(int note) const;
    Q_INVOKABLE int noteAt(qreal x, qreal y) const;
    Q_INVOKABLE bool isNoteOn(int note) const;

    void resize(int width, int height);
    void pointer(CycleKeyboardInput::Phase phase, CycleKeyboardInput::Pointer pointer);
    // Already normalized JUCE deltas; only the native event boundary converts wheel units.
    void wheel(float deltaX, float deltaY);

Q_SIGNALS:
    void presentationChanged();
    void geometryChanged();
    void stateChanged();
    void feedback(QString text);

private:
    void handleNoteOn(juce::MidiKeyboardState*, int, int, float) override;
    void handleNoteOff(juce::MidiKeyboardState*, int, int, float) override;
    void morphChanged(const CycleMorphDocument::Change& change) override;
    void pollMidiState();
    bool refreshSnapshot(bool frameChanged);
    void apply(const CycleKeyboardInput::Change& change);

    std::atomic<bool> m_stateDirty { false };

    juce::MidiKeyboardState& m_state;
    CycleKeyboardInput m_input;
    QTimer m_stateTimer;
    std::shared_ptr<const CycleKeyboardInput::Frame> m_frame;
    std::shared_ptr<const KeyboardSnapshot> m_snapshot;
    std::unique_ptr<CycleMorphDocument::Subscription> m_morphSubscription;
};

}
