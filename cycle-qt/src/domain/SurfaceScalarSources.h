#pragma once

#include <App/SpectrumGraphicSource.h>
#include <App/TimeGraphicSource.h>

#include "VertexScalarContext.h"

class Settings;

namespace CycleQt::SurfaceScalarSources {

using Prepare = std::function<VertexScalarContext::Preparation(bool global)>;

// CapturedBinding qualifies detail/preparation by the captured layer and returns
// global graphic intent. RenderRole restores the current Time role's detail and
// admits preparation by its bound mesh, with the original target graphic intent.
enum class TimeAccess { CapturedBinding, RenderRole };

// Source policy for captured authored-mesh inspector routes. Facades retain the
// repository binding; the scalar context separately certifies edit storage.
VertexScalarSource time(TimeGraphicSource source, const MeshLibrary::LayerTarget& target,
                        Mesh* expected, Settings& settings, TimeAccess access = TimeAccess::CapturedBinding);
VertexScalarSource spectrum(SpectrumGraphicSource source,
        const SpectrumGraphicSource::Publication& publication, Mesh* expected, Settings& settings,
        Prepare prepare = {});

}
