#pragma once

#include <memory>

#include <QPointer>
#include <QQuickPaintedItem>

#include <UI/Presentation/WorkspacePresentation.h>

#include "../CycleLayoutItem.h"

namespace CycleQt {

class WorkspaceChromeItem : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(CycleQt::CycleLayoutItem* model READ model WRITE setModel NOTIFY modelChanged)

public:
    explicit WorkspaceChromeItem(QQuickItem* parent = nullptr);

    CycleLayoutItem* model() const { return m_model.data(); }
    void setModel(CycleLayoutItem* model);
    void paint(QPainter* painter) override;

Q_SIGNALS:
    void modelChanged();

private:
    void synchronizeFrame();

    std::shared_ptr<const WorkspacePresentation::Frame> m_frame;
    QPointer<CycleLayoutItem> m_model;
};

}
