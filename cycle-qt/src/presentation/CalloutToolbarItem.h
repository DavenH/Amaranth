#pragma once

#include <vector>

#include <QImage>
#include <QQuickPaintedItem>
#include <QRectF>
#include <QTimer>
#include <QVariantList>

#include <UI/Presentation/CalloutPresentation.h>
#include <UI/Presentation/GeneralControlsPresentation.h>

namespace CycleQt {

// Shared native callout transport; concrete toolbar items supply immutable facts.
class CalloutToolbarItem : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(QRectF calloutRect READ calloutRect NOTIFY layoutChanged)
    Q_PROPERTY(QRectF captionRect READ captionRect NOTIFY layoutChanged)
    Q_PROPERTY(bool collapsed READ collapsed NOTIFY layoutChanged)
    Q_PROPERTY(bool popupVisible READ popupVisible NOTIFY popupVisibleChanged)
    Q_PROPERTY(QPointF popupOffset READ popupOffset CONSTANT)
    Q_PROPERTY(QSizeF popupSize READ popupSize CONSTANT)
    Q_PROPERTY(QVariantList buttons READ buttons CONSTANT)

public:
    struct Spec {
        GeneralControlsPresentation::Cluster cluster;
        juce::Point<int> triggerCell;
        std::vector<GeneralControlsPresentation::Button> buttons;
        int slots;
        bool paintBackground;
    };

    QRectF calloutRect() const;
    QRectF captionRect() const;
    bool collapsed() const { return m_callout.retracted; }
    bool popupVisible() const { return m_interaction.visible; }
    QPointF popupOffset() const;
    QSizeF popupSize() const;
    QVariantList buttons() const;
    Q_INVOKABLE QRectF inlineButtonRect(int index) const;
    Q_INVOKABLE QRectF popupButtonRect(int index) const;
    Q_INVOKABLE void triggerEntered();
    Q_INVOKABLE void triggerExited();
    Q_INVOKABLE void popupEntered();
    Q_INVOKABLE void popupExited();
    Q_INVOKABLE void closePopup();
    void paint(QPainter* painter) override;

Q_SIGNALS:
    void layoutChanged();
    void popupVisibleChanged();

protected:
    CalloutToolbarItem(Spec spec, QQuickItem* parent);
    void geometryChange(const QRectF& next, const QRectF& previous) override;

private:
    void refreshLayout();
    void apply(CalloutPresentation::Event event);

    const Spec m_spec;
    QTimer m_hideTimer;
    QImage m_background;
    QImage m_atlas;
    GeneralControlsPresentation::Frame m_frame;
    CalloutPresentation::Frame m_callout;
    CalloutPresentation::Popup m_popup;
    CalloutPresentation::Interaction m_interaction;
};

}
