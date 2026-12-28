#pragma once

#include <QQuickFramebufferObject>

class SurfaceViewport : public QQuickFramebufferObject {
    Q_OBJECT
    Q_PROPERTY(double yaw READ yaw WRITE setYaw NOTIFY yawChanged)
    Q_PROPERTY(double pitch READ pitch WRITE setPitch NOTIFY pitchChanged)
    Q_PROPERTY(double distance READ distance WRITE setDistance NOTIFY distanceChanged)
    Q_PROPERTY(double heightScale READ heightScale WRITE setHeightScale NOTIFY heightScaleChanged)
    Q_PROPERTY(double phase READ phase WRITE setPhase NOTIFY phaseChanged)
    Q_PROPERTY(bool wireframe READ wireframe WRITE setWireframe NOTIFY wireframeChanged)

public:
    explicit SurfaceViewport(QQuickItem* parent = nullptr);

    Renderer* createRenderer() const override;

    double yaw() const { return m_yaw; }
    double pitch() const { return m_pitch; }
    double distance() const { return m_distance; }
    double heightScale() const { return m_heightScale; }
    double phase() const { return m_phase; }
    bool wireframe() const { return m_wireframe; }

    void setYaw(double value);
    void setPitch(double value);
    void setDistance(double value);
    void setHeightScale(double value);
    void setPhase(double value);
    void setWireframe(bool value);

signals:
    void yawChanged();
    void pitchChanged();
    void distanceChanged();
    void heightScaleChanged();
    void phaseChanged();
    void wireframeChanged();

private:
    bool m_wireframe = false;
    double m_yaw = -25.0;
    double m_pitch = 35.0;
    double m_distance = 5.2;
    double m_heightScale = 0.65;
    double m_phase = 0.0;
};
