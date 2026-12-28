#pragma once

#include <memory>
#include <vector>

#include <QQuickPaintedItem>
#include <QStringList>

#include <UI/Presentation/TabbedSelectorPresentation.h>

#include "NativeControlText.h"

namespace CycleQt {

// Controlled selector: native input reports activation; the owner retains content selection.
class TabbedSelectorItem : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(QStringList tabs READ tabs WRITE setTabs NOTIFY tabsChanged)
    Q_PROPERTY(int selectedTab READ selectedTab WRITE setSelectedTab NOTIFY selectedTabChanged)
    Q_PROPERTY(int hoveredTab READ hoveredTab NOTIFY hoveredTabChanged)
    Q_PROPERTY(int tabCount READ tabCount NOTIFY tabsChanged)
    Q_PROPERTY(bool legibleText READ legibleText WRITE setLegibleText NOTIFY legibleTextChanged)

public:
    explicit TabbedSelectorItem(QQuickItem* parent = nullptr);

    QStringList tabs() const { return m_tabs; }
    int selectedTab() const { return m_selectedTab; }
    int hoveredTab() const { return m_hoveredTab; }
    int tabCount() const { return int(m_tabs.size()); }
    bool legibleText() const { return m_legibleText; }

    void setTabs(const QStringList& tabs);
    void setSelectedTab(int tab);
    void setLegibleText(bool legible);
    Q_INVOKABLE QRectF tabBounds(int index) const;
    Q_INVOKABLE int tabAt(qreal x, qreal y) const;
    void paint(QPainter* painter) override;

Q_SIGNALS:
    void tabsChanged();
    void selectedTabChanged();
    void hoveredTabChanged();
    void tabActivated(int index);
    void legibleTextChanged();

protected:
    void geometryChange(const QRectF& next, const QRectF& previous) override;
    void hoverEnterEvent(QHoverEvent* event) override;
    void hoverMoveEvent(QHoverEvent* event) override;
    void hoverLeaveEvent(QHoverEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;

private:
    void refreshFrame();
    void setHoveredTab(int tab);

    bool m_legibleText {};
    int m_selectedTab {};
    int m_hoveredTab {};
    QStringList m_tabs;
    std::shared_ptr<const TabbedSelectorPresentation::Frame> m_frame;
    std::vector<NativeControlText::FittedText> m_labelCaches;
};

}
