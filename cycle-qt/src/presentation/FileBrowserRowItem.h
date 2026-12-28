#pragma once

#include <QDateTime>
#include <QQuickPaintedItem>
#include <QString>

#include "NativeControlText.h"

namespace CycleQt {

// FolderListModel supplies owning row facts; painting performs no file access.
class FileBrowserRowItem : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(QString text READ text WRITE setText NOTIFY styleChanged)
    Q_PROPERTY(bool isDirectory READ isDirectory WRITE setIsDirectory NOTIFY styleChanged)
    Q_PROPERTY(bool selected READ selected WRITE setSelected NOTIFY styleChanged)
    Q_PROPERTY(int index READ index WRITE setIndex NOTIFY styleChanged)
    Q_PROPERTY(qint64 fileSize READ fileSize WRITE setFileSize NOTIFY styleChanged)
    Q_PROPERTY(QDateTime modified READ modified WRITE setModified NOTIFY styleChanged)

public:
    explicit FileBrowserRowItem(QQuickItem* parent = nullptr);
    QString text() const { return m_text; }
    bool isDirectory() const { return m_isDirectory; }
    bool selected() const { return m_selected; }
    int index() const { return m_index; }
    qint64 fileSize() const { return m_fileSize; }
    QDateTime modified() const { return m_modified; }
    void setText(const QString& text);
    void setIsDirectory(bool directory);
    void setSelected(bool selected);
    void setIndex(int index);
    void setFileSize(qint64 bytes);
    void setModified(const QDateTime& modified);
    void paint(QPainter* painter) override;

Q_SIGNALS:
    void styleChanged();

private:
    template<typename T>
    void assign(T& field, const T& value);

    QString m_text;
    bool m_isDirectory {};
    bool m_selected {};
    int m_index {};
    qint64 m_fileSize {};
    QDateTime m_modified;
    QString m_sizeDescription;
    QString m_timeDescription;
    NativeControlText::FittedText m_filenameText;
    NativeControlText::FittedText m_sizeText;
    NativeControlText::FittedText m_dateText;
};

}
