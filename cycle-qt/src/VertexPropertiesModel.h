#pragma once

#include <cstdint>
#include <memory>

#include <QObject>
#include <QString>
#include <QVariantList>

#include "domain/PresetSession.h"

namespace CycleQt {

class VertexPropertiesEditor;

// Projects the focused inspector owner; shared domain facts decide applicability.
class VertexPropertiesModel final :
        public QObject
    ,   private PresetSession::Listener {
    Q_OBJECT
    Q_PROPERTY(QVariantList values READ values NOTIFY valuesChanged)
    Q_PROPERTY(QVariantList specs READ specs NOTIFY valuesChanged)
    Q_PROPERTY(bool editing READ editing NOTIFY valuesChanged)
    Q_PROPERTY(bool valid READ valid NOTIFY valuesChanged)
    Q_PROPERTY(qulonglong gestureToken READ gestureToken NOTIFY valuesChanged)

public:
    explicit VertexPropertiesModel(PresetSession& session, QObject* parent = nullptr);
    ~VertexPropertiesModel() override;

    QVariantList values() const { return m_values; }
    QVariantList specs() const { return m_specs; }
    bool editing() const { return m_editing; }
    bool valid() const { return m_valid; }
    qulonglong gestureToken() const { return m_gestureToken; }

    Q_INVOKABLE qulonglong beginEditToken(int dimension);
    Q_INVOKABLE bool updateValue(qulonglong token, double value);
    Q_INVOKABLE bool commitEdit(qulonglong token);
    Q_INVOKABLE bool cancelEdit(qulonglong token);
    Q_INVOKABLE bool setDiscreteValue(int dimension, double value, bool wheel);
    Q_INVOKABLE QString describe(int dimension, double value) const;

Q_SIGNALS:
    void valuesChanged();

private:
    void sessionChanged(unsigned changes) override;
    void vertexInspectorChanged() override;
    void publish();
    void queuePending();
    bool ownsInput(std::uint64_t token) const;
    bool finish(std::uint64_t token, bool cancel);

    bool m_editing {};
    bool m_valid {};
    bool m_flushQueued {};
    std::uint64_t m_gestureToken {};
    std::uint64_t m_inputToken {};
    QVariantList m_values;
    QVariantList m_specs;
    VertexPropertiesEditor& m_editor;
    std::unique_ptr<PresetSession::Subscription> m_subscription;
};

}
