#pragma once

#include <array>

#include <QImage>
#include <QPoint>
#include <QQuickPaintedItem>
#include <QUrl>

namespace CycleQt {

// Externally supplied presentation facts only. The legacy toggle/message/click owner is separate.
// Empty source selects its original atlas cell; explicit sources support qrc and local images.
// buttonState: zero selects First, every other value selects Second; QQuickItem::state is untouched.
class TwoStateButtonItem : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(QPoint firstIconCell READ firstIconCell WRITE setFirstIconCell NOTIFY firstIconCellChanged)
    Q_PROPERTY(QPoint secondIconCell READ secondIconCell WRITE setSecondIconCell NOTIFY secondIconCellChanged)
    Q_PROPERTY(QUrl firstSource READ firstSource WRITE setFirstSource NOTIFY firstSourceChanged)
    Q_PROPERTY(QUrl secondSource READ secondSource WRITE setSecondSource NOTIFY secondSourceChanged)
    Q_PROPERTY(int buttonState READ buttonState WRITE setButtonState NOTIFY buttonStateChanged)

public:
    explicit TwoStateButtonItem(QQuickItem* parent = nullptr);

    QPoint firstIconCell() const { return m_cells[0]; }
    QPoint secondIconCell() const { return m_cells[1]; }
    QUrl firstSource() const { return m_sources[0]; }
    QUrl secondSource() const { return m_sources[1]; }
    int buttonState() const { return m_buttonState; }

    void setFirstIconCell(const QPoint& cell);
    void setSecondIconCell(const QPoint& cell);
    void setFirstSource(const QUrl& source);
    void setSecondSource(const QUrl& source);
    void setButtonState(int state);

    void paint(QPainter* painter) override;
    // The inherited legacy outline is an independent optional pass, never part of paint().
    void paintOutline(QPainter* painter);

Q_SIGNALS:
    void firstIconCellChanged();
    void secondIconCellChanged();
    void firstSourceChanged();
    void secondSourceChanged();
    void buttonStateChanged();

private:
    bool setIconCell(int index, const QPoint& cell);
    bool setSource(int index, const QUrl& source);

    int m_buttonState {};
    std::array<QPoint, 2> m_cells {{ { 0, 0 }, { 3, 0 } }};
    std::array<QUrl, 2> m_sources;
    QImage m_atlas;
    std::array<QImage, 2> m_images;
};

}
