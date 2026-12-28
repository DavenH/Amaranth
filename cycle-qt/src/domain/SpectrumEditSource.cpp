#include <utility>

#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Curve/Mesh/CollisionDetector.h>
#include <Inter/Mesh2DSelection.h>
#include <Inter/MorphPositioner.h>
#include <Util/CycleEnums.h>

#include "SpectrumEditSource.h"
#include "SpectrumAuthoredView.h"
#include "SurfaceScalarSources.h"

namespace CycleQt {
namespace {

bool sameTarget(const MeshLibrary::LayerTarget& a, const MeshLibrary::LayerTarget& b) {
    return a.generation == b.generation && a.slot == b.slot && a.group == b.group && a.layer == b.layer;
}

bool preparedStatus(SpectrumGraphicSource::Status status) {
    return status == SpectrumGraphicSource::Status::Ready || status == SpectrumGraphicSource::Status::Empty;
}

}

struct SpectrumEditSource::Lifetime {
    SpectrumEditSource* owner {};
    std::uint64_t epoch {};
};

SpectrumEditSource::SpectrumEditSource(SingletonRepo& repo, PreparedMeshSelection& cache,
        SpectrumAuthoredView& view, Callbacks callbacks) :
        library    (repo.get<MeshLibrary>("MeshLibrary"))
    ,   settings   (repo.get<Settings>("Settings"))
    ,   positioner (repo.getMorphPosition())
    ,   cache      (cache)
    ,   view       (view)
    ,   graphics   (repo)
    ,   callbacks  (std::move(callbacks))
    ,   lifetime   (std::make_shared<Lifetime>()) {
    lifetime->owner = this;
}

SpectrumEditSource::~SpectrumEditSource() {
    lifetime->owner = nullptr;
    scalar.retire();
}

std::optional<SpectrumEditSource::Admission> SpectrumEditSource::inspect(const Prepared& next) const {
    if (next.publication.group != graphics.currentGroup()) {
        return std::nullopt;
    }
    auto* mesh = library.getEffectiveMesh(next.publication.group);
    if (!preparedStatus(next.publication.status) || !graphics.isPreparedBinding(next.publication.target, mesh)) {
        return std::nullopt;
    }
    return Admission { mesh, cache.mesh() != mesh || !sameTarget(cache.target(), next.publication.target) };
}

void SpectrumEditSource::adopt(const Prepared& next, bool bindingChanged) {
    current = next;
    ready = true;
    if (bindingChanged) {
        collision = std::make_shared<CollisionDetector>(nullptr, CollisionDetector::Time);
    }
}

void SpectrumEditSource::awaitPrepared() { ready = false; }

void SpectrumEditSource::retire() {
    ++lifetime->epoch;
    ready = false;
    collision.reset();
}

void SpectrumEditSource::retireContext() { scalar.retire(); }
void SpectrumEditSource::retireQuiet() { scalar.retireQuiet(); }

bool SpectrumEditSource::bound() const {
    return cache.target().group == graphics.currentGroup() && graphics.isBoundTo(cache.target(), cache.mesh());
}

bool SpectrumEditSource::displayBound() const { return graphics.isPreparedBinding(cache.target(), cache.mesh()); }
bool SpectrumEditSource::admitted() const { return ready && bound(); }
bool SpectrumEditSource::active() const { return graphics.isCurrentActive(); }
SpectrumGraphicSource::Publication SpectrumEditSource::preparedCurrent() const { return graphics.preparedCurrent(); }

MeshSelectionGeometry::Links SpectrumEditSource::links() const {
    return { settings.getGlobalSettingValue(AppSettings::LinkYellow) == 1,
             settings.getGlobalSettingValue(AppSettings::LinkRed) == 1,
             settings.getGlobalSettingValue(AppSettings::LinkBlue) == 1 };
}

MorphPosition SpectrumEditSource::interactionMorph() const {
    const auto* props = library.getCurrentProps(cache.target().group);
    const auto channel = props != nullptr ? std::optional<int>(props->scratchChan) : std::nullopt;
    return Mesh2DSelection::interactionMorph(positioner, false, true, channel);
}

std::function<SpectrumEditSource*()> SpectrumEditSource::resolver() const {
    const auto target = cache.target();
    auto* mesh = cache.mesh();
    const auto epoch = lifetime->epoch;
    const std::weak_ptr<Lifetime> weak = lifetime;
    return [weak, target, mesh, epoch]() -> SpectrumEditSource* {
        const auto held = weak.lock();
        auto* owner = held ? held->owner : nullptr;
        return owner != nullptr && held->epoch == epoch && sameTarget(owner->cache.target(), target)
                && owner->cache.mesh() == mesh && owner->bound() ? owner : nullptr;
    };
}

std::function<bool()> SpectrumEditSource::captureCurrent() const {
    const auto resolve = resolver();
    return [resolve] { return resolve() != nullptr; };
}

VertexCoordinateEdits::Target SpectrumEditSource::captureCoordinateTarget(Vertex* vertex) const {
    return cache.captureCoordinateTarget(vertex);
}

std::function<VertexCoordinateEdits::Target(Vertex*)> SpectrumEditSource::coordinateTargets() const {
    const auto resolve = resolver();
    return [resolve](Vertex* vertex) {
        auto* owner = resolve();
        return owner != nullptr ? owner->cache.captureCoordinateTarget(vertex) : VertexCoordinateEdits::Target {};
    };
}

MeshPointDrag::Context SpectrumEditSource::dragContext(const PointInteractionContext& context) const {
    return SpectrumPointDrag::context(context, graphics.preparedCurrent(), library.getSelectedByType(cache.target().group),
            interactionMorph(), positioner.getMorphPosition(), links());
}

MeshPencil::Context SpectrumEditSource::pencilContext(const PointInteractionContext& context) const {
    return { cache.snapshot(), interactionMorph(),
             { context.bounds, context.zoom, context.bounds.width, context.bounds.height }, links(), active() };
}

SelectionGesture::Binding SpectrumEditSource::selectionBinding(
        std::function<std::optional<SelectionGesture::HandleCapture>()> handle) {
    const auto resolve = resolver();
    return cache.selectionBinding(cache.target(), [resolve] {
        auto* owner = resolve();
        return owner != nullptr ? owner->interactionMorph() : MorphPosition {};
    }, std::move(handle));
}

std::optional<SelectionGesture::HandleCapture> SpectrumEditSource::captureHandle(
        const SelectionTransform::Pivots& pivots, const std::optional<std::array<Vertex2, 4>>& cornersStart) {
    const auto resolve = resolver();
    const juce::Range<float> frequency(current.publication.frequencyMinimum, current.publication.frequencyMaximum);
    return cache.captureHandle({ pivots, cornersStart, collision, frequency, { 0.f, 1.f },
            [resolve, frequency](Vertex* vertex, const Vertex2& proposed, const SelectionGesture::Context& context) {
        auto* owner = resolve();
        return owner != nullptr && context.alt && owner->library.getSelectedByType(owner->cache.target().group).size() == 1
                ? MeshSelectionGeometry::adjacentPhaseLimitsAt(vertex, owner->cache.snapshot().intercepts(),
                        proposed.x, context.viewport.zoom.xMaximum, frequency) : frequency;
    }, [resolve] {
        auto* owner = resolve();
        return owner != nullptr && owner->settings.getGlobalSettingValue(AppSettings::CollisionDetection) == 1;
    }, coordinateTargets(), PreparedMeshSelection::FrameRetention::Borrow });
}

VertexScalarContext::Preparation SpectrumEditSource::prepareOwned(bool global) {
    if (!cache.retainCoordinatePreparation()) {
        return {};
    }
    const auto publication = graphics.prepareBoundEdit(cache.target(), cache.mesh());
    const bool prepared = preparedStatus(publication.status);
    if (prepared) {
        ++counts.boundPreparations;
        ready = false;
        const auto changed = callbacks.changed;
        if (changed) {
            changed(true);
        }
    }
    return { prepared, global };
}

VertexScalarSource SpectrumEditSource::scalarPolicy() const {
    const auto resolve = resolver();
    // The default policy retains its captured provider copy for a hidden
    // gain-end fallback. Current preparation uses this owner's counted provider.
    const auto fallback = SurfaceScalarSources::spectrum(graphics, current.publication, cache.mesh(), settings).gainEnd;
    return SurfaceScalarSources::spectrum(graphics, current.publication, cache.mesh(), settings,
            [resolve, fallback](bool global) {
        if (auto* owner = resolve()) {
            return owner->prepareOwned(global);
        }
        auto result = fallback();
        result.globalRefresh = global;
        return result;
    });
}

SurfaceEditEffects::Source SpectrumEditSource::editSource() const {
    const auto resolve = resolver();
    SurfaceEditEffects::Source result;
    result.target = cache.target();
    result.current = captureCurrent();
    result.active = [resolve] {
        auto* owner = resolve();
        return owner != nullptr && owner->graphics.isCurrentActive();
    };
    result.raw = [resolve] {
        auto* owner = resolve();
        return owner != nullptr && owner->prepareOwned(false).prepared;
    };
    result.local = [resolve, adopt = callbacks.adoptLocal] {
        auto* owner = resolve();
        if (owner == nullptr || !adopt) {
            return false;
        }
        auto next = owner->current;
        next.publication = owner->graphics.preparedCurrent();
        return adopt(next) && resolve() != nullptr;
    };
    result.opposite = [resolve, opposite = callbacks.opposite] {
        return resolve() != nullptr && opposite && opposite();
    };
    result.detail = [resolve, group = cache.target().group](bool reduced) {
        if (auto* owner = resolve()) {
            owner->graphics.setParameterDetail(group, reduced);
        }
    };
    result.publish = [resolve, target = cache.target(), completed = callbacks.completed](bool prepared, bool global) {
        if (resolve() != nullptr && completed) {
            completed(target, prepared, global);
        }
    };
    return result;
}

void SpectrumEditSource::completeSelectionRelease() {
    if (bound()) {
        graphics.completeSelectionRelease(*cache.mesh());
    }
}

VertexScalarContext::Context SpectrumEditSource::captureContext() {
    const auto target = cache.target();
    const auto resolve = resolver();
    auto policy = scalarPolicy();
    const auto feedback = scalar.acceptedFeedback(target, [resolve] {
        if (auto* owner = resolve()) {
            owner->view.copySelectionCoordinates(true);
            owner->view.refreshBounds();
            const auto changed = owner->callbacks.changed;
            if (changed) {
                changed(true);
            }
        }
    });
    return VertexScalarContext::capture(target, cache.mesh(), cache.selected(), cache.frames(),
            [this](Vertex* vertex) { return cache.indexOf(vertex); }, std::move(policy.spec), policy.limits,
            cache.snapshot().wrapsVertices(), true,
            [resolve, detail = std::move(policy.detail)](bool reduced) {
                if (resolve() != nullptr) {
                    detail(reduced);
                }
            }, [resolve, prepare = std::move(policy.prepare)](bool changed) {
                return resolve() != nullptr ? prepare(changed) : VertexScalarContext::Preparation {};
            }, feedback, [this](VertCube* cube) { return cache.cubeIndexOf(cube); },
            [resolve, gainValue = std::move(policy.gainValue)] {
                return resolve() != nullptr ? gainValue() : VertexScalarContext::Preparation {};
            }, std::move(policy.gainEnd), collision, {}, policy.guideGraphics);
}

void SpectrumEditSource::observe(VertexScalarContext::Observer observer) { scalar.observe(std::move(observer)); }
void SpectrumEditSource::setEraseCommand(EraseSelectedCommand command) { scalar.setEraseCommand(std::move(command)); }
void SpectrumEditSource::prepareContext() { scalar.prepare(captureContext()); }

void SpectrumEditSource::notify(bool focused) {
    if (focused) {
        ++counts.focusNotifications;
    } else {
        ++counts.selectionNotifications;
    }
    scalar.notify(focused);
}

VertexScalarContext::Context SpectrumEditSource::context() const { return scalar.context(); }

SpectrumEditSource::Counts SpectrumEditSource::operationCounts() const {
    auto result = counts;
    result.graphics = graphics.counts();
    return result;
}

}
