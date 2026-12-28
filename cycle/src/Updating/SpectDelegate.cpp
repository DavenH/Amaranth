#include "JuceHeader.h"
#include <Definitions.h>
#include <Design/Updating/Updater.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>

#include "SpectDelegate.h"
#include "../App/SpectrumGraphicSource.h"
#include "../Curve/Rasterization/Rasterizer/GraphicRasterizer.h"
#include "../Util/CycleEnums.h"

SpectDelegate::SpectDelegate(SingletonRepo* repo) :
        SingletonAccessor(repo, "SpectDelegate") {
    updateName = name;
}

void SpectDelegate::performUpdate(UpdateType updateType) {
    switch (updateType) {
        case Repaint: break;
        case ReduceDetail:
        case RestoreDetail: {
            SpectrumGraphicSource source(*repo);
            source.setParameterDetail(source.currentGroup(), updateType == ReduceDetail);
            break;
        }

        case Update: {
            getSetting(MagnitudeDrawMode) ?
                getObj(SpectRasterizer).performUpdate(updateType) :
                getObj(PhaseRasterizer).performUpdate(updateType);
        }

        default:
            break;
    }
}
