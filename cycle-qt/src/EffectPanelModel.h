#pragma once

#include <functional>
#include <memory>

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>

#include "domain/PresetSession.h"

class EffectParameterState;
class SynthAudioSource;

namespace EffectKnobPresentation {
    struct Spec;
}

namespace CycleQt {

class ParameterEdits;

class EffectPanelModel :
        public QObject
    ,   private PresetSession::Listener {
    Q_OBJECT
    Q_PROPERTY(QVariantList values READ values NOTIFY valuesChanged)
    Q_PROPERTY(bool effectEnabled READ effectEnabled NOTIFY valuesChanged)
    Q_PROPERTY(bool editing READ editing NOTIFY valuesChanged)

public:
    using Presentation = std::function<EffectKnobPresentation::Spec(int index, int width)>;

    // Borrow real owners without imposing one effect's state protocol or caching
    // commands. Command facets report model changes and release locks on return.
    struct OwnerFacet {
        int parameterCount;
        std::function<QVariantList()> values;
        std::function<bool()> isEnabled;
        std::function<bool(int)> resetParameter;
        std::function<bool()> toggleEnabled;
    };

    ~EffectPanelModel() override;

    QVariantList values() const;
    bool effectEnabled() const;
    bool editing() const;
    Q_INVOKABLE bool beginEdit(int index);
    Q_INVOKABLE bool updateValue(double value);
    Q_INVOKABLE bool commitEdit();
    Q_INVOKABLE bool cancelEdit();
    Q_INVOKABLE bool setValue(int index, double value);
    Q_INVOKABLE void resetParameter(int index);
    Q_INVOKABLE void toggleEnabled();
    Q_INVOKABLE QStringList captions(int width) const;
    Q_INVOKABLE QString displayText(int index, double value) const;
    Q_INVOKABLE QString consoleText(int index, double value) const;
    Q_INVOKABLE QString describe(int index, double value) const;

Q_SIGNALS:
    void valuesChanged();

protected:
    // The engine owners and session-owned edit service outlive every projection.
    EffectPanelModel(OwnerFacet owner, PresetSession& session, ParameterEdits& edits,
                     unsigned changeFlag, Presentation presentation, QObject* parent = nullptr);
    EffectPanelModel(EffectParameterState& owner, SynthAudioSource& source, PresetSession& session,
                     ParameterEdits& edits, unsigned changeFlag, Presentation presentation, QObject* parent = nullptr);

private:
    bool isValidIndex(int index) const;
    void sessionChanged(unsigned changes) override;

    const unsigned m_changeFlag;
    const Presentation m_presentation;
    const OwnerFacet m_owner;
    PresetSession& m_session;
    ParameterEdits& m_edits;
    std::unique_ptr<PresetSession::Subscription> m_subscription;
};

}
