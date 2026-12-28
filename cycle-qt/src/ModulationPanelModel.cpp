#include <algorithm>
#include <utility>

#include <QCoreApplication>
#include <QPointer>
#include <QRectF>

#include <App/CycleEngineBootstrap.h>
#include <App/SingletonRepo.h>

#include "ModulationPanelModel.h"
#include "domain/ParameterEdits.h"

namespace CycleQt {
namespace {

    QVariantList headers(const std::vector<ModMatrixPresentation::Header>& source, QSet<int>& ids) {
        QVariantList result;
        result.reserve(qsizetype(source.size()));
        ids.clear();
        for (const auto& header : source) {
            ids.insert(header.id);
            result.append(QVariantMap {
                { QStringLiteral("id"), header.id },
                { QStringLiteral("name"), QString::fromUtf8(header.name.toRawUTF8()) },
                { QStringLiteral("shortName"), QString::fromUtf8(header.shortName.toRawUTF8()) }
            });
        }
        return result;
    }

    QVariantList menuEntries(const std::vector<ModMatrixPresentation::MenuEntry>& source) {
        QVariantList result;
        result.reserve(qsizetype(source.size()));
        for (const auto& entry : source) {
            result.append(QVariantMap {
                { QStringLiteral("id"), entry.id },
                { QStringLiteral("text"), QString::fromUtf8(entry.text.toRawUTF8()) },
                { QStringLiteral("children"), menuEntries(entry.children) }
            });
        }
        return result;
    }

    bool hasMenuId(const QVariantList& menu, int id) {
        return std::any_of(menu.begin(), menu.end(), [id](const QVariant& item) {
            const auto entry = item.toMap();
            return entry.value(QStringLiteral("id")).toInt() == id
                    || hasMenuId(entry.value(QStringLiteral("children")).toList(), id);
        });
    }

    QRectF nativeRect(juce::Rectangle<int> bounds) {
        return { qreal(bounds.getX()), qreal(bounds.getY()), qreal(bounds.getWidth()), qreal(bounds.getHeight()) };
    }

    bool acceptFeedback(ModulationService::FeedbackValue next, std::uint32_t& generation,
                        SliderFeedbackState& state, QTimer& expiry) {
        if (next.generation == generation) {
            return false;
        }
        generation = next.generation;
        state.publish(next.value);
        if (QCoreApplication::instance() != nullptr) {
            expiry.start();
        }
        return true;
    }

}

ModulationPanelModel::ModulationPanelModel(CycleEngineBootstrap& engine, PresetSession& session, QObject* parent) :
        QAbstractTableModel (parent)
    ,   m_timer             (this)
    ,   m_redExpiry         (this)
    ,   m_blueExpiry        (this)
    ,   m_service           (engine.repository().get<ModulationService>("ModulationService"))
    ,   m_session           (session) {
    setObjectName(QStringLiteral("modulationPanelModel"));
    m_redExpiry.setObjectName(QStringLiteral("redFeedbackExpiry"));
    m_blueExpiry.setObjectName(QStringLiteral("blueFeedbackExpiry"));
    for (auto* timer : { &m_redExpiry, &m_blueExpiry }) {
        timer->setSingleShot(true);
        timer->setInterval(SliderFeedbackState::holdMilliseconds);
    }
    connect(&m_redExpiry, &QTimer::timeout, this, [this] { expireFeedback(m_redFeedback); });
    connect(&m_blueExpiry, &QTimer::timeout, this, [this] { expireFeedback(m_blueFeedback); });
    refresh();
    m_subscription = m_session.subscribe(*this);
    connect(&m_timer, &QTimer::timeout, this, &ModulationPanelModel::refresh);
    if (QCoreApplication::instance() != nullptr) {
        m_timer.start(1000 / 30);
    }
}

ModulationPanelModel::~ModulationPanelModel() = default;

int ModulationPanelModel::rowCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : inputCount();
}

int ModulationPanelModel::columnCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : outputCount();
}

