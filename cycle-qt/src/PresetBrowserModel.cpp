#include <algorithm>

#include <atomic>
#include <condition_variable>
#include <exception>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include <QPointer>

#include <App/AppConstants.h>
#include <App/CycleEngineBootstrap.h>
#include <App/CyclePresetBrowserSettings.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <UI/Presentation/PresetBrowserPresentation.h>

#include "PresetBrowserModel.h"
#include "PresetOpenController.h"

namespace CycleQt {
namespace {
    using Column = PresetBrowserPresentation::Column;

    const std::vector<Column> columns = [] {
        std::vector<Column> result;
        for (const auto& column : PresetBrowserPresentation::columns()) {
            if (column.localBrowser) {
                result.push_back(column);
            }
        }
        return result;
    }();

    QString text(const juce::String& value) {
        return QString::fromUtf8(value.toRawUTF8());
    }

    QStringList tags(const DocumentDetails& details) {
        QStringList result;

        for (const auto& tag : details.getTags()) {
            result.append(text(tag));
        }

        return result;
    }

    QVariant cellValue(const DocumentDetails& details, int columnId) {
        switch (columnId) {
            case DocumentDetails::Name:     return text(details.getName());
            case DocumentDetails::Author:   return text(details.getAuthor());
            case DocumentDetails::Pack:     return text(details.getPack());
            case DocumentDetails::Revision: return details.getRevision();
            case DocumentDetails::Date:     return static_cast<qlonglong>(details.getDateMillis());
            case DocumentDetails::Modified: return static_cast<qlonglong>(details.getModifMillis());
            case DocumentDetails::Tag:      return details.getTags().isEmpty() ? QString() : text(details.getTags()[0]);
            case DocumentDetails::Version:  return details.getProductVersion();
            case DocumentDetails::Size:     return details.getSizeBytes();
            case DocumentDetails::Rating:   return details.getRating();
            default:                       return {};
        }
    }

    QVariant cellDisplay(const DocumentDetails& details, int columnId) {
        if (columnId == DocumentDetails::Rating) {
            return details.getRating();
        }

        const auto cell = PresetBrowserPresentation::cell(details, columnId, 1024,
                                                         PresetBrowserPresentation::rowHeight);
        QStringList labels;
        for (const auto& label : cell.texts) {
            labels.append(text(label.text));
        }
        return labels.join(QLatin1Char(' '));
    }

    PresetBrowserModel::ScanSource scanSource(CycleEngineBootstrap& engine) {
        auto& repository = engine.repository();
        auto& settings = repository.get<Settings>("Settings");
        auto& constants = repository.get<AppConstants>("AppConstants");
        const auto content = CyclePresetBrowserSettings::contentDirectory(settings.getProperty("ContentDir"));
        return {
            CyclePresetBrowserSettings::presetSearchDirectories(content),
            constants.getStringAppConstant(Constants::DocumentExt),
            constants.getAppConstant(Constants::DocMagicCode),
            CyclePresetBrowserSettings::preferencesFile()
        };
    }
}

class PresetBrowserModel::ScanWorker final {
public:
    struct Result {
        quint64 generation = 0;
        PresetCatalogScan scan;
        CyclePresetBrowserPreferences preferences;
        std::string error;
    };

    ScanWorker(ScanSource source, ScanFunction scan) :
            m_source (std::move(source))
        ,   m_scan   (std::move(scan))
        ,   m_thread ([this] { run(); }) {
    }

    ~ScanWorker() {
        {
            const std::lock_guard<std::mutex> lock(m_mutex);
            m_stopping = true;
            ++m_generation;
            m_pending.reset();
            m_result.reset();
        }

        m_wake.notify_one();
        m_thread.join();
    }

    quint64 request() {
        const auto generation = invalidate(true);
        m_wake.notify_one();
        return generation;
    }

    quint64 cancel() {
        return invalidate(false);
    }

