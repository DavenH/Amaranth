#pragma once

#include <memory>

#include <QPointF>
#include <QPointer>
#include <QQuickItem>
#include <QVector>

class QQuickWindow;

namespace CycleQt {

// Physical admission and SDK delegation only. QML retains the semantic lease,
// parameter binding and accepted value; the cursor provider owns toolkit effects.
class QtControlPointerItem : public QQuickItem {
    Q_OBJECT
    Q_PROPERTY(QQuickItem* focusTarget READ focusTarget WRITE setFocusTarget NOTIFY focusTargetChanged)
    Q_PROPERTY(double value READ value WRITE setValue NOTIFY valueChanged)
    Q_PROPERTY(double minimum READ minimum WRITE setMinimum NOTIFY configurationChanged)
    Q_PROPERTY(double maximum READ maximum WRITE setMaximum NOTIFY configurationChanged)
    Q_PROPERTY(double interval READ interval WRITE setInterval NOTIFY configurationChanged)
    Q_PROPERTY(Style style READ style WRITE setStyle NOTIFY configurationChanged)
    Q_PROPERTY(bool mirrored READ mirrored WRITE setMirrored NOTIFY configurationChanged)
    Q_PROPERTY(int ordinaryButtons READ ordinaryButtons WRITE setOrdinaryButtons NOTIFY configurationChanged)
    Q_PROPERTY(int blockedMovementButtons READ blockedMovementButtons WRITE setBlockedMovementButtons
               NOTIFY configurationChanged)
    Q_PROPERTY(bool pressed READ pressed NOTIFY pressedChanged)
    Q_PROPERTY(qulonglong captureSerial READ captureSerial NOTIFY captureSerialChanged)

public:
    enum class Style { LinearHorizontal, LinearVertical, RotaryVertical };
    Q_ENUM(Style)

    explicit QtControlPointerItem(QQuickItem* parent = nullptr);
    ~QtControlPointerItem() override;

    QQuickItem* focusTarget() const { return m_focusTarget; }
    double value() const { return m_value; }
    double minimum() const { return m_minimum; }
    double maximum() const { return m_maximum; }
    double interval() const { return m_interval; }
    Style style() const { return m_style; }
    bool mirrored() const { return m_mirrored; }
    int ordinaryButtons() const { return int(acceptedMouseButtons()); }
    int blockedMovementButtons() const { return int(m_blockedMovementButtons); }
    bool pressed() const;
    qulonglong captureSerial() const;

    void setFocusTarget(QQuickItem* target);
    void setValue(double value);
    void setMinimum(double minimum);
    void setMaximum(double maximum);
    void setInterval(double interval);
    void setStyle(Style style);
    void setMirrored(bool mirrored);
    void setOrdinaryButtons(int buttons);
    void setBlockedMovementButtons(int buttons);
    Q_INVOKABLE bool admit(qulonglong serial);
    Q_INVOKABLE void cancelInput(qulonglong serial);

Q_SIGNALS:
    void focusTargetChanged();
    void valueChanged();
    void configurationChanged();
    void pressedChanged();
    void captureSerialChanged();
    void pressRequested(qulonglong serial);
    void aboutToUpdate(qulonglong serial);
    void updated(qulonglong serial);
    void valueRequested(qulonglong serial, double value);
    void finished(qulonglong serial, bool cancelled);
    void hoverEntered();
    void hoverLeft();

protected:
    void geometryChange(const QRectF& next, const QRectF& previous) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void mouseUngrabEvent() override;
    void hoverEnterEvent(QHoverEvent* event) override;
    void hoverLeaveEvent(QHoverEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    struct Capture;
    using Held = std::shared_ptr<Capture>;

    bool current(const Held& capture) const;
    bool inputReady() const;
    bool geometryReady() const;
    void updatePointer(const Held& capture, QPointF deliveredPosition,
                       Qt::KeyboardModifiers modifiers, bool movement);
    void completeMovement(const Held& capture, bool report);
    void restorePointer(const Held& capture) const;
    void finishCapture(bool cancelled);
    void observeWindow(QQuickWindow* window);
    void modifierKeysChanged(Qt::KeyboardModifiers modifiers);
    void setRangeFact(double& fact, double value);
    void configurationUpdated();
    void updateCursor();

    QPointer<QQuickItem> m_focusTarget;
    QPointer<QQuickWindow> m_window;
    QVector<QMetaObject::Connection> m_focusConnections;
    Held m_capture;
    qulonglong m_nextSerial {};
    double m_value { 0.5 };
    double m_minimum {};
    double m_maximum { 1.0 };
    double m_interval {};
    Style m_style { Style::RotaryVertical };
    Qt::MouseButtons m_blockedMovementButtons { Qt::NoButton };
    bool m_mirrored {};
    bool m_destroying {};
};

}
