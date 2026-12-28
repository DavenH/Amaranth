#pragma once

#include <memory>

#include <QObject>
#include <QString>
#include <QVariantList>

#include <App/CycleOscillatorDocument.h>

#include "domain/PresetSession.h"

class CycleEngineBootstrap;

namespace CycleQt {

class ParameterEdits;

class OscillatorPanelModel final :
        public QObject
    ,   private CycleOscillatorDocument::Listener
    ,   private PresetSession::Listener {
    Q_OBJECT
    Q_PROPERTY(QVariantList values READ values NOTIFY valuesChanged)
    Q_PROPERTY(bool editing READ editing NOTIFY editingChanged)

public:
    // The existing engine and session outlive this control-thread projection.
    OscillatorPanelModel(CycleEngineBootstrap& engine, PresetSession& session, QObject* parent = nullptr);
    ~OscillatorPanelModel() override;

    // Normalized display values in Volume, Octave, Duration order.
    QVariantList values() const;
    bool editing() const;
    Q_INVOKABLE bool beginEdit(int index);
    Q_INVOKABLE bool updateValue(double value);
    Q_INVOKABLE bool commitEdit();
    Q_INVOKABLE bool cancelEdit();
    Q_INVOKABLE bool setValue(int index, double value);
    Q_INVOKABLE QVariantList layout(int width, int height) const;
    Q_INVOKABLE QString describe(int index, double value) const;

Q_SIGNALS:
    void valuesChanged();
    void editingChanged();

private:
    void oscillatorChanged(unsigned touched, CycleOscillatorDocument::DisplayDelivery delivery) override;
    void sessionChanged(unsigned changes) override;

    bool m_reportedEditing {};
    CycleOscillatorDocument& m_owner;
    ParameterEdits& m_edits;
    std::unique_ptr<CycleOscillatorDocument::Subscription> m_subscription;
    std::unique_ptr<PresetSession::Subscription> m_sessionSubscription;
};

}
