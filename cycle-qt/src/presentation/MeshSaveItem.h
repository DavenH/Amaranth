#pragma once

#include <QFont>
#include <QPointF>
#include <QQuickPaintedItem>
#include <QRectF>
#include <QString>

#include <UI/Presentation/MeshSelectorPresentation.h>

#include "NativeControlText.h"

namespace CycleQt {

class MeshSaveItem : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(QRectF folderRect READ folderRect NOTIFY layoutChanged)
    Q_PROPERTY(QRectF nameRect READ nameRect NOTIFY layoutChanged)
    Q_PROPERTY(QRectF saveRect READ saveRect NOTIFY layoutChanged)
    Q_PROPERTY(QFont editorFont READ editorFont CONSTANT)
    Q_PROPERTY(qreal placementInset READ placementInset CONSTANT)
    Q_PROPERTY(QPointF targetPoint READ targetPoint WRITE setTargetPoint NOTIFY layoutChanged)
    Q_PROPERTY(QString folder READ folder WRITE setFolder NOTIFY styleChanged)
    Q_PROPERTY(QString name READ name WRITE setName NOTIFY styleChanged)
    Q_PROPERTY(bool folderEditing READ folderEditing WRITE setFolderEditing NOTIFY styleChanged)
    Q_PROPERTY(bool nameEditing READ nameEditing WRITE setNameEditing NOTIFY styleChanged)
    Q_PROPERTY(bool saveHovered READ saveHovered WRITE setSaveHovered NOTIFY styleChanged)
    Q_PROPERTY(bool saveFocused READ saveFocused WRITE setSaveFocused NOTIFY styleChanged)

public:
    explicit MeshSaveItem(QQuickItem* parent = nullptr);
    QRectF folderRect() const;
    QRectF nameRect() const;
    QRectF saveRect() const;
    QFont editorFont() const;
    qreal placementInset() const { return m_style.placementInset; }
    QPointF targetPoint() const { return m_targetPoint; }
    QString folder() const { return m_folder; }
    QString name() const { return m_name; }
    bool folderEditing() const { return m_folderEditing; }
    bool nameEditing() const { return m_nameEditing; }
    bool saveHovered() const { return m_saveHovered; }
    bool saveFocused() const { return m_saveFocused; }
    void setTargetPoint(const QPointF& point);
    void setFolder(const QString& text);
    void setName(const QString& text);
    void setFolderEditing(bool value);
    void setNameEditing(bool value);
    void setSaveHovered(bool value);
    void setSaveFocused(bool value);
    void paint(QPainter* painter) override;

Q_SIGNALS:
    void layoutChanged();
    void styleChanged();

protected:
    void geometryChange(const QRectF& next, const QRectF& previous) override;

private:
    template<typename T>
    void assign(T& field, const T& value);
    void refreshLayout();
    void paintEditor(QPainter& painter, const QString& text, const juce::Rectangle<int>& bounds,
                     bool editing, NativeControlText::FittedText& fitted);

    bool m_folderEditing {};
    bool m_nameEditing {};
    bool m_saveHovered {};
    bool m_saveFocused {};
    QPointF m_targetPoint { 110, 0 };
    QString m_folder;
    QString m_name;
    MeshSelectorPresentation::SaveStyle m_style;
    MeshSelectorPresentation::SaveFrame m_frame;
    juce::Path m_outline;
    NativeControlText::FittedText m_folderText;
    NativeControlText::FittedText m_nameText;
};

}
