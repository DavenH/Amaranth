#include <App/Settings.h>
#include <Util/CycleEnums.h>

#include "SurfaceScalarSources.h"

namespace CycleQt::SurfaceScalarSources {
namespace {

VertexScalarContext::Preparation prepareTime(TimeGraphicSource& source,
        const MeshLibrary::LayerTarget& target, const Mesh* expected, bool global, TimeAccess access) {
    if (access == TimeAccess::CapturedBinding && !source.isPreparedBinding(target, expected)) {
        return { false, false, GraphicRefreshRoute::Global };
    }
    const auto publication = source.prepareBoundEdit(expected);
    const bool ready = publication.status == TimeGraphicSource::Status::Ready
            || publication.status == TimeGraphicSource::Status::Empty;
    return { ready, global, access == TimeAccess::CapturedBinding
            ? GraphicRefreshRoute::Global : GraphicRefreshRoute::Target };
}

VertexScalarContext::Preparation prepareSpectrum(SpectrumGraphicSource& source,
        const MeshLibrary::LayerTarget& target, const Mesh* expected, bool global) {
    if (!source.isBoundTo(target, expected)) {
        return { false, false, GraphicRefreshRoute::Target };
    }
    const auto publication = source.prepareBoundEdit(target, expected);
    const bool ready = publication.status == SpectrumGraphicSource::Status::Ready
            || publication.status == SpectrumGraphicSource::Status::Empty;
    return { ready, global, GraphicRefreshRoute::Target };
}

VertexScalarSource componentSource(juce::Range<float> phaseLimits) {
    VertexScalarSource result;
    result.spec = VertexPropertySpec::componentMesh();
    result.limits.fill({ 0.f, 1.f });
    result.limits[Vertex::Phase] = phaseLimits;
    result.guideGraphics = GraphicRefreshRoute::Global;
    return result;
}

}

VertexScalarSource time(TimeGraphicSource source, const MeshLibrary::LayerTarget& target,
                        Mesh* expected, Settings& settings, TimeAccess access) {
    auto result = componentSource({ 0.f, TimeGraphicSource::authoringPhaseMaximum });
    result.active = [source]() mutable { return source.isCurrentActive(); };
    result.detail = [source, target, expected, access](bool reduced) mutable {
        if (access == TimeAccess::RenderRole || source.isPreparedBinding(target, expected)) {
            source.setParameterDetail(reduced);
        }
    };
    result.prepare = [source, target, expected, access](bool) mutable {
        return prepareTime(source, target, expected, true, access);
    };
    result.gainValue = [source, target, expected, settingsSource = &settings, access]() mutable {
        const bool global = source.isCurrentActive()
                && settingsSource->getGlobalSettingValue(AppSettings::UpdateGfxRealtime) != 0;
        return prepareTime(source, target, expected, global, access);
    };
    result.gainEnd = [source, target, expected, access]() mutable {
        return prepareTime(source, target, expected, true, access);
    };
    return result;
}

VertexScalarSource spectrum(SpectrumGraphicSource source,
        const SpectrumGraphicSource::Publication& publication, Mesh* expected, Settings& settings, Prepare prepare) {
    auto result = componentSource({ publication.frequencyMinimum, publication.frequencyMaximum });
    result.guideGraphics = GraphicRefreshRoute::Target;
    result.spec.dimensionNames.set(Vertex::Phase, "Freq");
    result.spec.dimensionNames.set(Vertex::Amp, publication.magnitude ? "Magn" : "Phase");
    const auto target = publication.target;
    if (!prepare) {
        prepare = [source, target, expected](bool global) mutable {
            return prepareSpectrum(source, target, expected, global);
        };
    }
    result.active = [source, target]() mutable {
        return source.currentGroup() == target.group && source.isCurrentActive();
    };
    result.detail = [source, target, expected](bool reduced) mutable {
        if (source.isBoundTo(target, expected)) {
            source.setParameterDetail(target.group, reduced);
        }
    };
    result.prepare = [prepare](bool) { return prepare(true); };
    result.gainValue = [source, target, settingsSource = &settings, prepare]() mutable {
        const bool global = source.currentGroup() == target.group && source.isCurrentActive()
                && settingsSource->getGlobalSettingValue(AppSettings::UpdateGfxRealtime) != 0;
        return prepare(global);
    };
    result.gainEnd = [prepare] { return prepare(true); };
    return result;
}

}
