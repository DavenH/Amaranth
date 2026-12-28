#pragma once

#include <memory>

#include <QQuickPaintedItem>
#include <QVariantList>
#include <QVariantMap>

#include <UI/Presentation/PresetBrowserPresentation.h>

namespace CycleQt {

class PresetBrowserRowItem : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(QVariantList columns READ columns WRITE setColumns NOTIFY columnsChanged)
    Q_PROPERTY(QVariantMap metadata READ metadata WRITE setMetadata NOTIFY metadataChanged)
    Q_PROPERTY(int rowIndex READ rowIndex WRITE setRowIndex NOTIFY rowIndexChanged)
    Q_PROPERTY(bool selected READ selected WRITE setSelected NOTIFY selectedChanged)
    Q_PROPERTY(qint64 nowMillis READ nowMillis WRITE setNowMillis NOTIFY nowMillisChanged)

public:
    explicit PresetBrowserRowItem(QQuickItem* parent = nullptr);

    QVariantList columns() const { return m_columns; }
    QVariantMap metadata() const { return m_metadata; }
    int rowIndex() const { return m_rowIndex; }
    bool selected() const { return m_selected; }
    qint64 nowMillis() const { return m_nowMillis; }

    void setColumns(const QVariantList& columns);
    void setMetadata(const QVariantMap& metadata);
    void setRowIndex(int index);
    void setSelected(bool selected);
    void setNowMillis(qint64 millis);
    void paint(QPainter* painter) override;

Q_SIGNALS:
    void columnsChanged();
    void metadataChanged();
    void rowIndexChanged();
    void selectedChanged();
    void nowMillisChanged();

protected:
    void geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) override;

private:
    void prepare();

    bool m_selected {};
    int m_rowIndex {};
    qint64 m_nowMillis {};
    QVariantList m_columns;
    QVariantMap m_metadata;
    // Selection and geometry changes must not decode/copy an unchanged tag list.
    DocumentDetails m_details;
    std::shared_ptr<const PresetBrowserPresentation::Row> m_row;
};

}
