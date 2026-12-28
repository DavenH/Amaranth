#include <QDateTime>

#include "PresetBrowserPainting.h"
#include "PresetBrowserRowItem.h"

namespace CycleQt {
namespace {

DocumentDetails decodeMetadata(const QVariantMap& values) {
    const auto readString = [&values](const char* key) {
        return juce::String::fromUTF8(values.value(QLatin1String(key)).toString().toUtf8().constData());
    };
    DocumentDetails result;
    result.setName(readString("name"));
    result.setAuthor(readString("author"));
    result.setPack(readString("pack"));
    juce::StringArray tags;
    for (const auto& tag : values.value(QStringLiteral("tags")).toStringList()) {
        tags.add(juce::String::fromUTF8(tag.toUtf8().constData()));
    }
    result.setTags(tags);
    result.setDateMillis(values.value(QStringLiteral("dateMillis")).toLongLong());
    result.setModifiedMillis(values.value(QStringLiteral("modifiedMillis")).toLongLong());
    result.setRevision(values.value(QStringLiteral("revision"), -1).toInt());
    result.setSizeBytes(values.value(QStringLiteral("sizeBytes")).toInt());
    result.setProductVersion(values.value(QStringLiteral("productVersion")).toDouble());
    result.setRating(values.value(QStringLiteral("rating")).toDouble());
    result.setNewlyDownloaded(values.value(QStringLiteral("newlyDownloaded")).toBool());
    return result;
}

}

PresetBrowserRowItem::PresetBrowserRowItem(QQuickItem* parent) :
        QQuickPaintedItem (parent)
    ,   m_nowMillis       (QDateTime::currentMSecsSinceEpoch()) {
    PresetBrowserPainting::initialize(*this);
    m_details = decodeMetadata(m_metadata);
    setImplicitSize(PresetBrowserPresentation::preferredWidth - 8, PresetBrowserPresentation::rowHeight);
    prepare();
}

void PresetBrowserRowItem::setColumns(const QVariantList& columns) {
    if (m_columns == columns) {
        return;
    }
    m_columns = columns;
    prepare();
    Q_EMIT columnsChanged();
}

void PresetBrowserRowItem::setMetadata(const QVariantMap& metadata) {
    if (m_metadata == metadata) {
        return;
    }
    m_metadata = metadata;
    m_details = decodeMetadata(m_metadata);
    prepare();
    Q_EMIT metadataChanged();
}

void PresetBrowserRowItem::setRowIndex(int index) {
    if (m_rowIndex == index) {
        return;
    }
    m_rowIndex = index;
    prepare();
    Q_EMIT rowIndexChanged();
}

void PresetBrowserRowItem::setSelected(bool selected) {
    if (m_selected == selected) {
        return;
    }
    m_selected = selected;
    prepare();
    Q_EMIT selectedChanged();
}

void PresetBrowserRowItem::setNowMillis(qint64 millis) {
    if (m_nowMillis == millis) {
        return;
    }
    m_nowMillis = millis;
    prepare();
    Q_EMIT nowMillisChanged();
}

void PresetBrowserRowItem::geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) {
    QQuickPaintedItem::geometryChange(newGeometry, oldGeometry);
    if (newGeometry.size() != oldGeometry.size()) {
        prepare();
    }
}

void PresetBrowserRowItem::prepare() {
    const auto columns = PresetBrowserPainting::columns(m_columns, PresetBrowserPainting::pixelExtent(width()));
    m_row = std::make_shared<const PresetBrowserPresentation::Row>(PresetBrowserPresentation::row(
            m_details, columns, PresetBrowserPainting::pixelExtent(height()), m_rowIndex, m_selected, m_nowMillis));
    update();
}

void PresetBrowserRowItem::paint(QPainter* painter) {
    // Qt's synchronization blocks GUI setters; painting holds only an owning prepared value.
    const auto row = m_row;
    if (row != nullptr) {
        PresetBrowserPainting::row(*painter, boundingRect(), *row);
    }
}

}