QVariant ModulationPanelModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.model() != this || index.row() < 0 || index.row() >= inputCount()
            || index.column() < 0 || index.column() >= outputCount()) {
        return {};
    }
    const int input = m_structure.inputs[static_cast<std::size_t>(index.row())].id;
    const int output = m_structure.outputs[static_cast<std::size_t>(index.column())].id;
    switch (role) {
        case DimensionRole: return m_service.dimensionFor(input, output);
        case CellEditableRole: return m_service.canEditCell(input, output);
        case InputIdRole: return input;
        case OutputIdRole: return output;
        default: return {};
    }
}

QHash<int, QByteArray> ModulationPanelModel::roleNames() const {
    return {
        { DimensionRole, "dimension" },
        { CellEditableRole, "cellEditable" },
        { InputIdRole, "inputId" },
        { OutputIdRole, "outputId" }
    };
}

QString ModulationPanelModel::redLabel() const {
    return QString::fromUtf8(m_structure.redLabel.toRawUTF8());
}

QString ModulationPanelModel::blueLabel() const {
    return QString::fromUtf8(m_structure.blueLabel.toRawUTF8());
}

int ModulationPanelModel::preferredWidth() const {
    return ModMatrixPresentation::preferredSize(inputCount(), outputCount()).x;
}

int ModulationPanelModel::preferredHeight() const {
    return ModMatrixPresentation::preferredSize(inputCount(), outputCount()).y;
}

QVariantMap ModulationPanelModel::layout(int width, int height) {
    const auto frame = ModMatrixPresentation::frame(width, height);
    QVariantList utilities;
    utilities.reserve(ModulationService::utilityCount);
    for (const auto& bounds : frame.utilities) {
        utilities.append(nativeRect(bounds));
    }
    return {
        { QStringLiteral("matrixBounds"), nativeRect(frame.matrix) },
        { QStringLiteral("addInputBounds"), nativeRect(frame.addInput) },
        { QStringLiteral("addDestinationBounds"), nativeRect(frame.addDestination) },
        { QStringLiteral("closeBounds"), nativeRect(frame.close) },
        { QStringLiteral("utilityRects"), utilities }
    };
}

bool ModulationPanelModel::refreshStructure() {
    if (m_revision == m_service.structureRevision()) {
        return false;
    }
    const auto snapshot = m_service.snapshot();
    auto structure = ModMatrixPresentation::structure(snapshot.inputs, snapshot.outputs, snapshot.mappings, snapshot.layout);
    const QPointer<ModulationPanelModel> alive(this);
    beginResetModel();
    if (!alive) {
        return false;
    }
    retainStructure(std::move(structure), snapshot.layout);
    m_revision = snapshot.revision;
    ++m_presentationBuilds;
    endResetModel();
    return true;
}

void ModulationPanelModel::retainStructure(ModMatrixPresentation::Structure structure,
                                         const ModMatrixPresentation::Layout& layout) {
    QSet<int> inputIds;
    QSet<int> outputIds;
    m_inputs = headers(structure.inputs, inputIds);
    m_outputs = headers(structure.outputs, outputIds);
    const bool sources = m_menuBuilds == 0 || inputIds != m_inputIds;
    const bool destinations = m_menuBuilds == 0 || outputIds != m_outputIds || !(layout == m_layout);
    m_structure = std::move(structure);
    m_layout = layout;
    m_inputIds = std::move(inputIds);
    m_outputIds = std::move(outputIds);
    rebuildMenus(sources, destinations);
}

void ModulationPanelModel::rebuildMenus(bool sources, bool destinations) {
    if (sources) {
        m_sourceMenu = menuEntries(ModMatrixPresentation::inputMenu(m_structure));
        ++m_menuBuilds;
    }
    if (destinations) {
        m_destinationMenu = menuEntries(ModMatrixPresentation::outputMenu(
                m_layout, m_structure, ModMatrixPresentation::MenuKind::MeshTypes));
        ++m_menuBuilds;
    }
}

bool ModulationPanelModel::refreshUtilities() {
    const auto commands = m_service.utilityValues();
    QVariantList next;
    next.reserve(ModulationService::utilityCount);
    for (double command : commands) {
        next.append(CycleDsp::ModulationModel::unitUtilityValue(command));
    }
    if (next == m_values) {
        return false;
    }
    m_values = std::move(next);
    return true;
}

