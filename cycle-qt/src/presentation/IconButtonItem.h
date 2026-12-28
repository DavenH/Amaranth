#pragma once

#include <QImage>
#include <QList>
#include <QPoint>
#include <QQuickPaintedItem>
#include <QRect>
#include <QUrl>

namespace CycleQt {

// Presentation facts only; no native hover/press/click/toggle state machine.
// Empty source selects the original atlas cell. sourceRect crops that selected image.
// TwoStateButton's different paint/interaction contract is deliberately not represented.
class IconButtonItem : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(QPoint iconCell READ iconCell WRITE setIconCell NOTIFY iconCellChanged)
    Q_PROPERTY(QUrl source READ source WRITE setSource NOTIFY sourceChanged)
    Q_PROPERTY(QRect sourceRect READ sourceRect WRITE setSourceRect NOTIFY sourceRectChanged)
    Q_PROPERTY(bool applicable READ applicable WRITE setApplicable NOTIFY applicableChanged)
    Q_PROPERTY(bool highlit READ highlit WRITE setHighlit NOTIFY highlitChanged)
    Q_PROPERTY(bool powered READ powered WRITE setPowered NOTIFY poweredChanged)
    Q_PROPERTY(bool hovered READ hovered WRITE setHovered NOTIFY hoveredChanged)
    Q_PROPERTY(bool pressed READ pressed WRITE setPressed NOTIFY pressedChanged)
    Q_PROPERTY(int pendingCount READ pendingCount WRITE setPendingCount NOTIFY pendingCountChanged)

public:
    explicit IconButtonItem(QQuickItem* parent = nullptr);

    QPoint iconCell() const { return m_iconCell; }
    QUrl source() const { return m_source; }
    QRect sourceRect() const { return m_sourceRect; }
    bool applicable() const { return m_applicable; }
    bool highlit() const { return m_highlit; }
    bool powered() const { return m_powered; }
    bool hovered() const { return m_hovered; }
    bool pressed() const { return m_pressed; }
    int pendingCount() const { return m_pendingCount; }

    void setIconCell(const QPoint& cell);
    void setSource(const QUrl& source);
    void setSourceRect(const QRect& rect);
    void setApplicable(bool value);
    void setHighlit(bool value);
    void setPowered(bool value);
    void setHovered(bool value);
    void setPressed(bool value);
    void setPendingCount(int count);

    void paint(QPainter* painter) override;
    // Independent optional pass, matching IconButton::paintOutline; never implicit in paint().
    void paintOutline(QPainter* painter);

Q_SIGNALS:
    void iconCellChanged();
    void sourceChanged();
    void sourceRectChanged();
    void applicableChanged();
    void highlitChanged();
    void poweredChanged();
    void hoveredChanged();
    void pressedChanged();
    void pendingCountChanged();

private:
    void prepareImage();

    bool m_applicable { true };
    bool m_highlit {};
    bool m_powered {};
    bool m_hovered {};
    bool m_pressed {};
    int m_pendingCount {};
    QPoint m_iconCell;
    QUrl m_source;
    QRect m_sourceRect;

    QImage m_atlas;
    QImage m_customImage;
    QImage m_image;
    QList<QImage> m_effectImages;
};

}