    std::shared_ptr<const Result> take() {
        const std::lock_guard<std::mutex> lock(m_mutex);
        return std::exchange(m_result, {});
    }

private:
    quint64 invalidate(bool request) {
        const std::lock_guard<std::mutex> lock(m_mutex);
        const auto generation = ++m_generation;
        m_pending = request ? std::optional<quint64>(generation) : std::nullopt;
        m_result.reset();
        return generation;
    }

    std::shared_ptr<const Result> scan(quint64 generation) {
        auto result = std::make_shared<Result>();
        result->generation = generation;
        const PresetCatalog::Cancelled cancelled = [this, generation] {
            return m_stopping || m_generation != generation;
        };

        try {
            if (!cancelled()) {
                result->preferences = CyclePresetBrowserSettings::readPreferences(m_source.preferencesFile);
            }

            if (!cancelled()) {
                result->scan = m_scan ? m_scan(m_source, cancelled)
                        : PresetCatalog::scan(m_source.roots, m_source.extension, m_source.magicValue, cancelled);
            }
        } catch (const std::exception& exception) {
            result->error = exception.what();
        }

        return result;
    }

    void run() {
        for (;;) {
            quint64 generation;
            {
                std::unique_lock<std::mutex> lock(m_mutex);
                m_wake.wait(lock, [this] { return m_stopping || m_pending.has_value(); });

                if (m_stopping) {
                    return;
                }

                generation = *m_pending;
                m_pending.reset();
            }

            auto result = scan(generation);
            const std::lock_guard<std::mutex> lock(m_mutex);

            if (!m_stopping && generation == m_generation) {
                m_result = std::move(result);
            }
        }
    }

    std::atomic<bool> m_stopping { false };
    std::atomic<quint64> m_generation { 0 };
    const ScanSource m_source;
    const ScanFunction m_scan;
    std::mutex m_mutex;
    std::condition_variable m_wake;
    std::optional<quint64> m_pending;
    std::shared_ptr<const Result> m_result;
    std::thread m_thread;
};

PresetBrowserModel::PresetBrowserModel(CycleEngineBootstrap& engine, PresetOpenController& opener,
                                     QObject* parent) :
        PresetBrowserModel(opener, scanSource(engine), {}, parent) {
    prepareNavigation();
}

PresetBrowserModel::PresetBrowserModel(PresetOpenController& opener, ScanSource source,
                                     ScanFunction scan, QObject* parent) :
        QAbstractTableModel (parent)
    ,   m_opener            (opener)
    ,   m_worker            (std::make_unique<ScanWorker>(std::move(source), std::move(scan))) {
    setObjectName(QStringLiteral("presetBrowserModel"));
    m_scanTimer.setInterval(20);
    connect(&m_scanTimer, &QTimer::timeout, this, &PresetBrowserModel::pollScan);

}

PresetBrowserModel::~PresetBrowserModel() {
    m_scanTimer.stop();
    m_worker.reset();
}

int PresetBrowserModel::rowCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : count();
}

int PresetBrowserModel::columnCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : static_cast<int>(columns.size());
}

QVariant PresetBrowserModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.model() != this || index.row() < 0 || index.row() >= count()
            || index.column() < 0 || index.column() >= columnCount()) {
        return {};
    }

    const auto& details = m_catalog.rows().getReference(index.row());
    const auto id = columnId(index.column());

    switch (role) {
        case Qt::DisplayRole: return cellDisplay(details, id);
        case PresetIdRole:    return text(details.getFilename());
        case ColumnIdRole:    return id;
        case ValueRole:       return cellValue(details, id);
        case TagsRole:        return tags(details);
        case SelectedRole:    return index.row() == selectedRow();
        default:              return {};
    }
}

QVariant PresetBrowserModel::headerData(int section, Qt::Orientation orientation, int role) const {
    if (orientation != Qt::Horizontal || section < 0 || section >= columnCount()) {
        return {};
    }

    if (role == ColumnIdRole) {
        return columnId(section);
    }

    return role == Qt::DisplayRole ? QVariant(QString::fromUtf8(columns[section].title)) : QVariant();
}

