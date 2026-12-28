#include "EnvelopeInter3D.h"

#include "../Inter/EnvelopeInter2D.h"
#include "../Curve/Rasterization/Rasterizer/E3Rasterizer.h"
#include "../Util/CycleEnums.h"

EnvelopeInter3D::EnvelopeInter3D(SingletonRepo* repo) :
        Interactor3D(repo, "EnvelopeInter3D", Dimensions(Vertex::Red, Vertex::Phase, Vertex::Blue)),
        SingletonAccessor(repo, "EnvelopeInter3D") {
}

void EnvelopeInter3D::init() {
    Interactor3D::init();

    ignoresTime   = true;
    scratchesTime = false;
    updateSource  = UpdateSources::SourceEnvelope3D;
    layerType     = LayerGroups::GroupVolume;
    collisionDetector.setNonintersectingDimension(CollisionDetector::Key);

    vertexProps.isEnvelope                     = true;
    vertexProps.ampVsPhaseApplicable           = true;
    vertexProps.sliderApplicable[Vertex::Time] = false;
    vertexProps.dimensionNames.set(Vertex::Phase, "Time");
    vertexProps.dimensionNames.set(Vertex::Time, {});
}

Mesh* EnvelopeInter3D::getMesh() {
    return getObj(EnvelopeInter2D).getMesh();
}

MeshMembershipTarget EnvelopeInter3D::captureMeshMembershipTarget() {
    return Interactor::captureMeshMembershipTarget(getObj(EnvelopeInter2D).layerType);
}

void EnvelopeInter3D::updateRastDims() {
    getObj(E3Rasterizer).setDims(dims);
}
