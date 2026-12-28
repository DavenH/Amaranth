#pragma once

#include <functional>
#include <memory>

#include <QAbstractTableModel>
#include <QStringList>
#include <QTimer>
#include <QVariantMap>

#include <App/Doc/PresetCatalog.h>

class CycleEngineBootstrap;

namespace CycleQt {

class PresetOpenController;

class PresetBrowserModel final : public QAbstractTableModel {
    Q_OBJECT
    Q_PROPERTY(bool opened READ isOpen NOTIFY stateChanged)
    Q_PROPERTY(bool scanning READ scanning NOTIFY stateChanged)
    Q_PROPERTY(QString error READ error NOTIFY stateChanged)
    Q_PROPERTY(int count READ count NOTIFY rowsChanged)
    Q_PROPERTY(QString searchText READ searchText WRITE setSearchText NOTIFY searchChanged)
    Q_PROPERTY(int selectedRow READ selectedRow NOTIFY selectionChanged)
    Q_PROPERTY(QString selectedPath READ selectedPath NOTIFY selectionChanged)
    Q_PROPERTY(QStringList selectedTags READ selectedTags NOTIFY selectionChanged)
    Q_PROPERTY(int sortColumnId READ sortColumnId NOTIFY sortChanged)
    Q_PROPERTY(bool sortForwards READ sortForwards NOTIFY sortChanged)

public:
    enum Role {
        PresetIdRole = Qt::UserRole + 1,
        ColumnIdRole,
        ValueRole,
        TagsRole,
        SelectedRole
    };
    Q_ENUM(Role)

    enum ColumnId {
        Name = DocumentDetails::Name,
        Author = DocumentDetails::Author,
        Pack = DocumentDetails::Pack,
        Revision = DocumentDetails::Revision,
        Date = DocumentDetails::Date,
        Modified = DocumentDetails::Modified,
        Rating = DocumentDetails::Rating,
        Size = DocumentDetails::Size,
        Version = DocumentDetails::Version,
        Tag = DocumentDetails::Tag
    };
    Q_ENUM(ColumnId)

    struct ScanSource {
        juce::StringArray roots;
        juce::String extension;
        int magicValue = 0;
        juce::File preferencesFile;
    };

    using ScanFunction = std::function<PresetCatalogScan(const ScanSource&, const PresetCatalog::Cancelled&)>;

    // Control-thread projection. The opener outlives the model; the worker owns
    // only source values and metadata, never the engine, session or QObject tree.
    PresetBrowserModel(CycleEngineBootstrap& engine, PresetOpenController& opener, QObject* parent = nullptr);
    PresetBrowserModel(PresetOpenController& opener, ScanSource source,
                       ScanFunction scan = {}, QObject* parent = nullptr);
    ~PresetBrowserModel() override;

    int rowCount(const QModelIndex& parent = {}) const override;
    int columnCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;
    void sort(int column, Qt::SortOrder order = Qt::AscendingOrder) override;

    bool isOpen() const { return m_opened; }
    bool scanning() const { return m_scanning; }
    QString error() const { return m_error; }
    int count() const { return m_catalog.rows().size(); }
    QString searchText() const { return m_searchText; }
    int selectedRow() const { return m_catalog.selectedRow(); }
    QString selectedPath() const;
    QStringList selectedTags() const;
    int sortColumnId() const { return m_sortColumnId; }
    bool sortForwards() const { return m_sortForwards; }

    // Original toolbar navigation shares this catalog while its window is closed.
    // The worker still owns only metadata and never loads the engine document.
    void prepareNavigation();
    Q_INVOKABLE void open();
    Q_INVOKABLE void refresh();
    Q_INVOKABLE void close();
    Q_INVOKABLE int columnId(int column) const;
    Q_INVOKABLE QString pathAt(int row) const;
    // Owning control-thread metadata; row delegates refresh on rowsChanged/reset.
    Q_INVOKABLE QVariantMap metadataAt(int row) const;
    Q_INVOKABLE bool selectRow(int row);
    Q_INVOKABLE bool selectPath(const QString& path);
    Q_INVOKABLE bool moveSelection(int delta);
    // Activation closes only on successful load, including deferred Discard.
    Q_INVOKABLE bool activateSelected();
    Q_INVOKABLE bool activateCell(int row, int columnId);
    // Navigation stays open and suppresses loading when the row is unchanged.
    Q_INVOKABLE bool previous();
    Q_INVOKABLE bool next();
    // This flag retains the original browser's reverse/"forwards" convention;
    // QAbstractItemModel::sort translates conventional Qt ascending/descending.
    Q_INVOKABLE void sortByColumn(int columnId, bool sortForwards);
    void setSearchText(const QString& text);

Q_SIGNALS:
    void stateChanged();
    void rowsChanged();
    void searchChanged();
    void selectionChanged();
    void sortChanged();

private:
    class ScanWorker;

    void pollScan();
    bool scanIsCurrent(quint64 generation) const;
    bool activatePath(const QString& path);
    bool navigate(int delta);
    bool resetProjection(const std::function<void()>& mutation);
    void projectionChanged();
    void selectionUpdated(int previousRow);

    bool m_opened = false;
    bool m_navigationPrepared = false;
    bool m_scanning = false;
    bool m_sortForwards = false;
    int m_sortColumnId = DocumentDetails::Name;
    quint64 m_scanGeneration = 0;
    QString m_searchText;
    QString m_error;
    PresetCatalog m_catalog;
    QTimer m_scanTimer;
    PresetOpenController& m_opener;
    std::unique_ptr<ScanWorker> m_worker;
};

}
