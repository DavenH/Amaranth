#include "EffectPanel.h"

#include <Definitions.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <App/Doc/Document.h>
#include <App/MeshLibrary.h>
#include <Curve/Rasterization/Rasterizer/FXRasterizer.h>
#include <Inter/PointListMutationAction.h>
#include <Util/Arithmetic.h>
#include <Thread/LockTracer.h>

#include "../Presentation/CurveViewportPresentation.h"
#include "../../Audio/Effects/IrModeller.h"

namespace {
    String describeEffectVertex(Vertex* vertex) {
        if (vertex == nullptr) {
            return "vertex=null";
        }

        return "vertex=" + String::toHexString((pointer_sized_int) vertex)
            + " time=" + String(vertex->values[Vertex::Time], 4)
            + " phase=" + String(vertex->values[Vertex::Phase], 4)
            + " amp=" + String(vertex->values[Vertex::Amp], 4)
            + " red=" + String(vertex->values[Vertex::Red], 4)
            + " blue=" + String(vertex->values[Vertex::Blue], 4)
            + " curve=" + String(vertex->values[Vertex::Curve], 4);
    }
}

EffectPanel::EffectPanel(SingletonRepo* repo, const String& name, bool haveVertZoom,
                         FXRasterizer* suppliedRasterizer) :
        Panel2D           (repo, name, true, haveVertZoom)
    ,   Interactor2D      (repo, name, Dimensions(Vertex::Phase, Vertex::Amp))
    ,   SingletonAccessor (repo, name)
    ,   ownedRasterizer   (suppliedRasterizer == nullptr
                            ? std::make_unique<FXRasterizer>(repo, name + "Rasterizer") : nullptr)
    ,   localRasterizer   (suppliedRasterizer != nullptr ? *suppliedRasterizer : *ownedRasterizer) {
    vertPadding  = 0;
    paddingLeft  = 0;
    paddingRight = 0;

    backgroundTimeRelevant = false;
    speedApplicable        = false;
    guideCurveApplicable       = false;

    colorA = EffectCurvePresentation::colour();
    colorB = EffectCurvePresentation::colour();

    if (ownedRasterizer != nullptr) {
        localRasterizer.setDims(dims);
    }
    setRasterizer(&localRasterizer);
    interactor = this;

    vertexProps = VertexPropertySpec::pointList();
}

bool EffectPanel::doCreateVertex() {
    bool succeeded = addNewCube(0, state.currentMouse.x, state.currentMouse.y, 0.f);

    vector<Vertex*>& selected = getSelected();

    if (state.currentVertex != nullptr) {
        selected.clear();
        selected.push_back(state.currentVertex);
        updateSelectionFrames();
    }

    flag(DidMeshChange) = succeeded;

    return succeeded;
}

void EffectPanel::init() {
    Panel2D::init();
    Interactor2D::init();
}

float EffectPanel::getDragMovementScale() {
    return 1.f;
}

void EffectPanel::performUpdate(UpdateType updateType) {
    repaint();
}

bool EffectPanel::addNewCube(float startTime, float x, float y, float curve) {
    ScopedLock sl(vertexLock);
    ignoreUnused(startTime);

    auto* mesh = getMesh();
    if (mesh == nullptr) {
        return false;
    }
    auto vertex = std::make_unique<Vertex>(x, y);
    vertex->values[Vertex::Curve] = curve;
    auto* inserted = vertex.get();
    auto mutation = PointListMutation::prepareAppend(*mesh, std::move(vertex));
    if (!mutation || !(suspendUndo ? mutation->redo(*mesh)
                                  : PointListMutationAction::apply(*this, std::move(*mutation)))) {
        return false;
    }
    state.currentVertex = inserted;

    DBG(getName() + "::addNewVertex"
        + " mesh=" + String::toHexString((pointer_sized_int) getMesh())
        + " count=" + String(mesh->getNumVerts())
        + " click=(" + String(x, 4) + "," + String(y, 4) + ") "
        + describeEffectVertex(inserted));

    return true;
}

bool EffectPanel::isMeshEnabled() const {
    return isEffectEnabled();
}