bool ModulationPanelModel::refreshFeedback() {
    const auto next = m_service.feedback();
    const bool red = acceptFeedback(next.red, m_redGeneration, m_redFeedback, m_redExpiry);
    const bool blue = acceptFeedback(next.blue, m_blueGeneration, m_blueFeedback, m_blueExpiry);
    return red || blue;
}

void ModulationPanelModel::expireFeedback(SliderFeedbackState& state) {
    if (state.expire()) {
        Q_EMIT feedbackChanged();
    }
}

void ModulationPanelModel::refresh() {
    if (m_refreshing) {
        return;
    }
    m_refreshing = true;
    const bool utilities = refreshUtilities();
    const bool feedback = refreshFeedback();
    const bool active = m_session.utilityEdits().active();
    const bool editing = active != m_utilityEditing;
    m_utilityEditing = active;
    const QPointer<ModulationPanelModel> alive(this);
    const auto previousMenuBuilds = m_menuBuilds;
    const bool structure = refreshStructure();
    if (!alive) {
        return;
    }
    if (structure) {
        Q_EMIT structureChanged();
    }
    if (alive && m_menuBuilds != previousMenuBuilds) {
        Q_EMIT menusChanged();
    }
    if (alive && utilities) {
        Q_EMIT utilitiesChanged();
    }
    if (alive && feedback) {
        Q_EMIT feedbackChanged();
    }
    if (alive && editing) {
        Q_EMIT editingChanged();
    }
    if (alive) {
        m_refreshing = false;
    }
}

bool ModulationPanelModel::refreshForCommand() {
    if (m_refreshing) {
        return false;
    }
    const QPointer<ModulationPanelModel> alive(this);
    refresh();
    return alive && m_revision == m_service.structureRevision();
}

bool ModulationPanelModel::hasCell(int inputId, int outputId) const {
    // The sets index the retained shared headers, preserving route-scan click cost.
    return m_inputIds.contains(inputId) && m_outputIds.contains(outputId);
}

bool ModulationPanelModel::commandFinished(bool changed) {
    if (changed) {
        m_session.markModified(PresetSession::ModulationChanged);
    }
    return changed;
}

bool ModulationPanelModel::cycleCell(int inputId, int outputId) {
    if (!refreshForCommand() || !hasCell(inputId, outputId)) {
        return false;
    }
    return commandFinished(m_service.cycleMapping(inputId, outputId));
}

bool ModulationPanelModel::setCell(int inputId, int outputId, int dimension) {
    if (!refreshForCommand() || !hasCell(inputId, outputId)
            || dimension < ModulationService::NullDim || dimension > ModulationService::BlueDim) {
        return false;
    }
    return commandFinished(m_service.setInteractiveMapping(inputId, outputId, dimension));
}

bool ModulationPanelModel::addSource(int id) {
    if (!refreshForCommand() || id == 0 || !hasMenuId(m_sourceMenu, id)) {
        return false;
    }
    return commandFinished(m_service.addInput(id));
}

bool ModulationPanelModel::addDestination(int id) {
    if (!refreshForCommand() || id == 0 || !hasMenuId(m_destinationMenu, id)) {
        return false;
    }
    return commandFinished(m_service.addDestination(id));
}

bool ModulationPanelModel::beginUtilityEdit(int index) {
    return !m_session.isEditing() && m_session.utilityEdits().begin(index);
}

bool ModulationPanelModel::updateUtility(double value) {
    return m_session.utilityEdits().update(value);
}

bool ModulationPanelModel::commitUtilityEdit() {
    return m_session.utilityEdits().commit();
}

bool ModulationPanelModel::cancelUtilityEdit() {
    return m_session.utilityEdits().cancel();
}

bool ModulationPanelModel::setUtilityValue(int index, double value) {
    return !m_session.isEditing() && m_session.utilityEdits().setValue(index, value);
}

void ModulationPanelModel::sessionChanged(unsigned changes) {
    if ((changes & (PresetSession::DocumentChanged | PresetSession::ModulationChanged | PresetSession::EditStateChanged)) != 0) {
        refresh();
    }
}

}
