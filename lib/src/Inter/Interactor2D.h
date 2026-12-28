#pragma once

#include <memory>

#include "Interactor.h"
#include "../Obj/MorphPosition.h"

class Panel2D;
class AutoModeller;

class Interactor2D:
    public Interactor {
public:
    Interactor2D(SingletonRepo* repo, const String& name, const Dimensions& d);
    ~Interactor2D() override;

    void doExtraMouseMove(const MouseEvent& e) override;
    void doExtraMouseMoveAt(Point<int> localPos) override;
    void removeLinesInRange(Range<float> phsRange, const MorphPosition& pos);
    void setSuspendUndo(bool suspend) { suspendUndo = suspend; }
    float getVertexClickProximityThres() override;

    bool doCreateVertex() override;
    bool locateClosestElement() override;
    Range<float> getVertexPhaseLimits(Vertex* vert) override;

    void commitPath(const MouseEvent& e) override;
    void doExtraMouseDrag(const MouseEvent& e) override;
    void doReshapeCurve(const MouseEvent& e) override;
    void mouseDoubleClick (const MouseEvent& e) override;
    virtual float getCurveProximityThreshold() const { return 7.f; }

protected:
    virtual MorphPosition selectionMorphPosition() { return getModPosition(); }
    virtual bool commitSpecializedPencilCreate(const std::vector<Intercept>&, const MorphPosition&) { return false; }
    Range<float> adjacentVertexPhaseLimits(Vertex* vert);

private:
    bool commitHiddenPencilCreate(const std::vector<Intercept>& fitted, const MorphPosition& morph);
    std::unique_ptr<AutoModeller> pencilModeller;

    int curveIndexForClosestIntercept(
            const std::vector<Intercept>& intercepts,
            float x,
            int paddingSize) const;
    int curveIndexForWaveIndex(const std::vector<Curve>& curves, int waveIndex) const;
};