QHash<int, QByteArray> PresetBrowserModel::roleNames() const {
    return {
        { Qt::DisplayRole, "display" },
        { PresetIdRole, "presetId" },
        { ColumnIdRole, "columnId" },
        { ValueRole, "value" },
        { TagsRole, "tags" },
        { SelectedRole, "selected" }
    };
}

int PresetBrowserModel::columnId(int column) const {
    return column >= 0 && column < columnCount() ? columns[column].id : 0;
}

QString PresetBrowserModel::pathAt(int row) const {
    return row >= 0 && row < count() ? text(m_catalog.rows().getReference(row).getFilename()) : QString();
}

QVariantMap PresetBrowserModel::metadataAt(int row) const {
    if (row < 0 || row >= count()) {
        return {};
    }

    const auto& details = m_catalog.rows().getReference(row);
    return {
        { QStringLiteral("name"), text(details.getName()) },
        { QStringLiteral("author"), text(details.getAuthor()) },
        { QStringLiteral("pack"), text(details.getPack()) },
        { QStringLiteral("tags"), tags(details) },
        { QStringLiteral("dateMillis"), static_cast<qlonglong>(details.getDateMillis()) },
        { QStringLiteral("modifiedMillis"), static_cast<qlonglong>(details.getModifMillis()) },
        { QStringLiteral("revision"), details.getRevision() },
        { QStringLiteral("sizeBytes"), details.getSizeBytes() },
        { QStringLiteral("productVersion"), details.getProductVersion() },
        { QStringLiteral("rating"), details.getRating() },
        { QStringLiteral("newlyDownloaded"), details.isNew() }
    };
}

QString PresetBrowserModel::selectedPath() const {
    const auto* details = m_catalog.selected();
    return details != nullptr ? text(details->getFilename()) : QString();
}

QStringList PresetBrowserModel::selectedTags() const {
    const auto* details = m_catalog.selected();
    return details != nullptr ? tags(*details) : QStringList();
}

void PresetBrowserModel::prepareNavigation() {
    if (m_navigationPrepared) {
        return;
    }
    m_navigationPrepared = true;
    refresh();
}

void PresetBrowserModel::open() {
    if (m_opened) {
        return;
    }

    m_opened = true;
    refresh();
}

void PresetBrowserModel::refresh() {
    if (!m_opened && !m_navigationPrepared) {
        return;
    }

    m_scanGeneration = m_worker->request();
    m_scanning = true;
    m_error.clear();
    m_scanTimer.start();
    Q_EMIT stateChanged();
}

void PresetBrowserModel::close() {
    if (!m_opened) {
        return;
    }

    m_opened = false;
    if (!m_navigationPrepared) {
        m_scanning = false;
        m_scanGeneration = m_worker->cancel();
        m_scanTimer.stop();
    }
    Q_EMIT stateChanged();
}

void PresetBrowserModel::pollScan() {
    const auto result = m_worker->take();

    if (result == nullptr || !scanIsCurrent(result->generation)) {
        return;
    }

    const QPointer<PresetBrowserModel> alive(this);

    if (result->error.empty() && !result->scan.cancelled) {
        bool replaced = false;
        const bool retained = resetProjection([this, &result, &replaced] {
            if (scanIsCurrent(result->generation)) {
                replaced = m_catalog.replace(result->scan, result->preferences.catalog);
            }
        });

        if (!retained || !replaced || !scanIsCurrent(result->generation)) {
            return;
        }

        projectionChanged();
    }

    if (alive && scanIsCurrent(result->generation)) {
        m_scanTimer.stop();
        m_scanning = false;
        m_error = QString::fromStdString(result->error);
        Q_EMIT stateChanged();
    }
}

bool PresetBrowserModel::scanIsCurrent(quint64 generation) const {
    return (m_opened || m_navigationPrepared) && generation == m_scanGeneration;
}

void PresetBrowserModel::setSearchText(const QString& value) {
    if (m_searchText == value) {
        return;
    }

    m_searchText = value;

    if (!resetProjection([this, &value] { m_catalog.setSearch(juce::String::fromUTF8(value.toUtf8().constData())); })) {
        return;
    }

    const QPointer<PresetBrowserModel> alive(this);
    Q_EMIT searchChanged();

    if (alive) {
        projectionChanged();
    }
}

