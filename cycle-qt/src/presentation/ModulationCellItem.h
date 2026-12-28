#pragma once

#include <QImage>
#include <QQuickPaintedItem>

#include <Audio/CycleDsp/ModulationTypes.h>

namespace CycleQt {

class ModulationCellItem : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(int dimension READ dimension WRITE setDimension NOTIFY dimensionChanged)
    Q_PROPERTY(int row READ row WRITE setRow NOTIFY rowChanged)
    Q_PROPERTY(int column READ column WRITE setColumn NOTIFY columnChanged)
    Q_PROPERTY(int rowCount READ rowCount WRITE setRowCount NOTIFY rowCountChanged)
    Q_PROPERTY(int columnCount READ columnCount WRITE setColumnCount NOTIFY columnCountChanged)
    Q_PROPERTY(bool pressed READ pressed WRITE setPressed NOTIFY pressedChanged)
    Q_PROPERTY(bool editable READ editable WRITE setEditable NOTIFY editableChanged)

public:
    enum Dimension {
        None = CycleDsp::ModulationIds::NullDim,
        Yellow = CycleDsp::ModulationIds::YellowDim,
        Red = CycleDsp::ModulationIds::RedDim,
        Blue = CycleDsp::ModulationIds::BlueDim
    };
    Q_ENUM(Dimension)

    explicit ModulationCellItem(QQuickItem* parent = nullptr);

    int dimension() const { return m_dimension; }
    int row() const { return m_row; }
    int column() const { return m_column; }
    int rowCount() const { return m_rowCount; }
    int columnCount() const { return m_columnCount; }
    bool pressed() const { return m_pressed; }
    bool editable() const { return m_editable; }

    void setDimension(int dimension);
    void setRow(int row);
    void setColumn(int column);
    void setRowCount(int count);
    void setColumnCount(int count);
    void setPressed(bool pressed);
    void setEditable(bool editable);
    void paint(QPainter* painter) override;

Q_SIGNALS:
    void dimensionChanged();
    void rowChanged();
    void columnChanged();
    void rowCountChanged();
    void columnCountChanged();
    void pressedChanged();
    void editableChanged();

private:
    bool m_pressed {};
    bool m_editable {};
    int m_dimension { None };
    int m_row {};
    int m_column {};
    int m_rowCount {};
    int m_columnCount {};
    const QImage m_lock;
};

}
