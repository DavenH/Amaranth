#include <App/AppConstants.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Audio/SynthAudioSource.h>

#include "EnvelopeSurfaceGraphicSource.h"
#include "EnvelopeEditorState.h"
#include "../UI/Presentation/EnvelopeSurfacePresentation.h"
#include "../UI/VisualDsp.h"
#include "../Util/CycleEnums.h"

EnvelopeSurfaceGraphicSource::EnvelopeSurfaceGraphicSource(SingletonRepo& repository) : repo(repository) {
}

Rasterization::SnapshotView EnvelopeSurfaceGraphicSource::preparedSnapshot() const {
    const juce::ScopedLock sourceLock(repo.get<SynthAudioSource>("SynthAudioSource").getLock());
    const juce::ScopedLock calculationLock(repo.get<VisualDsp>("VisualDsp").getCalculationLock());
    return rasterizer.snapshotView();
}

int EnvelopeSurfaceGraphicSource::increment(bool detailReduced) {
    return detailReduced ? 6 : 1;
}

void EnvelopeSurfaceGraphicSource::prepareGrid(VisualDsp& visual,
        Rasterization::EnvelopeMorphSurfaceRasterizer& rasterizer, Grid& grid, Mesh* mesh,
        int width, int resolution, bool detailReduced, int primary, const MorphPosition& morph) {
    if (width <= 0) {
        grid.values.clear();
        grid.columns.clear();
        return;
    }
    ResizeParams params(width / increment(detailReduced), &grid.values, &grid.columns,
                        nullptr, nullptr, nullptr, nullptr, nullptr);
    params.setExtraParams(resolution, -1, -1, true);
    rasterizer.setMesh(mesh);
    visual.resizeArrays(params);
    rasterizer.setPrimaryViewDimension(primary);
    rasterizer.renderSurface(mesh, grid.columns, resolution, primary, morph);
}

std::shared_ptr<const EnvelopeSurfaceGraphicSource::Columns> EnvelopeSurfaceGraphicSource::prepare(
        int width, int primary, MorphPosition morph, bool detailReduced) {
    auto& settings = repo.get<Settings>("Settings");
    const int group = settings.getGlobalSetting(AppSettings::CurrentEnvGroup);
    if (primary == Vertex::Time || !EnvelopeEditorState(repo).hasGroup(group)) {
        return {};
    }
    const juce::ScopedLock sourceLock(repo.get<SynthAudioSource>("SynthAudioSource").getLock());
    auto& visual = repo.get<VisualDsp>("VisualDsp");
    const juce::ScopedLock calculationLock(visual.getCalculationLock());
    auto& library = repo.get<MeshLibrary>("MeshLibrary");
    const auto target = library.currentLayerTarget(group);
    auto* mesh = library.getCurrentMesh(group);
    morph.resetTime();
    const MorphPosition inputMorph = morph;
    rasterizer.setDims(EnvelopeSurfacePresentation::dimensions(primary));
    rasterizer.setMorphPosition(morph);
    const int resolution = repo.get<AppConstants>("AppConstants").getAppConstant(Constants::EnvResolution);
    prepareGrid(visual, rasterizer, grid, mesh, width, resolution, detailReduced, primary, rasterizer.getMorphPosition());
    auto output = std::make_shared<Columns>();
    output->target = target;
    output->primary = primary;
    output->width = width;
    output->baseMorph = rasterizer.getMorphPosition();
    output->inputMorph = inputMorph;
    output->detailReduced = detailReduced;
    if (!grid.values.empty()) {
        output->samples.assign(grid.values.get(), grid.values.get() + grid.values.size());
    }
    int offset = 0;
    for (const auto& column : grid.columns) {
        output->records.push_back({ offset, column.size(), column.x, column.midiKey,
                                    column.latency, column.averagePower });
        offset += column.size();
    }
    return output;
}
