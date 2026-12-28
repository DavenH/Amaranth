#pragma once

#include <memory>

#include <QImage>
#include <QPointer>
#include <QQuickPaintedItem>
#include <QRectF>

#include "../ConsoleModel.h"

namespace CycleQt {

class ConsoleItem : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(CycleQt::ConsoleModel* model READ model WRITE setModel NOTIFY modelChanged)
    Q_PROPERTY(QRectF messageRect READ messageRect NOTIFY textLayoutChanged)
    Q_PROPERTY(QRectF keysRect READ keysRect NOTIFY textLayoutChanged)

public:
    explicit ConsoleItem(QQuickItem* parent = nullptr);

    ConsoleModel* model() const { return m_model.data(); }
    void setModel(ConsoleModel* model);
    QRectF messageRect() const;
    QRectF keysRect() const;
    void paint(QPainter* painter) override;

Q_SIGNALS:
    void modelChanged();
    void textLayoutChanged();

protected:
    void geometryChange(const QRectF& next, const QRectF& previous) override;

private:
    void synchronizeSnapshot();

    const QImage m_mouseParts;
    std::shared_ptr<const ConsoleState::Snapshot> m_snapshot;
    QPointer<ConsoleModel> m_model;
};

}
