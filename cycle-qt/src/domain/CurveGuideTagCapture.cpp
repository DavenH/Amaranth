#include <utility>

#include <App/SingletonRepo.h>
#include <Audio/SynthAudioSource.h>
#include <Curve/Mesh/Mesh.h>

#include "CurveGuideTagCapture.h"

namespace CycleQt {

CurveGuideTagCapture::CurveGuideTagCapture(SingletonRepo& repo) :
        m_library (repo.get<MeshLibrary>("MeshLibrary"))
    ,   m_audio   (repo.get<SynthAudioSource>("SynthAudioSource")) {
}

bool CurveGuideTagCapture::matchesBinding(const Mesh* mesh, const MeshLibrary::LayerTarget& target) const {
    return mesh == m_mesh && target.generation == m_target.generation && target.slot == m_target.slot
            && target.group == m_target.group && target.layer == m_target.layer;
}

std::shared_ptr<const CurveGuideTagCapture::Prepared> CurveGuideTagCapture::capture(
        const Rasterization::SnapshotView& snapshot, const MeshLibrary::LayerTarget& target,
        const Certifier& certified, bool force) {
    const juce::ScopedLock audio(m_audio.getLock());
    const juce::ScopedLock model(m_library.getLock());
    auto* mesh = m_library.isCurrentLayerTarget(target) ? m_library.getEffectiveMesh(target.group) : nullptr;
    if (mesh == nullptr || !certified(mesh)) {
        clear();
        return nullptr;
    }
    const bool sameBinding = matchesBinding(mesh, target);
    if (!force && sameBinding && m_prepared && &snapshot.curves() == &m_snapshot.curves()) {
        return m_prepared;
    }
    const auto& cubes = mesh->getCubes();
    bool repaired = !sameBinding;
    if (repaired) {
        m_indexVisits += m_index.rebuild(cubes);
    }
    auto prepared = CurveGuideTagPresentation::prepare(snapshot.curves(),
            [this, &cubes, &repaired](VertCube* cube) { return admit(cube, cubes, repaired); }, &m_work);
    m_snapshot = snapshot;
    m_mesh = mesh;
    m_target = target;
    m_prepared = std::make_shared<const Prepared>(std::move(prepared));
    return m_prepared;
}

bool CurveGuideTagCapture::admit(VertCube* cube, const std::vector<VertCube*>& cubes, bool& repaired) {
    ++m_cubeLookups;
    if (m_index.checkedIndexOf(cube, cubes) >= 0) {
        return true;
    }
    if (repaired) {
        return false;
    }
    m_indexVisits += m_index.rebuild(cubes);
    repaired = true;
    ++m_cubeLookups;
    return m_index.checkedIndexOf(cube, cubes) >= 0;
}

void CurveGuideTagCapture::clear() {
    m_mesh = nullptr;
    m_target = {};
    m_snapshot = {};
    m_index.clear();
    m_prepared.reset();
}

}