void PresetBrowserModel::sort(int column, Qt::SortOrder order) {
    sortByColumn(columnId(column), order == Qt::DescendingOrder);
}

void PresetBrowserModel::sortByColumn(int id, bool forwards) {
    const auto column = std::find_if(columns.begin(), columns.end(), [id](const Column& candidate) {
        return candidate.id == id;
    });

    if (column == columns.end() || (m_sortColumnId == id && m_sortForwards == forwards)) {
        return;
    }

    m_sortColumnId = id;
    m_sortForwards = forwards;

    if (!resetProjection([this, id, forwards] {
                m_catalog.setSort(static_cast<DocumentDetails::DocumentColumn>(id), forwards);
            })) {
        return;
    }

    const QPointer<PresetBrowserModel> alive(this);
    Q_EMIT sortChanged();

    if (alive) {
        projectionChanged();
    }
}

bool PresetBrowserModel::selectRow(int row) {
    const int previous = selectedRow();
    const bool selected = m_catalog.select(row);
    selectionUpdated(previous);
    return selected;
}

bool PresetBrowserModel::selectPath(const QString& path) {
    const int previous = selectedRow();
    const bool selected = m_catalog.select(juce::String::fromUTF8(path.toUtf8().constData()));
    selectionUpdated(previous);
    return selected;
}

bool PresetBrowserModel::moveSelection(int delta) {
    const int previous = selectedRow();
    const bool selected = m_catalog.adjacent(delta) != nullptr;
    selectionUpdated(previous);
    return selected;
}

bool PresetBrowserModel::activateSelected() {
    return activatePath(selectedPath());
}

bool PresetBrowserModel::activatePath(const QString& path) {
    if (path.isEmpty()) {
        return false;
    }

    const QPointer<PresetBrowserModel> browser(this);
    return m_opener.requestOpen(QUrl::fromLocalFile(path), [browser] {
        if (browser) {
            browser->close();
        }
    });
}

bool PresetBrowserModel::activateCell(int row, int id) {
    if (row < 0 || row >= count() || !PresetCatalog::activatesColumn(id)) {
        return false;
    }

    const auto path = pathAt(row);
    const QPointer<PresetBrowserModel> alive(this);
    selectRow(row);
    return alive && activatePath(path);
}

bool PresetBrowserModel::previous() {
    return navigate(-1);
}

bool PresetBrowserModel::next() {
    return navigate(1);
}

bool PresetBrowserModel::navigate(int delta) {
    const int previous = selectedRow();
    const bool selected = m_catalog.adjacent(delta) != nullptr;
    const bool changed = selected && previous != selectedRow();
    const auto path = selectedPath();
    const QPointer<PresetBrowserModel> alive(this);
    selectionUpdated(previous);
    return alive && changed && m_opener.requestOpen(QUrl::fromLocalFile(path));
}

bool PresetBrowserModel::resetProjection(const std::function<void()>& mutation) {
    const QPointer<PresetBrowserModel> alive(this);
    beginResetModel();

    if (!alive) {
        return false;
    }

    mutation();
    endResetModel();
    return !alive.isNull();
}

void PresetBrowserModel::projectionChanged() {
    const QPointer<PresetBrowserModel> alive(this);
    Q_EMIT rowsChanged();

    if (alive) {
        Q_EMIT selectionChanged();
    }
}

void PresetBrowserModel::selectionUpdated(int previousRow) {
    const int selected = selectedRow();

    if (previousRow == selected) {
        return;
    }

    const QPointer<PresetBrowserModel> alive(this);

    if (previousRow >= 0) {
        Q_EMIT dataChanged(index(previousRow, 0), index(previousRow, columnCount() - 1), { SelectedRole });
    }

    if (alive && selected >= 0) {
        Q_EMIT dataChanged(index(selected, 0), index(selected, columnCount() - 1), { SelectedRole });
    }

    if (alive) {
        Q_EMIT selectionChanged();
    }
}

}
