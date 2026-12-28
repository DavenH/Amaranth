#pragma once

#include <QObject>
#include <QVariantMap>

#include <App/CycleVisualOptions.h>

class CycleEngineBootstrap;

namespace CycleQt {

// App-global preferences: no preset subscription, context token or document edit.
class VisualSettingsModel final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantMap windowFacts READ windowFacts CONSTANT)
    Q_PROPERTY(QVariantMap captions READ captions CONSTANT)
    Q_PROPERTY(int minimumContentHeight READ minimumContentHeight CONSTANT)
    Q_PROPERTY(bool snapToGrid READ snapToGrid NOTIFY changed)
    Q_PROPERTY(bool preventLineCollisions READ preventLineCollisions NOTIFY changed)
    Q_PROPERTY(bool updateGraphicsDuringDrags READ updateGraphicsDuringDrags NOTIFY changed)
    Q_PROPERTY(bool selectWithRightClick READ selectWithRightClick NOTIFY changed)
    Q_PROPERTY(bool nativeFileDialogs READ nativeFileDialogs NOTIFY changed)

public:
    explicit VisualSettingsModel(CycleEngineBootstrap& engine, QObject* parent = nullptr);

    static QVariantMap windowFacts();
    static QVariantMap captions();
    static int minimumContentHeight();
    bool snapToGrid() const { return m_facts.snapMode == 1; }
    bool preventLineCollisions() const { return m_facts.collisionDetection == 1; }
    bool updateGraphicsDuringDrags() const { return m_facts.updateGfxRealtime == 1; }
    bool selectWithRightClick() const { return m_facts.selectWithRight == 1; }
    bool nativeFileDialogs() const { return m_facts.nativeDialogs == 1; }

    Q_INVOKABLE static QVariantMap layout(int width, int height);
    Q_INVOKABLE void refresh();
    Q_INVOKABLE void setSnapToGrid(bool checked);
    Q_INVOKABLE void setPreventLineCollisions(bool checked);
    Q_INVOKABLE void setUpdateGraphicsDuringDrags(bool checked);
    Q_INVOKABLE void setSelectWithRightClick(bool checked);
    Q_INVOKABLE void setNativeFileDialogs(bool checked);
    Q_INVOKABLE bool useNativeChooser(bool forDirectory) const;

Q_SIGNALS:
    void changed();

private:
    CycleVisualOptions m_options;
    CycleVisualOptions::Facts m_facts {};
};

}
