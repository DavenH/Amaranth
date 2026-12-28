#include "AutoModeller.h"
#include "../Design/Updating/Updater.h"
#include "../Inter/Interactor2D.h"
#include "../UI/Panels/Panel.h"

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
