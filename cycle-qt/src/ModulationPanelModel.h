#pragma once

#include <cstdint>
#include <limits>
#include <memory>

#include <QAbstractTableModel>
#include <QSet>
#include <QString>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

#include <Audio/ModulationService.h>
#include <UI/Presentation/ModMatrixPresentation.h>
#include <UI/Presentation/SliderFeedbackState.h>

#include "domain/PresetSession.h"

class CycleEngineBootstrap;

namespace CycleQt {

class ModulationPanelModel final :
        public QAbstractTableModel
    ,   private PresetSession::Listener {
    Q_OBJECT
    Q_PROPERTY(int inputCount READ inputCount NOTIFY structureChanged)
    Q_PROPERTY(int outputCount READ outputCount NOTIFY structureChanged)
    Q_PROPERTY(QVariantList inputs READ inputs NOTIFY structureChanged)
    Q_PROPERTY(QVariantList outputs READ outputs NOTIFY structureChanged)
    Q_PROPERTY(QVariantList values READ values NOTIFY utilitiesChanged)
    Q_PROPERTY(QString redLabel READ redLabel NOTIFY structureChanged)
    Q_PROPERTY(QString blueLabel READ blueLabel NOTIFY structureChanged)
    Q_PROPERTY(float redFeedback READ redFeedback NOTIFY feedbackChanged)
    Q_PROPERTY(float blueFeedback READ blueFeedback NOTIFY feedbackChanged)
    Q_PROPERTY(bool redFeedbackVisible READ redFeedbackVisible NOTIFY feedbackChanged)
    Q_PROPERTY(bool blueFeedbackVisible READ blueFeedbackVisible NOTIFY feedbackChanged)
    Q_PROPERTY(bool utilityEditing READ utilityEditing NOTIFY editingChanged)
    Q_PROPERTY(int preferredWidth READ preferredWidth NOTIFY structureChanged)
    Q_PROPERTY(int preferredHeight READ preferredHeight NOTIFY structureChanged)
    Q_PROPERTY(QVariantList sourceMenu READ sourceMenu NOTIFY menusChanged)
    Q_PROPERTY(QVariantList destinationMenu READ destinationMenu NOTIFY menusChanged)
    Q_PROPERTY(qulonglong presentationBuilds READ presentationBuilds NOTIFY structureChanged)
    Q_PROPERTY(qulonglong menuBuilds READ menuBuilds NOTIFY menusChanged)

public:
    enum Role {
        DimensionRole = Qt::UserRole + 1,
        CellEditableRole,
        InputIdRole,
        OutputIdRole
    };
    Q_ENUM(Role)

    // The engine and its session outlive this control-thread projection. Renderers
    // receive retained numeric facts, never the borrowed service or route arrays.
    ModulationPanelModel(CycleEngineBootstrap& engine, PresetSession& session, QObject* parent = nullptr);
    ~ModulationPanelModel() override;

    int rowCount(const QModelIndex& parent = {}) const override;
    int columnCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    int inputCount() const { return int(m_structure.inputs.size()); }
    int outputCount() const { return int(m_structure.outputs.size()); }
    QVariantList inputs() const { return m_inputs; }
    QVariantList outputs() const { return m_outputs; }
    QVariantList values() const { return m_values; }
    QString redLabel() const;
    QString blueLabel() const;
    float redFeedback() const { return m_redFeedback.currentValue; }
    float blueFeedback() const { return m_blueFeedback.currentValue; }
    bool redFeedbackVisible() const { return m_redFeedback.drawsValue; }
    bool blueFeedbackVisible() const { return m_blueFeedback.drawsValue; }
    bool utilityEditing() const { return m_utilityEditing; }
    int preferredWidth() const;
    int preferredHeight() const;
    QVariantList sourceMenu() const { return m_sourceMenu; }
    QVariantList destinationMenu() const { return m_destinationMenu; }
    qulonglong presentationBuilds() const { return m_presentationBuilds; }
    // Counts calls to the shared source/destination root menu builders, not reads.
    qulonglong menuBuilds() const { return m_menuBuilds; }

    Q_INVOKABLE static QVariantMap layout(int width, int height);
    Q_INVOKABLE bool cycleCell(int inputId, int outputId);
    Q_INVOKABLE bool setCell(int inputId, int outputId, int dimension);
    Q_INVOKABLE bool addSource(int id);
    Q_INVOKABLE bool addDestination(int id);
    Q_INVOKABLE bool beginUtilityEdit(int index);
    Q_INVOKABLE bool updateUtility(double value);
    Q_INVOKABLE bool commitUtilityEdit();
    Q_INVOKABLE bool cancelUtilityEdit();
    Q_INVOKABLE bool setUtilityValue(int index, double value);
    Q_INVOKABLE void refresh();

Q_SIGNALS:
    void structureChanged();
    void menusChanged();
    void utilitiesChanged();
    void feedbackChanged();
    void editingChanged();

private:
    bool refreshStructure();
    void retainStructure(ModMatrixPresentation::Structure structure, const ModMatrixPresentation::Layout& layout);
    void rebuildMenus(bool sources, bool destinations);
    void expireFeedback(SliderFeedbackState& state);
    bool refreshUtilities();
    bool refreshFeedback();
    bool refreshForCommand();
    bool hasCell(int inputId, int outputId) const;
    bool commandFinished(bool changed);
    void sessionChanged(unsigned changes) override;

    bool m_refreshing {};
    bool m_utilityEditing {};
    std::uint64_t m_revision { std::numeric_limits<std::uint64_t>::max() };
    qulonglong m_presentationBuilds {};
    qulonglong m_menuBuilds {};
    std::uint32_t m_redGeneration {};
    std::uint32_t m_blueGeneration {};
    ModMatrixPresentation::Structure m_structure;
    ModMatrixPresentation::Layout m_layout;
    SliderFeedbackState m_redFeedback;
    SliderFeedbackState m_blueFeedback;
    QVariantList m_inputs;
    QVariantList m_outputs;
    QVariantList m_values;
    QVariantList m_sourceMenu;
    QVariantList m_destinationMenu;
    QSet<int> m_inputIds;
    QSet<int> m_outputIds;
    QTimer m_timer;
    QTimer m_redExpiry;
    QTimer m_blueExpiry;
    ModulationService& m_service;
    PresetSession& m_session;
    std::unique_ptr<PresetSession::Subscription> m_subscription;
};

}
