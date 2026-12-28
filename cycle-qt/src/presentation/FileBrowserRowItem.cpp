#include <QLinearGradient>
#include <QPainter>

#include <UI/Presentation/FileBrowserPresentation.h>

#include "FileBrowserRowItem.h"

namespace CycleQt {
namespace {

QRectF nativeRect(const juce::Rectangle<int>& bounds) {
    return { qreal(bounds.getX()), qreal(bounds.getY()), qreal(bounds.getWidth()), qreal(bounds.getHeight()) };
}

QColor nativeColour(juce::Colour colour) {
    return QColor::fromRgba(colour.getARGB());
}

}

FileBrowserRowItem::FileBrowserRowItem(QQuickItem* parent) : QQuickPaintedItem(parent) {
    setImplicitHeight(FileBrowserPresentation::rowHeight);
    setAcceptedMouseButtons(Qt::NoButton);
    setOpaquePainting(true);
    setClip(true);
    setFileSize(0);
}

template<typename T>
void FileBrowserRowItem::assign(T& field, const T& value) {
    if (field != value) {
        field = value;
        update();
        Q_EMIT styleChanged();
    }
}

void FileBrowserRowItem::setText(const QString& text) { assign(m_text, text); }
void FileBrowserRowItem::setIsDirectory(bool directory) { assign(m_isDirectory, directory); }
void FileBrowserRowItem::setSelected(bool selected) { assign(m_selected, selected); }
void FileBrowserRowItem::setIndex(int index) { assign(m_index, index); }

void FileBrowserRowItem::setFileSize(qint64 bytes) {
    if (m_fileSize != bytes || m_sizeDescription.isEmpty()) {
        m_fileSize = bytes;
        m_sizeDescription = QString::fromStdString(juce::File::descriptionOfSizeInBytes(bytes).toStdString());
        update();
        Q_EMIT styleChanged();
    }
}

void FileBrowserRowItem::setModified(const QDateTime& modified) {
    if (m_modified != modified) {
        m_modified = modified;
        m_timeDescription = modified.isValid()
                ? QString::fromStdString(juce::Time(modified.toMSecsSinceEpoch()).formatted("%d %b '%y %H:%M").toStdString())
                : QString();
        update();
        Q_EMIT styleChanged();
    }
}

void FileBrowserRowItem::paint(QPainter* painter) {
    const auto row = FileBrowserPresentation::row(int(width()), int(height()), m_isDirectory, m_selected, m_index);
    QLinearGradient background(row.background.point1.x, row.background.point1.y,
            row.background.point2.x, row.background.point2.y);
    for (int index = 0; index < row.background.getNumColours(); ++index) {
        background.setColorAt(row.background.getColourPosition(index), nativeColour(row.background.getColour(index)));
    }
    painter->fillRect(boundingRect(), background);
    if (!row.columns) {
        m_filenameText.draw(*painter, m_text, nativeRect(row.filename), row.filenameHeight,
                nativeColour(row.filenameInk), false, NativeControlText::Face::DefaultSans,
                juce::Font::getDefaultMinimumHorizontalScaleFactor());
        return;
    }

    const auto filename = NativeControlText::layout(m_text, row.filenameHeight, NativeControlText::Face::DefaultSans);
    const auto bounds = nativeRect(row.filename);
    painter->save();
    painter->setClipRect(bounds, Qt::IntersectClip);
    NativeControlText::draw(*painter, filename,
            { bounds.x(), bounds.y() + (bounds.height() - filename.metrics.height) / 2 + filename.metrics.ascent },
            nativeColour(row.filenameInk));
    painter->restore();
    const auto detailInk = nativeColour(row.detailInk);
    m_sizeText.draw(*painter, m_sizeDescription, nativeRect(row.size), 7.4f, detailInk, true);
    m_dateText.draw(*painter, m_timeDescription, nativeRect(row.date), 7.4f, detailInk, true);
}

}
