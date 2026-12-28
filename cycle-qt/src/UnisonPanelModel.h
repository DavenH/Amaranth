#pragma once

#include <functional>
#include <memory>

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>

#include "domain/PresetSession.h"

class CycleEngineBootstrap;
class SynthAudioSource;
class Unison;
class UnisonEditorState;

namespace EffectKnobPresentation {
    struct Spec;
}

namespace CycleQt {

// The session owns selection and live scalar capture. Unison edits are persisted
// without undo until the owner supplies an authoritative stable-target history contract.
class UnisonPanelModel final :
        public QObject
    ,   private PresetSession::Listener {
    Q_OBJECT
    Q_PROPERTY(QVariantList values READ values NOTIFY valuesChanged)
    Q_PROPERTY(bool groupMode READ groupMode NOTIFY modeChanged)
    Q_PROPERTY(int selectedVoice READ selectedVoice NOTIFY valuesChanged)
    Q_PROPERTY(int voiceCount READ voiceCount NOTIFY valuesChanged)
    Q_PROPERTY(bool effectEnabled READ effectEnabled NOTIFY valuesChanged)
    Q_PROPERTY(bool editing READ editing NOTIFY editingChanged)
    Q_PROPERTY(QVariantList visibleParameters READ visibleParameters NOTIFY modeChanged)
    Q_PROPERTY(QVariantList knobColors READ knobColors NOTIFY modeChanged)

public:
    UnisonPanelModel(CycleEngineBootstrap& engine, PresetSession& session, QObject* parent = nullptr);
    ~UnisonPanelModel() override;

    QVariantList values() const;
    bool groupMode() const;
    int selectedVoice() const;
    int voiceCount() const;
    bool effectEnabled() const;
    bool editing() const;
    QVariantList visibleParameters() const;
    QVariantList knobColors() const;

    Q_INVOKABLE bool beginEdit(int index);
    Q_INVOKABLE bool updateValue(double value);
    Q_INVOKABLE bool commitEdit();
    Q_INVOKABLE bool cancelEdit();
    Q_INVOKABLE bool setValue(int index, double value);
    Q_INVOKABLE void resetParameter(int index);
    Q_INVOKABLE void toggleEnabled();
    Q_INVOKABLE bool setMode(bool group);
    Q_INVOKABLE bool selectVoice(int index);
    Q_INVOKABLE bool addVoice();
    Q_INVOKABLE bool removeVoice();
    Q_INVOKABLE QStringList captions(int width) const;
    Q_INVOKABLE QString displayText(int index, double value) const;
    Q_INVOKABLE QString consoleText(int index, double value) const;
    Q_INVOKABLE QString describe(int index, double value) const;

Q_SIGNALS:
    void valuesChanged();
    void modeChanged();
    void editingChanged();

private:
    bool applyCommand(const std::function<void()>& command);
    void completeRestoredState();
    void refreshProjection();
    void sessionChanged(unsigned changes) override;
    EffectKnobPresentation::Spec presentation(int index, int width) const;

    bool m_reportedGroup {};
    bool m_reportedEditing {};
    const int m_maxOrder;
    const int m_maxDetune;
    Unison& m_owner;
    SynthAudioSource& m_source;
    PresetSession& m_session;
    UnisonEditorState& m_editor;
    std::unique_ptr<PresetSession::Subscription> m_subscription;
};

}
