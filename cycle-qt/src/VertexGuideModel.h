#pragma once

#include <cstdint>
#include <memory>

#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

#include "domain/PresetSession.h"

namespace CycleQt {

class VertexGuideEdits;

class VertexGuideModel final :
        public QObject
    ,   private PresetSession::Listener {
    Q_OBJECT
    Q_PROPERTY(QVariantList gains READ gains NOTIFY valuesChanged)
    Q_PROPERTY(QVariantList specs READ specs NOTIFY valuesChanged)
    Q_PROPERTY(QString componentCaption READ componentCaption NOTIFY valuesChanged)
    Q_PROPERTY(bool editing READ editing NOTIFY valuesChanged)
    Q_PROPERTY(bool valid READ valid NOTIFY valuesChanged)
    Q_PROPERTY(qulonglong gestureToken READ gestureToken NOTIFY valuesChanged)

public:
    explicit VertexGuideModel(PresetSession& session, QObject* parent = nullptr);
    ~VertexGuideModel() override;

    QVariantList gains() const { return m_gains; }
    QVariantList specs() const { return m_specs; }
    QString componentCaption() const { return m_componentCaption; }
    bool editing() const { return m_editing; }
    bool valid() const { return m_valid; }
    qulonglong gestureToken() const { return m_gestureToken; }
    Q_INVOKABLE QVariantMap openMenu(int dimension, int standardHeight);
    Q_INVOKABLE bool choose(const QString& token, int index);
    Q_INVOKABLE bool closeMenu(const QString& token);
    Q_INVOKABLE qulonglong beginGainToken(int dimension);
    Q_INVOKABLE bool updateGain(qulonglong token, double value);
    Q_INVOKABLE bool finishGain(qulonglong token);
    Q_INVOKABLE bool cancelGain(qulonglong token);
    Q_INVOKABLE bool setDiscreteGain(int dimension, double value, bool wheel);
    Q_INVOKABLE QString describeGain(int dimension, double value, bool withHint = true) const;

Q_SIGNALS:
    void valuesChanged();
    void menuInvalidated(const QString& token);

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
    std::uint64_t m_menuToken {};
    QVariantList m_gains;
    QVariantList m_specs;
    QString m_componentCaption;
    VertexGuideEdits& m_editor;
    std::unique_ptr<PresetSession::Subscription> m_subscription;
};

}
