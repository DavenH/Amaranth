#pragma once

#include <array>
#include <thread>
#include <vector>

#include <QColor>
#include <QImage>
#include <QPointF>
#include <QQuickPaintedItem>
#include <QStringList>

#include <UI/Presentation/ModMatrixPresentation.h>
#include <Util/StringFunction.h>

#include "NativeControlText.h"

namespace CycleQt {

class ModulationBackdropItem : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(QStringList inputNames READ inputNames WRITE setInputNames NOTIFY inputNamesChanged)
    Q_PROPERTY(QStringList outputNames READ outputNames WRITE setOutputNames NOTIFY outputNamesChanged)
    Q_PROPERTY(QPointF scrollOffset READ scrollOffset WRITE setScrollOffset NOTIFY scrollOffsetChanged)
    Q_PROPERTY(int cellSize READ cellSize CONSTANT)
    Q_PROPERTY(int utilityCount READ utilityCount CONSTANT)
    Q_PROPERTY(QColor utilityColor READ utilityColor CONSTANT)

public:
    explicit ModulationBackdropItem(QQuickItem* parent = nullptr);

    QStringList inputNames() const { return m_inputNames; }
    QStringList outputNames() const { return m_outputNames; }
    QPointF scrollOffset() const { return m_scrollOffset; }
    static int cellSize() { return ModMatrixPresentation::gridSize; }
    static int utilityCount() { return CycleDsp::ModulationIds::utilityCount; }
    static QColor utilityColor();

    void setInputNames(const QStringList& names);
    void setOutputNames(const QStringList& names);
    void setScrollOffset(const QPointF& offset);
    void paint(QPainter* painter) override;
    Q_INVOKABLE QString utilityDescription(int index, double value) const;

Q_SIGNALS:
    void inputNamesChanged();
    void outputNamesChanged();
    void scrollOffsetChanged();

private:
    struct TextCache {
        void prepare(const QString& source, qreal fontHeight);

        QString text;
        qreal height {};
        std::thread::id paintThread;
        NativeControlText::Layout shaped;
    };

    void drawTitles(QPainter& painter, const ModMatrixPresentation::Labels& labels);
    void drawSources(QPainter& painter, const ModMatrixPresentation::Labels& labels);
    void drawDestinations(QPainter& painter, const ModMatrixPresentation::Labels& labels);

    QPointF m_scrollOffset;
    QStringList m_inputNames;
    QStringList m_outputNames;
    mutable StringFunction m_consoleString;
    const QImage m_background;

    // Glyphs are prepared and reused on the painting thread, never in GUI setters.
    std::array<TextCache, 3> m_titles;
    std::vector<TextCache> m_sources;
    std::vector<TextCache> m_destinations;
};

}
