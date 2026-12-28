#include <utility>

#include <QPointer>

#include <App/CycleEngineBootstrap.h>
#include <App/Directories.h>
#include <App/SingletonRepo.h>
#include <UI/Presentation/MeshSelectorPresentation.h>
#include <UI/Presentation/PopupMenuPresentation.h>

#include "MeshChooserModel.h"

namespace CycleQt {
namespace {

QVariantList menuItems(const std::vector<MeshPresetCatalogItem>& items) {
    QVariantList result;
    result.reserve(qsizetype(items.size()));
    const auto metrics = MeshSelectorPresentation::metrics();
    const juce::Font font { juce::FontOptions(17.f) };
    for (const auto& item : items) {
        const auto size = item.kind == MeshPresetCatalogItem::Kind::Entry
                ? juce::Point<int> { metrics.fileWidth, metrics.fileHeight }
                : PopupMenuPresentation::idealSize(item.label, item.kind == MeshPresetCatalogItem::Kind::Separator,
                        metrics.standardHeight, font);
        result.push_back(QVariantMap {
            { "kind", int(item.kind) }, { "id", item.id },
            { "text", QString::fromStdString(item.label.toStdString()) },
            { "children", menuItems(item.children) }, { "width", size.x }, { "height", size.y }
        });
    }
    return result;
}

MeshChooserModel::Token decode(const QString& token) {
    bool valid = false;
    const auto value = token.toULongLong(&valid);
    return valid ? value : 0;
}

void accumulate(MeshChooserModel::Catalog::Counts& total, const MeshChooserModel::Catalog::Counts& work) {
    total.opens += work.opens;
    total.fileReads += work.fileReads;
    total.decodedMeshes += work.decodedMeshes;
}

QVariantList commandItems(bool doubleApplicable, bool pasteApplicable) {
    const auto metrics = MeshSelectorPresentation::metrics();
    const juce::Font font { juce::FontOptions(17.f) };
    QVariantList result;
    for (const auto& command : MeshSelectorPresentation::commands(doubleApplicable, pasteApplicable)) {
        const auto size = PopupMenuPresentation::idealSize(command.label, false, metrics.standardHeight, font);
        result.push_back(QVariantMap {
            { "kind", 3 }, { "id", command.id }, { "text", QString::fromStdString(command.label.toStdString()) },
            { "command", QString::fromLatin1(command.key) }, { "enabled", command.enabled },
            { "width", size.x }, { "height", size.y }
        });
    }
    return result;
}

QVariantList popupItems(const MeshChooserModel::Context& context, const std::vector<MeshPresetCatalogItem>& catalog,
                       bool pasteApplicable) {
    const auto metrics = MeshSelectorPresentation::metrics();
    const juce::Font font { juce::FontOptions(17.f) };
    const auto size = PopupMenuPresentation::idealSize({}, true, metrics.standardHeight, font);
    const QVariantMap separator { { "kind", 1 }, { "width", size.x }, { "height", size.y } };
    auto files = menuItems(catalog);
    auto commands = commandItems(context.doubleApplicable, pasteApplicable);
    if (context.saveAtTop) {
        commands.push_back(separator);
        commands += files;
        return commands;
    }
    files.push_back(separator);
    files += commands;
    return files;
}

}

struct MeshChooserModel::State {
    explicit State(OwnerFacet owner) : owner(std::move(owner)) {}

