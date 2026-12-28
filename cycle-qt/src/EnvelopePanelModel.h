#pragma once

#include <functional>
#include <memory>

#include <QObject>
#include <QVariantList>

#include <App/EnvelopeEditorState.h>
#include <App/MeshLibrary.h>

#include "domain/PresetSession.h"

class CycleEngineBootstrap;

namespace CycleQt {

// Qt projections/command translation only. The shared owner decides eligibility,
// selection, configuration and Scratch membership; no borrowed topology enters QML.
class EnvelopePanelModel final :
        public QObject
    ,   private PresetSession::Listener
    ,   private MeshLibrary::Listener {
    Q_OBJECT
    Q_PROPERTY(int group READ group NOTIFY changed)
    Q_PROPERTY(int groupIndex READ groupIndex NOTIFY changed)
    Q_PROPERTY(QVariantList groups READ groups NOTIFY groupsChanged)
    Q_PROPERTY(qulonglong activityLayerVisits READ activityLayerVisits NOTIFY groupsChanged)
    Q_PROPERTY(int layerIndex READ layerIndex NOTIFY changed)
    Q_PROPERTY(int layerCount READ layerCount NOTIFY changed)
    Q_PROPERTY(bool envelopeActive READ envelopeActive NOTIFY changed)
    Q_PROPERTY(bool enableAvailable READ enableAvailable NOTIFY changed)
    Q_PROPERTY(bool configurable READ configurable NOTIFY changed)
    Q_PROPERTY(bool configurationActive READ configurationActive NOTIFY changed)
    Q_PROPERTY(bool canMutateLayers READ canMutateLayers NOTIFY changed)
    Q_PROPERTY(QVariantList configurationItems READ configurationItems NOTIFY changed)

public:
    EnvelopePanelModel(CycleEngineBootstrap& engine, PresetSession& session, QObject* parent = nullptr);
    ~EnvelopePanelModel() override;

    int group() const { return m_editor.currentGroup(); }
    int groupIndex() const { return m_editor.groupIndex(); }
    int layerIndex() const { return m_editor.currentLayer(); }
    int layerCount() const { return m_editor.layerCount(); }
    bool envelopeActive() const { return m_editor.enabled(); }
    bool enableAvailable() const { return m_editor.enableAvailable(); }
    bool configurable() const { return m_editor.configurable(); }
    bool configurationActive() const { return m_editor.configurationActive(); }
    bool canMutateLayers() const { return m_editor.canMutateLayers(); }
    QVariantList groups() const { return m_groups; }
    qulonglong activityLayerVisits() const { return m_activityLayerVisits; }
    QVariantList configurationItems();
    EnvelopeEditorState::Target selectorContext() const { return m_editor.target(); }
    EnvelopeEditorState::Target selectorTarget(const EnvelopeEditorState::Target& context, int index) const;
    bool selectLayer(const EnvelopeEditorState::Target& context, const EnvelopeEditorState::Target& destination);

    Q_INVOKABLE bool selectGroup(int group);
    Q_INVOKABLE bool stepGroup(int delta);
    Q_INVOKABLE bool selectLayer(int index);
    Q_INVOKABLE bool addLayer();
    Q_INVOKABLE bool removeLayer();
    Q_INVOKABLE bool toggleEnabled();
    Q_INVOKABLE bool chooseConfiguration(int id);

Q_SIGNALS:
    void changed();
    void groupsChanged();

private:
    bool applyCommand(const std::function<EnvelopeEditorState::Result()>& command);
    void sessionChanged(unsigned changes) override;
    void layerChanged(int group, int index, MeshLibrary::ChangeCause cause, int sourceGroup) override;
    void layerAdded(int group, int index) override;
    void layerRemoved(int group, int index) override;
    void queueRefresh(int group);
    void rebuildGroups();
    void updateSelectedActivity();

    bool m_refreshQueued {};
    qulonglong m_activityLayerVisits {};
    QVariantList m_groups;
    EnvelopeEditorState m_editor;
    EnvelopeEditorState::Target m_configurationTarget;
    PresetSession& m_session;
    std::unique_ptr<PresetSession::Subscription> m_sessionSubscription;
    std::unique_ptr<MeshLibrary::ListenerSubscription> m_meshSubscription;
};

}
