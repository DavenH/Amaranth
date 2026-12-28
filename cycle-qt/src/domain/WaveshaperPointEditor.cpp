#include <utility>

#include <App/AppConstants.h>
#include <App/CycleLayerGroups.h>
#include <App/SingletonRepo.h>
#include <Util/CycleEnums.h>

#include "WaveshaperPointEditor.h"
#include "WaveshaperEditSource.h"

namespace CycleQt {

WaveshaperPointEditor::WaveshaperPointEditor(SingletonRepo& repo, SessionHistory& history,
                                         std::function<void(const Change&)> changed) :
        FlatPointEditor(repo, history,
                { LayerGroups::GroupWaveshaper, { 0.f, 1.f }, { 0.f, 1.f },
                  repo.get<AppConstants>("AppConstants").getRealAppConstant(Constants::WaveshaperPadding) },
                waveshaperEditSource(repo, std::move(changed))) {
}

}