    OwnerFacet owner;
    std::shared_ptr<Catalog> catalog;
    Token token {};
    std::uint64_t opening {};
    Catalog::Counts completed;
};

MeshChooserModel::MeshChooserModel(CycleEngineBootstrap& engine, PresetSession& session,
                                 OwnerFacet owner, QObject* parent) :
        QObject       (parent)
    ,   m_state       (std::make_shared<State>(std::move(owner)))
    ,   m_library     (engine.repository().get<MeshLibrary>("MeshLibrary"))
    ,   m_directories (engine.constructDirectories()) {
    m_revertTimer.setSingleShot(true);
    connect(&m_revertTimer, &QTimer::timeout, this, [this] {
        const auto state = m_state;
        const auto catalog = state->catalog;
        const auto ticket = m_revertTicket;
        const QPointer<MeshChooserModel> alive(this);
        state->owner.revert(ticket);
        if (alive && m_state == state && state->token == ticket.session) {
            Q_EMIT changed();
        }
    });
    m_sessionSubscription = session.subscribe(*this);
    m_meshSubscription = m_library.subscribe(*this);
    reconcile();
}

MeshChooserModel::~MeshChooserModel() {
    m_revertTimer.stop();
    m_sessionSubscription.reset();
    m_meshSubscription.reset();
    const auto state = m_state;
    const auto catalog = state->catalog;
    state->owner.cancel(std::exchange(state->token, 0));
}

bool MeshChooserModel::active() const {
    return m_state->token != 0;
}

QVariantMap MeshChooserModel::open() {
    const auto state = m_state;
    const auto opening = ++state->opening;
    const QPointer<MeshChooserModel> alive(this);
    retire();
    if (!alive || state->opening != opening) {
        return {};
    }
    const auto context = state->owner.context();
    if (!state->owner.canOpen(context.target)) {
        return {};
    }
    auto catalog = std::make_shared<Catalog>(context.extension, context.updateVersions, context.meshFactory);
    catalog->open(meshPresetCatalogRoots(m_directories, context.folder), context.extension, context.updateVersions);
    const auto token = state->owner.open(context.target);
    if (!alive || state->opening != opening || token == 0 || !state->owner.valid(token)) {
        state->owner.cancel(token);
        accumulate(state->completed, catalog->counts());
        if (alive) {
            Q_EMIT changed();
        }
        return {};
    }
    state->catalog = catalog;
    state->token = token;
    const auto metrics = MeshSelectorPresentation::metrics();
    QVariantMap result { { "token", QString::number(token) },
                         { "items", popupItems(context, catalog->items(), state->owner.canPaste(token)) },
                         { "border", metrics.border },
                         { "defaultSaveFolder", QString::fromStdString(context.defaultSaveFolder.toStdString()) } };
    Q_EMIT changed();
    return alive && state->token == token && state->opening == opening ? result : QVariantMap {};
}

bool MeshChooserModel::preview(const QString& token, int entry) {
    const auto state = m_state;
    const auto catalog = state->catalog;
    const auto session = decode(token);
    if (session == 0 || session != state->token || catalog == nullptr) {
        return false;
    }
    auto* mesh = catalog->preview(entry);
    if (mesh == nullptr) {
        return false;
    }
    m_revertTimer.stop();
    const QPointer<MeshChooserModel> alive(this);
    const bool accepted = state->owner.preview(session, mesh);
    if (alive && m_state == state && state->token == session) {
        Q_EMIT changed();
    }
    return accepted;
}

void MeshChooserModel::leave(const QString& token) {
    const auto state = m_state;
    const auto catalog = state->catalog;
    const auto session = decode(token);
    if (session != 0 && session == state->token) {
        const QPointer<MeshChooserModel> alive(this);
        const auto ticket = state->owner.leave(session);
        if (alive && state->token == session && ticket.session == session) {
            m_revertTicket = ticket;
            m_revertTimer.start(MeshPreviewLease::revertDelayMs);
        }
    }
}

bool MeshChooserModel::accept(const QString& token, int entry) {
    const auto state = m_state;
    const auto catalog = state->catalog;
    const auto session = decode(token);
    if (session == 0 || session != state->token || catalog == nullptr || !state->owner.valid(session)) {
        return false;
    }
    auto mesh = catalog->readSelection(entry);
    if (!mesh) {
        const QPointer<MeshChooserModel> alive(this);
        retire();
        if (alive) {
            Q_EMIT errorOccurred(tr("Cannot open mesh preset."));
        }
        return false;
    }
    m_revertTimer.stop();
    const QPointer<MeshChooserModel> alive(this);
    const bool accepted = state->owner.replace(session, std::move(mesh));
    if (alive && state->token == session) {
        retire();
    }
    return accepted;
}

void MeshChooserModel::cancel(const QString& token) {
    if (decode(token) == m_state->token) {
        retire();
    }
}

bool MeshChooserModel::copy(const QString& token) {
    return execute(token, m_state->owner.copy);
}

bool MeshChooserModel::paste(const QString& token) {
    return execute(token, m_state->owner.paste);
}

bool MeshChooserModel::doubleMesh(const QString& token) {
    return execute(token, m_state->owner.doubleMesh);
}

bool MeshChooserModel::execute(const QString& token, const std::function<bool(Token)>& command) {
    const auto state = m_state;
    const auto catalog = state->catalog;
    const auto session = decode(token);
    if (session == 0 || session != state->token) {
        return false;
    }
    const QPointer<MeshChooserModel> alive(this);
    const bool accepted = command(session);
    if (alive && state->token == session) {
        retire();
    }
    return accepted;
}

QVariantMap MeshChooserModel::saveFacts(const QString& token, const QString& folder, const QString& name) const {
    const auto state = m_state;
    const auto session = decode(token);
    if (session == 0 || session != state->token) {
        return {};
    }
    const auto facts = state->owner.saveFacts(session, juce::String(folder.toStdString()), juce::String(name.toStdString()));
    return { { "valid", facts.valid }, { "hasName", facts.location.hasName },
             { "folder", QString::fromStdString(facts.location.folder.toStdString()) },
             { "filename", QString::fromStdString(facts.location.filename.toStdString()) },
             { "createsDirectory", facts.createsDirectory }, { "overwritesFile", facts.overwritesFile } };
}

bool MeshChooserModel::save(const QString& token, const QString& folder, const QString& name) {
    const auto state = m_state;
    const auto catalog = state->catalog;
    const auto session = decode(token);
    if (session == 0 || session != state->token) {
        return false;
    }
    const QPointer<MeshChooserModel> alive(this);
    const auto result = state->owner.save(session, juce::String(folder.toStdString()), juce::String(name.toStdString()));
    if (alive && result.accepted && state->token == session) {
        retire();
    } else if (alive && !result.accepted) {
        Q_EMIT errorOccurred(QString::fromStdString(result.error.toStdString()));
    }
    return result.accepted;
}

void MeshChooserModel::retire() {
    m_revertTimer.stop();
    const auto state = m_state;
    const auto token = std::exchange(state->token, 0);
    if (token == 0) {
        return;
    }
    const auto catalog = std::move(state->catalog);
    if (catalog != nullptr) {
        accumulate(state->completed, catalog->counts());
    }
    const QPointer<MeshChooserModel> alive(this);
    state->owner.cancel(token);
    if (alive && state->token == 0) {
        Q_EMIT contextInvalidated();
    }
    if (alive) {
        Q_EMIT changed();
    }
}

void MeshChooserModel::reconcile() {
    const auto state = m_state;
    const bool available = state->owner.canOpen(state->owner.context().target);
    const bool changed = available != m_valid;
    m_valid = available;
    const QPointer<MeshChooserModel> alive(this);
    if (active() && !state->owner.valid(state->token)) {
        retire();
    }
    if (alive && changed) {
        Q_EMIT this->changed();
    }
}

void MeshChooserModel::sessionChanged(unsigned changes) {
    if ((changes & m_state->owner.sessionInvalidations) != 0) {
        reconcile();
    }
}

void MeshChooserModel::layerChanged(int group, int) {
    if (group == m_state->owner.context().target.group) {
        reconcile();
    }
}

void MeshChooserModel::effectiveMeshChanged(int group, Mesh*) {
    layerChanged(group, -1);
}

void MeshChooserModel::layerAdded(int group, int index) {
    layerChanged(group, index);
}

void MeshChooserModel::layerRemoved(int group, int index) {
    layerChanged(group, index);
}

}
