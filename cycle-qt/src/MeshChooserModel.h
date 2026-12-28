#pragma once

#include <functional>
#include <memory>

#include <QObject>
#include <QString>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

#include <App/MeshChooserSaveFacts.h>
#include <App/MeshPresetCatalog.h>
#include <App/MeshPreviewLease.h>

#include "domain/PresetSession.h"

class CycleEngineBootstrap;
class Directories;

namespace CycleQt {

// Catalog, token and toolkit transport shared by native mesh choosers. Domain
// facets retain admission, preview binding and all accepted command preparation.
class MeshChooserModel :
        public QObject
    ,   private PresetSession::Listener
    ,   private MeshLibrary::Listener {
    Q_OBJECT
    Q_PROPERTY(bool valid READ valid NOTIFY changed)
    Q_PROPERTY(bool active READ active NOTIFY changed)

public:
    using Token = MeshPreviewLease::Token;
    using Target = MeshPreviewLease::Target;
    using RevertTicket = MeshPreviewLease::RevertTicket;
    using Catalog = MeshPresetCatalog<Mesh>;
    using OwnedMesh = Catalog::OwnedMesh;

    struct Context {
        Target target;
        juce::String folder;
        juce::String extension { "mesh" };
        Catalog::Factory meshFactory;
        juce::String defaultSaveFolder;
        bool updateVersions {};
        bool saveAtTop { true };
        bool doubleApplicable { true };
    };

    struct OwnerFacet {
        std::function<Context()> context;
        std::function<bool(const Target&)> canOpen;
        std::function<Token(const Target&)> open;
        std::function<bool(Token)> valid;
        std::function<bool(Token, Mesh*)> preview;
        std::function<RevertTicket(Token)> leave;
        std::function<bool(RevertTicket)> revert;
        std::function<bool(Token)> cancel;
        std::function<bool(Token, OwnedMesh)> replace;
        std::function<bool(Token)> canPaste;
        std::function<bool(Token)> copy;
        std::function<bool(Token)> paste;
        std::function<bool(Token)> doubleMesh;
        std::function<MeshChooserSaveFacts(Token, const juce::String&, const juce::String&)> saveFacts;
        std::function<MeshPresetSaveFile::Outcome(Token, const juce::String&, const juce::String&)> save;
        unsigned sessionInvalidations { PresetSession::DocumentChanged };
    };

    MeshChooserModel(CycleEngineBootstrap& engine, PresetSession& session, OwnerFacet owner, QObject* parent = nullptr);
    ~MeshChooserModel() override;

    bool valid() const { return m_valid; }
    bool active() const;
    Q_INVOKABLE QVariantMap open();
    Q_INVOKABLE bool preview(const QString& token, int entry);
    Q_INVOKABLE void leave(const QString& token);
    Q_INVOKABLE bool accept(const QString& token, int entry);
    Q_INVOKABLE void cancel(const QString& token);
    Q_INVOKABLE bool copy(const QString& token);
    Q_INVOKABLE bool paste(const QString& token);
    Q_INVOKABLE bool doubleMesh(const QString& token);
    Q_INVOKABLE QVariantMap saveFacts(const QString& token, const QString& folder, const QString& name) const;
    Q_INVOKABLE bool save(const QString& token, const QString& folder, const QString& name);

Q_SIGNALS:
    void changed();
    void contextInvalidated();
    void errorOccurred(const QString& message);

private:
    struct State;

    void reconcile();
    void retire();
    bool execute(const QString& token, const std::function<bool(Token)>& command);
    void sessionChanged(unsigned changes) override;
    void layerChanged(int group, int index) override;
    void effectiveMeshChanged(int group, Mesh* mesh) override;
    void layerAdded(int group, int index) override;
    void layerRemoved(int group, int index) override;

    bool m_valid {};
    QTimer m_revertTimer;
    RevertTicket m_revertTicket;
    std::shared_ptr<State> m_state;
    MeshLibrary& m_library;
    Directories& m_directories;
    std::unique_ptr<PresetSession::Subscription> m_sessionSubscription;
    std::unique_ptr<MeshLibrary::ListenerSubscription> m_meshSubscription;
};

}
