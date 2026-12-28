#pragma once

#include <QObject>
#include <QPoint>
#include <QPointer>
#include <QQuickItem>

class QQuickWindow;

namespace CycleQt {

// Toolkit arbitration only. ComboBox continues to own keyboard navigation.
class SettingsChoiceInput : public QObject {
    Q_OBJECT
    Q_PROPERTY(QQuickItem* target READ target WRITE setTarget NOTIFY targetChanged)
    Q_PROPERTY(bool hoverAllowed READ hoverAllowed NOTIFY hoverAllowedChanged)

public:
    explicit SettingsChoiceInput(QObject* parent = nullptr);
    ~SettingsChoiceInput() override;

    QQuickItem* target() const { return m_target.data(); }
    bool hoverAllowed() const { return m_hoverAllowed; }
    void setTarget(QQuickItem* target);
    Q_INVOKABLE void beginKeyboardNavigation();

Q_SIGNALS:
    void targetChanged();
    void hoverAllowedChanged();

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void observeWindow(QQuickWindow* window);
    void setHoverAllowed(bool allowed);

    bool m_hoverAllowed { true };
    QPoint m_pointerAnchor;
    QPointer<QQuickItem> m_target;
    QPointer<QQuickWindow> m_window;
    QMetaObject::Connection m_windowChanged;
    QMetaObject::Connection m_targetDestroyed;
};

}
