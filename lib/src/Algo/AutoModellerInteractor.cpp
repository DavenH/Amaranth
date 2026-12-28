#include "AutoModeller.h"
#include "../Inter/Interactor2D.h"
#include "../Util/NumberUtils.h"

// Live C1 toolkit adapter. Numeric fitting must not link an Interactor or Panel
// merely because another frontend uses AutoModeller::modelToPath.
void AutoModeller::modelToInteractor(
        const Buffer<float> &buffer,
        Interactor2D *interactor,
        bool isCyclic,
        float leftOffset,
        float reduction) {
    if (buffer.empty()) {
        return;
    }
    const vector<Intercept> modelledPoints = modelToIntercepts(
            buffer,
            isCyclic,
            leftOffset,
            reduction);
    float startTime = interactor->getYellow();

    if (interactor->getMesh()) {
        interactor->setSuspendUndo(true);
        interactor->removeLinesInRange(Range(0.f, 1.f), interactor->getOffsetPosition(true));

        float y;
        for (const auto& point : modelledPoints) {
            y = point.y * 0.5f + 0.5f;
            NumberUtils::constrain<float>(y, 0.f, 1.f);

            interactor->addNewCube(startTime, point.x, y, point.shp);
        }

        interactor->setSuspendUndo(false);
    }
}
