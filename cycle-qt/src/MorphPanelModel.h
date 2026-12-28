#pragma once

#include <array>
#include <cstdint>
#include <memory>

#include <QObject>
#include <QString>
#include <QVariantList>

#include <App/CycleMorphDocument.h>

#include "domain/PresetSession.h"

class CycleEngineBootstrap;

namespace CycleQt {

class MorphPanelModel final :
        public QObject
    ,   private PresetSession::Listener {
    Q_OBJECT
    Q_PROPERTY(double time READ time NOTIFY morphChanged)
    Q_PROPERTY(double red READ red NOTIFY morphChanged)
    Q_PROPERTY(double blue READ blue NOTIFY morphChanged)
    Q_PROPERTY(double pan READ pan WRITE setPan NOTIFY morphChanged)
    Q_PROPERTY(QVariantList depths READ depths NOTIFY morphChanged)
    Q_PROPERTY(QVariantList links READ links NOTIFY policyChanged)
    Q_PROPERTY(QVariantList ranges READ ranges NOTIFY policyChanged)
    Q_PROPERTY(int primaryAxis READ primaryAxis WRITE setPrimaryAxis NOTIFY policyChanged)
    Q_PROPERTY(QString redLabel READ redLabel CONSTANT)
    Q_PROPERTY(QString blueLabel READ blueLabel CONSTANT)
    Q_PROPERTY(QVariantList cubeCorners READ cubeCorners NOTIFY selectionChanged)
    Q_PROPERTY(int selectedCorner READ selectedCorner NOTIFY selectionChanged)
    Q_PROPERTY(bool isEnvelope READ isEnvelope CONSTANT)

public:
    // The engine and its serialized control-thread session outlive this projection.
    explicit MorphPanelModel(CycleEngineBootstrap& engine, PresetSession& session, QObject* parent = nullptr);
    ~MorphPanelModel() override;

    double time() const { return m_state.values[0]; }
    double red() const { return m_state.values[1]; }
    double blue() const { return m_state.values[2]; }
    double pan() const { return m_state.values[3]; }
    QVariantList depths() const;
    QVariantList links() const;
    QVariantList ranges() const;
    int primaryAxis() const;
    QString redLabel() const { return QStringLiteral("Red"); }
    QString blueLabel() const { return QStringLiteral("Blue"); }
    // Native lineVerts order; each triple is [time, red, blue], without display transforms.
    QVariantList cubeCorners() const { return m_cubeCorners; }
    int selectedCorner() const { return m_selectedCorner; }
    bool isEnvelope() const { return false; }

    // Compact axes are Time=0, Red=1, Blue=2 throughout the Qt boundary.
    Q_INVOKABLE void setPosition(int axis, double value);
    Q_INVOKABLE void setDepth(int axis, double value);
    Q_INVOKABLE void setPrimaryAxis(int compact);
    Q_INVOKABLE void toggleLinked(int compact);
    Q_INVOKABLE void toggleRange(int compact);
    Q_INVOKABLE bool handlePolicyKey(int key, int modifiers);
    Q_INVOKABLE bool handleNavigationKey(int key, int modifiers, float waveformSpan);
    Q_INVOKABLE void setPan(double value);
    Q_INVOKABLE QString describe(int axis, double value) const;
    Q_INVOKABLE qulonglong beginDragToken(int axis);
    Q_INVOKABLE bool ownsDragToken(qulonglong token) const;
    Q_INVOKABLE bool updateDrag(qulonglong token, double value);
    Q_INVOKABLE bool finishDragToken(qulonglong token);

Q_SIGNALS:
    void morphChanged();
    void policyChanged();
    void selectionChanged();
    // Pointer-receipt metadata for the shared control scope.
    void valuesChanged();
    // Main composes already accepted primary navigation with the transport.
    void navigationProgressRequested(float position);

private:
    void sessionChanged(unsigned changes) override;
    void morphGestureChanged() override;
    void morphControlChanged() override;
    void vertexInspectorChanged() override;
    bool synchronizeSelection();
    void triggerPosition(int axis, double value);

    int m_selectedCorner { -1 };
    std::uint64_t m_inputToken {};
    std::array<bool, 3> m_controlPending {};
    CycleMorphDocument::Snapshot m_state;
    QVariantList m_cubeCorners;
    CycleMorphDocument& m_owner;
    PresetSession& m_session;
    std::unique_ptr<PresetSession::Subscription> m_subscription;
};

}
