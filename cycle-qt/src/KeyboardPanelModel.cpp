#include <utility>

#include <QCoreApplication>
#include <QPointer>

#include <App/CycleEngineBootstrap.h>
#include <App/SingletonRepo.h>
#include <Audio/AudioHub.h>
#include <UI/Presentation/MidiKeyboardPresentation.h>

#include "KeyboardPanelModel.h"

namespace CycleQt {
namespace {

QRectF nativeRect(juce::Rectangle<int> rect) {
    return { qreal(rect.getX()), qreal(rect.getY()), qreal(rect.getWidth()), qreal(rect.getHeight()) };
}

QString noteFeedback(int note, int audition) {
    auto text = QString::fromUtf8(MidiKeyboardPresentation::noteName(note).toRawUTF8());
    if (note == audition) {
        text += QStringLiteral(" (audition key)");
    }
    return text;
}

}

KeyboardPanelModel::KeyboardPanelModel(CycleEngineBootstrap& engine, QObject* parent) :
        QObject      (parent)
    ,   m_state      (engine.repository().get<AudioHub>("AudioHub").getKeyboardState())
    ,   m_input      (m_state)
    ,   m_stateTimer (this)
    ,   m_frame      (std::make_shared<const CycleKeyboardInput::Frame>()) {
    setObjectName(QStringLiteral("keyboardPanelModel"));
    m_state.addListener(this);
    refreshSnapshot(false);
    m_morphSubscription = engine.morphDocument().subscribe(*this);
    connect(&m_stateTimer, &QTimer::timeout, this, &KeyboardPanelModel::pollMidiState);
    if (QCoreApplication::instance() != nullptr) {
        m_stateTimer.start(50);
    }
}

KeyboardPanelModel::~KeyboardPanelModel() {
    m_stateTimer.stop();
    m_morphSubscription.reset();
    m_state.removeListener(this);
    m_input.cancelPointers();
}

QRectF KeyboardPanelModel::scrollDownRect() const {
    return nativeRect(m_frame->scrollDown);
}

QRectF KeyboardPanelModel::scrollUpRect() const {
    return nativeRect(m_frame->scrollUp);
}

bool KeyboardPanelModel::canScrollDown() const {
    return m_frame->canScrollDown;
}

bool KeyboardPanelModel::canScrollUp() const {
    return m_frame->canScrollUp;
}

QVariantList KeyboardPanelModel::downNotes() const {
    QVariantList result;
    for (int note = 0; note < 128; ++note) {
        if (m_snapshot->down[size_t(note)]) {
            result.append(note);
        }
    }
    return result;
}

QRectF KeyboardPanelModel::keyRect(int note) const {
    if (note < 0 || note >= 128) {
        return {};
    }
    const auto& rect = m_frame->keys[size_t(note)];
    return { rect.getX(), rect.getY(), rect.getWidth(), rect.getHeight() };
}

int KeyboardPanelModel::noteAt(qreal x, qreal y) const {
    return m_input.hitTest({ float(x), float(y) }).note;
}

bool KeyboardPanelModel::isNoteOn(int note) const {
    return note >= 0 && note < 128 && m_snapshot->down[size_t(note)];
}

void KeyboardPanelModel::resize(int width, int height) {
    auto change = m_input.resize(width, height);
    if (change.frameChanged && width > 0 && height > 0) {
        // MainPanel requests note 36 after each layout; intermediate QML sizes may clamp it.
        change.frameChanged = m_input.setLowestVisibleKey(36.0f).frameChanged || change.frameChanged;
    }
    apply(change);
}

void KeyboardPanelModel::pointer(CycleKeyboardInput::Phase phase, CycleKeyboardInput::Pointer pointer) {
    apply(m_input.pointer(phase, pointer));
}

void KeyboardPanelModel::wheel(float deltaX, float deltaY) {
    apply(m_input.wheel(deltaX, deltaY));
}

void KeyboardPanelModel::scrollOctave(int direction) {
    apply(m_input.scrollOctave(direction));
}

void KeyboardPanelModel::cancelPointers() {
    apply(m_input.cancelPointers());
}

void KeyboardPanelModel::handleNoteOn(juce::MidiKeyboardState*, int, int, float) {
    m_stateDirty.store(true, std::memory_order_relaxed);
}

void KeyboardPanelModel::handleNoteOff(juce::MidiKeyboardState*, int, int, float) {
    m_stateDirty.store(true, std::memory_order_relaxed);
}

void KeyboardPanelModel::morphChanged(const CycleMorphDocument::Change& change) {
    if (!change.fromRestore && !change.quietControl && (change.touched & CycleMorphDocument::Red) != 0) {
        apply(m_input.setAuditionKey(change.snapshot.midiKey()));
    }
}

void KeyboardPanelModel::pollMidiState() {
    if (m_stateDirty.exchange(false, std::memory_order_relaxed)) {
        apply({});
    }
}

bool KeyboardPanelModel::refreshSnapshot(bool frameChanged) {
    if (frameChanged) {
        m_frame = std::make_shared<const CycleKeyboardInput::Frame>(m_input.frame());
    }
    KeyboardSnapshot next;
    next.frame = m_frame;
    next.audition = m_input.auditionKey();
    next.hoveredNote = m_input.hoveredNote();
    next.lowestVisibleKey = m_input.lowestVisibleKey();
    for (int note = 0; note < 128; ++note) {
        next.down.set(size_t(note), m_state.isNoteOnForChannels(0xffff, note));
        next.hover.set(size_t(note), m_input.hovered(note));
    }
    const bool changed = m_snapshot == nullptr || next.down != m_snapshot->down || next.hover != m_snapshot->hover
            || next.audition != m_snapshot->audition || next.hoveredNote != m_snapshot->hoveredNote;
    if (frameChanged || changed) {
        m_snapshot = std::make_shared<const KeyboardSnapshot>(std::move(next));
    }
    return changed;
}

void KeyboardPanelModel::apply(const CycleKeyboardInput::Change& change) {
    const bool state = refreshSnapshot(change.frameChanged);
    const auto noteText = change.feedbackNote.has_value() ? noteFeedback(*change.feedbackNote, auditionKey()) : QString();
    const auto retuneText = change.sampleRetuneNote.has_value()
            ? QStringLiteral("Sample retuning is unavailable in the native host; audition key %1 is retained.")
                    .arg(*change.sampleRetuneNote)
            : QString();

    const QPointer<KeyboardPanelModel> alive(this);
    if (state || change.frameChanged) {
        Q_EMIT presentationChanged();
    }
    if (alive && change.frameChanged) {
        Q_EMIT geometryChanged();
    }
    if (alive && state) {
        Q_EMIT stateChanged();
    }
    if (alive && change.feedbackNote.has_value()) {
        Q_EMIT feedback(noteText);
    }
    if (alive && change.sampleRetuneNote.has_value()) {
        Q_EMIT feedback(retuneText);
    }
}

}
