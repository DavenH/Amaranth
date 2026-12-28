#pragma once

#include <optional>

#include "FlatPointEditorModel.h"
#include "GraphicCompletion.h"

class CycleEngineBootstrap;

namespace CycleQt {

class GraphicProductsModel;
class IrModellerCurveModel;

// Literal IR source-cohort binding over the shared flat-point Qt transport.
class IrModellerPointEditorModel final : public FlatPointEditorModel {
    Q_OBJECT

public:
    IrModellerPointEditorModel(CycleEngineBootstrap& engine, PresetSession& session,
                              IrModellerCurveModel& curve, QObject* parent = nullptr);
    ~IrModellerPointEditorModel() override;
    void bindProducts(GraphicProductsModel& products);

private:
    using Round = GraphicCompletion::Round;

    struct Notice {
        Round round;
        FlatPointEditor::PreparedInstallation installation;
        PaintReceipt paint;
    };

    void prepareCompleted(const Round& round);
    void publishCompleted(const Round& round);

    FlatPointEditor& m_editor;
    QPointer<IrModellerCurveModel> m_curve;
    QPointer<GraphicProductsModel> m_products;
    std::optional<Notice> m_notice;
    std::unique_ptr<GraphicCompletion::Subscription> m_completionSubscription;
};

}
