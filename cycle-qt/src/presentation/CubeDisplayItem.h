#pragma once

#include <QList>
#include <QQuickPaintedItem>
#include <QVector3D>

namespace CycleQt {

class CubeDisplayItem : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(double time READ time WRITE setTime NOTIFY timeChanged)
    Q_PROPERTY(double red READ red WRITE setRed NOTIFY redChanged)
    Q_PROPERTY(double blue READ blue WRITE setBlue NOTIFY blueChanged)
    Q_PROPERTY(QList<QVector3D> corners READ corners WRITE setCorners NOTIFY cornersChanged)
    Q_PROPERTY(int selectedCorner READ selectedCorner WRITE setSelectedCorner NOTIFY selectedCornerChanged)
    Q_PROPERTY(bool linkTime READ linkTime WRITE setLinkTime NOTIFY linkTimeChanged)
    Q_PROPERTY(bool linkRed READ linkRed WRITE setLinkRed NOTIFY linkRedChanged)
    Q_PROPERTY(bool linkBlue READ linkBlue WRITE setLinkBlue NOTIFY linkBlueChanged)
    Q_PROPERTY(bool envelope READ envelope WRITE setEnvelope NOTIFY envelopeChanged)

public:
    explicit CubeDisplayItem(QQuickItem* parent = nullptr);

    double time() const { return m_time; }
    double red() const { return m_red; }
    double blue() const { return m_blue; }
    // Empty or eight actual lineVerts, x=time/y=red/z=blue; no synthetic selection.
    QList<QVector3D> corners() const { return m_corners; }
    int selectedCorner() const { return m_selectedCorner; }
    bool linkTime() const { return m_linkTime; }
    bool linkRed() const { return m_linkRed; }
    bool linkBlue() const { return m_linkBlue; }
    bool envelope() const { return m_envelope; }

    void setTime(double time);
    void setRed(double red);
    void setBlue(double blue);
    void setCorners(const QList<QVector3D>& corners);
    void setSelectedCorner(int corner);
    void setLinkTime(bool linked);
    void setLinkRed(bool linked);
    void setLinkBlue(bool linked);
    void setEnvelope(bool envelope);

    void paint(QPainter* painter) override;

Q_SIGNALS:
    void timeChanged();
    void redChanged();
    void blueChanged();
    void cornersChanged();
    void selectedCornerChanged();
    void linkTimeChanged();
    void linkRedChanged();
    void linkBlueChanged();
    void envelopeChanged();

private:
    bool m_linkTime {};
    bool m_linkRed {};
    bool m_linkBlue {};
    bool m_envelope {};
    int m_selectedCorner { -1 };
    double m_time {};
    double m_red {};
    double m_blue {};
    QList<QVector3D> m_corners;
};

}
