#include <algorithm>

#include <QMetaObject>
#include <QPoint>
#include <QPointer>
#include <QVariantMap>

#include <App/CycleEngineBootstrap.h>
#include <App/SingletonRepo.h>

#include "EnvelopePanelModel.h"
#include "domain/EnvelopeSurfaceAuthoring.h"

namespace CycleQt {
namespace {
    QVariantList menuEntries(const std::vector<EnvelopeEditorState::MenuItem>& items) {
        QVariantList result;
        for (const auto& item : items) {
            QVariantMap entry {
                { QStringLiteral("id"), item.id }, { QStringLiteral("title"), QString::fromUtf8(item.title) },
                { QStringLiteral("checked"), item.checked }, { QStringLiteral("enabled"), true }
            };
            if (!item.children.empty()) {
                entry.insert(QStringLiteral("children"), menuEntries(item.children));
            }
            result.append(entry);
        }
        return result;
    }
}

EnvelopePanelModel::EnvelopePanelModel(CycleEngineBootstrap& engine, PresetSession& session, QObject* parent) :
        QObject   (parent)
    ,   m_editor  (engine.repository(), [&session] { session.retireEnvelopeInput(); },
                   [&session](const auto& target, const Mesh& durable) {
        return session.envelopeSurfaceAuthoring().beforeMeshRemoval(target, durable);
    })
    ,   m_session (session) {
    setObjectName(QStringLiteral("envelopePanelModel"));
    rebuildGroups();
    m_sessionSubscription = session.subscribe(*this);
    m_meshSubscription = engine.repository().get<MeshLibrary>("MeshLibrary").subscribe(*this);
}

EnvelopePanelModel::~EnvelopePanelModel() = default;

void EnvelopePanelModel::rebuildGroups() {
    static constexpr std::array<const char*, 4> names {
        "Volume Envelope", "Scratch Envelopes", "Pitch Envelope", "Wave Pitch Envelope"
    };
    static constexpr std::array<int, 4> atlasRows { 0, 2, 1, 3 };
    QVariantList result;
    const auto& order = EnvelopeEditorState::groupOrder();
    int visits {};
    for (size_t index = 0; index < order.size(); ++index) {
        result.append(QVariantMap {
            { QStringLiteral("id"), order[index] }, { QStringLiteral("name"), QString::fromUtf8(names[index]) },
            { QStringLiteral("iconCell"), QPoint(7, atlasRows[index]) },
            { QStringLiteral("active"), m_editor.anyActive(order[index], &visits) },
            { QStringLiteral("available"), m_editor.groupAvailable(order[index]) }
        });
    }
    m_activityLayerVisits += visits;
    m_groups = std::move(result);
}

void EnvelopePanelModel::updateSelectedActivity() {
    const int index = m_editor.groupIndex();
    if (index >= 0 && index < m_groups.size()) {
        auto entry = m_groups[index].toMap();
        entry.insert(QStringLiteral("active"), m_editor.enabled());
        m_groups[index] = entry;
    }
}

QVariantList EnvelopePanelModel::configurationItems() {
    m_configurationTarget = m_editor.target();
    return menuEntries(m_editor.configurationItems());
}

bool EnvelopePanelModel::applyCommand(const std::function<EnvelopeEditorState::Result()>& command) {
    return m_session.applyEnvelopeCommand(command);
}

bool EnvelopePanelModel::selectGroup(int group) {
    return applyCommand([&] { return m_editor.selectGroup(group); });
}

bool EnvelopePanelModel::stepGroup(int delta) {
    return applyCommand([&] { return m_editor.stepGroup(delta); });
}

bool EnvelopePanelModel::selectLayer(int index) {
    return applyCommand([&] { return m_editor.selectLayer(index); });
}

EnvelopeEditorState::Target EnvelopePanelModel::selectorTarget(const EnvelopeEditorState::Target& context, int index) const {
    return m_editor.selectionTarget(context, index);
}

bool EnvelopePanelModel::selectLayer(const EnvelopeEditorState::Target& context, const EnvelopeEditorState::Target& destination) {
    return applyCommand([&] { return m_editor.selectLayer(context, destination); });
}

bool EnvelopePanelModel::addLayer() {
    return applyCommand([&] { return m_editor.addLayer(); });
}

bool EnvelopePanelModel::removeLayer() {
    return applyCommand([&] { return m_editor.removeLayer(); });
}

bool EnvelopePanelModel::toggleEnabled() {
    return applyCommand([&] { return m_editor.toggleEnabled(); });
}

bool EnvelopePanelModel::chooseConfiguration(int id) {
    return applyCommand([&] { return m_editor.chooseConfiguration(m_configurationTarget, id); });
}

void EnvelopePanelModel::sessionChanged(unsigned changes) {
    const bool document = (changes & PresetSession::DocumentChanged) != 0;
    const bool activity = (changes & PresetSession::EnvelopeActivationChanged) != 0;
    if (document) {
        rebuildGroups();
    } else if (activity) {
        updateSelectedActivity();
    }
    const QPointer<EnvelopePanelModel> alive(this);
    if (document || activity) {
        Q_EMIT groupsChanged();
    }
    if (alive && (changes & (PresetSession::DocumentChanged | PresetSession::EnvelopeChanged)) != 0) {
        Q_EMIT changed();
    }
}

void EnvelopePanelModel::queueRefresh(int group) {
    const auto& order = EnvelopeEditorState::groupOrder();
    if (std::find(order.begin(), order.end(), group) == order.end() || m_refreshQueued) {
        return;
    }
    m_refreshQueued = true;
    QMetaObject::invokeMethod(this, [this] {
        m_refreshQueued = false;
        Q_EMIT changed();
    }, Qt::QueuedConnection);
}

void EnvelopePanelModel::layerChanged(int group, int, MeshLibrary::ChangeCause cause, int) {
    if (cause != MeshLibrary::ChangeCause::ScratchRoute) {
        queueRefresh(group);
    }
}

void EnvelopePanelModel::layerAdded(int group, int) {
    queueRefresh(group);
}

void EnvelopePanelModel::layerRemoved(int group, int) {
    queueRefresh(group);
}

}
