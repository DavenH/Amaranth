#pragma once

#include <functional>
#include <memory>

#include <QObject>
#include <QVariantMap>

#include <App/MeshLibrary.h>

#include "domain/PresetSession.h"

class CycleEngineBootstrap;

namespace CycleQt {

class EnvelopePanelModel;
class GuideCurveModel;

// Literal owner facets share the QML target/menu/lifetime translation. The domain
// owners retain selection side effects and atomic destination validation.
class LayerSelectorModel final :
        public QObject
    ,   private PresetSession::Listener
    ,   private MeshLibrary::Listener {
    Q_OBJECT
    Q_PROPERTY(int current READ current NOTIFY changed)
    Q_PROPERTY(int count READ count NOTIFY changed)
    Q_PROPERTY(bool valid READ valid NOTIFY changed)

public:
    enum class Domain { Time, Spectrum };
    Q_ENUM(Domain)

    struct State {
        MeshLibrary::LayerTarget source;
        int count {};
    };

    struct OwnerFacet {
        std::function<State()> snapshot;
        std::function<MeshLibrary::LayerTarget(const MeshLibrary::LayerTarget&, int)> destination;
        std::function<bool(const MeshLibrary::LayerTarget&, const MeshLibrary::LayerTarget&)> select;
    };

    LayerSelectorModel(CycleEngineBootstrap& engine, PresetSession& session, Domain domain, QObject* parent = nullptr);
    LayerSelectorModel(CycleEngineBootstrap& engine, PresetSession& session, EnvelopePanelModel& envelopes,
                       QObject* parent = nullptr);
    LayerSelectorModel(CycleEngineBootstrap& engine, PresetSession& session, GuideCurveModel& guides,
                       QObject* parent = nullptr);
    ~LayerSelectorModel() override;

    int current() const { return m_state.source.layer; }
    int count() const { return m_state.count; }
    bool valid() const { return m_state.source.group >= 0 && m_state.count > 0; }
    Q_INVOKABLE QVariantMap captureContext() const;
    Q_INVOKABLE QVariantMap destinationTarget(const QVariantMap& context, int index) const;
    Q_INVOKABLE bool select(const QVariantMap& context, const QVariantMap& destination);
    Q_INVOKABLE QVariantMap captureMenu() const;

Q_SIGNALS:
    void changed();
    void contextInvalidated();

private:
    LayerSelectorModel(CycleEngineBootstrap& engine, PresetSession& session, OwnerFacet owner, QObject* parent);
    void refresh(bool forceInvalidation = false);
    void sessionChanged(unsigned changes) override;
    void layerChanged(int group, int index, MeshLibrary::ChangeCause cause, int sourceGroup) override;
    void layerAdded(int group, int index) override;
    void layerRemoved(int group, int index) override;
    void effectiveMeshChanged(int group, Mesh* mesh) override;
    void membershipChanged(int group);

    State m_state;
    const OwnerFacet m_owner;
    std::unique_ptr<PresetSession::Subscription> m_sessionSubscription;
    std::unique_ptr<MeshLibrary::ListenerSubscription> m_meshSubscription;
};

}
