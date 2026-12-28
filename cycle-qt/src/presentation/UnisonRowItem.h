#pragma once

#include "EffectRowItem.h"

namespace CycleQt {

class UnisonRowItem : public EffectRowItem {
    Q_OBJECT
    Q_PROPERTY(bool groupMode READ groupMode WRITE setGroupMode NOTIFY groupModeChanged)
    Q_PROPERTY(QRectF modeRect READ modeRect NOTIFY layoutChanged)
    Q_PROPERTY(QRectF selectorRect READ selectorRect NOTIFY layoutChanged)
    Q_PROPERTY(QRectF addRemoveRect READ addRemoveRect NOTIFY layoutChanged)

public:
    explicit UnisonRowItem(QQuickItem* parent = nullptr);

    bool groupMode() const { return m_groupMode; }
    QRectF modeRect() const { return m_modeRect; }
    QRectF selectorRect() const { return m_selectorRect; }
    QRectF addRemoveRect() const { return m_addRemoveRect; }
    void setGroupMode(bool group);
    void paint(QPainter* painter) override;

Q_SIGNALS:
    void groupModeChanged();

protected:
    void layoutExtras(EffectRowPresentation::Frame& frame) override;

private:
    bool m_groupMode { true };
    QRectF m_modeRect;
    QRectF m_selectorRect;
    QRectF m_addRemoveRect;
};

}
