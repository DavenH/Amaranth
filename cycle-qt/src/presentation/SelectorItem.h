#pragma once

#include <QImage>
#include <QPointF>
#include <QQuickPaintedItem>
#include <QRectF>

#include <UI/Presentation/SelectorInput.h>
#include <UI/Presentation/SelectorPresentation.h>

namespace CycleQt {

// Native event/paint translation over original selector recipes. Owning domain
// targets and commands stay in the borrowing QML/model protocol.
class SelectorItem : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(int currentIndex READ currentIndex WRITE setCurrentIndex NOTIFY currentIndexChanged)
    Q_PROPERTY(int count READ count WRITE setCount NOTIFY countChanged)
    Q_PROPERTY(int previewIndex READ previewIndex NOTIFY previewChanged)
    Q_PROPERTY(bool dragging READ dragging NOTIFY draggingChanged)
    Q_PROPERTY(qreal wheelStepThreshold READ wheelStepThreshold WRITE setWheelStepThreshold NOTIFY wheelStepThresholdChanged)
    Q_PROPERTY(QRectF topArrowRect READ topArrowRect NOTIFY layoutChanged)
    Q_PROPERTY(QRectF bottomArrowRect READ bottomArrowRect NOTIFY layoutChanged)

public:
    explicit SelectorItem(QQuickItem* parent = nullptr);

    int currentIndex() const { return m_current; }
    int count() const { return m_count; }
    int previewIndex() const;
    bool dragging() const { return m_dragging; }
    qreal wheelStepThreshold() const { return m_threshold; }
    QRectF topArrowRect() const;
    QRectF bottomArrowRect() const;
    void setCurrentIndex(int current);
    void setCount(int count);
    void setWheelStepThreshold(qreal threshold);
    Q_INVOKABLE void cancelInput();
    void paint(QPainter* painter) override;

Q_SIGNALS:
    void currentIndexChanged();
    void countChanged();
    void previewChanged();
    void draggingChanged();
    void wheelStepThresholdChanged();
    void layoutChanged();
    void inputStarted();
    void inputFinished();
    void selectionRequested(int index);
    void menuRequested(const QPointF& position);
    void feedbackRequested(bool preview);

protected:
    void geometryChange(const QRectF& next, const QRectF& previous) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseUngrabEvent() override;
    void wheelEvent(QWheelEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void focusOutEvent(QFocusEvent* event) override;
    void hoverEnterEvent(QHoverEvent* event) override;

private:
    bool beginInput(bool pointer);
    void finishInput(bool submit);
    bool previewChangedAndFeedback();

    int m_current {};
    int m_count {};
    int m_inputCurrent {};
    int m_inputCount {};
    bool m_inputActive {};
    bool m_dragging {};
    qreal m_pressY {};
    qreal m_threshold { SelectorInput::layerWheelThreshold };
    SelectorInput::State m_state;
    SelectorPresentation::Frame m_frame;
    QImage m_arrows;
};

}
