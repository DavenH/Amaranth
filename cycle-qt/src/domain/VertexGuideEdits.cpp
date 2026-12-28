#include <algorithm>
#include <cmath>
#include <optional>
#include <utility>

#include <App/SingletonRepo.h>
#include <Audio/SynthAudioSource.h>
#include <Curve/Mesh/Mesh.h>
#include <Curve/Mesh/VertCube.h>
#include <UI/Presentation/UndoHistoryPresentation.h>
#include <UI/Presentation/VertexPropertiesPresentation.h>

#include "SessionHistory.h"
#include "VertexGuideEdits.h"
#include "VertexScalarContext.h"

namespace CycleQt {
namespace {

using Context = std::shared_ptr<const VertexScalarContext>;
using Core = VertexGuideEditing;
using Direction = VertexValueBatch::Direction;

bool sameTarget(const MeshLibrary::LayerTarget& left, const MeshLibrary::LayerTarget& right) {
    return left.generation == right.generation && left.slot == right.slot
            && left.group == right.group && left.layer == right.layer;
}

bool normalized(double value) {
    return std::isfinite(value) && value >= 0.0 && value <= 1.0;
}

}

class VertexGuideEdits::Impl final : public SessionHistory::Gesture {
public:
    struct Lease {
        Context context;
        int dimension;
        std::uint64_t token;
        bool wrote {};
        bool requiresCompletion {};
    };

    struct MenuLease {
        Context context;
        Menu menu;
        std::vector<MeshLibrary::LayerTarget> destinations;
    };

    struct Pending {
        Context context;
        int reductionLevel {};
        bool canonical {};
        bool end {};
        bool prepared {};
        std::shared_ptr<const void> preparedProduct;
    };

    struct Assignment {
        MeshLibrary::LayerTarget target;
        Mesh* mesh {};
        std::vector<VertexScalarContext::CheckedCube> owners;
        std::vector<MeshLibrary::LayerTarget> references;
        Core::AssignmentPacket packet;
        std::function<VertexScalarContext::Preparation()> prepare;
        GraphicRefreshRoute graphics { GraphicRefreshRoute::Global };
    };

    struct ReplayTarget {
        Impl* owner {};
    };

    class Action final : public SessionHistory::Action {
    public:
        Action(std::weak_ptr<ReplayTarget> target, std::shared_ptr<const Assignment> assignment) :
                target     (std::move(target))
            ,   assignment (std::move(assignment)) {
        }

        bool isApplied() const override {
            const auto active = target.lock();
            return active && active->owner && active->owner->preflight(*assignment);
        }
        bool perform() override { return replay(Direction::Forward); }
        bool undo() override { return replay(Direction::Inverse); }

    private:
        bool replay(Direction direction) {
            const auto active = target.lock();
            return !active || !active->owner || active->owner->replay(*assignment, direction);
        }

        std::weak_ptr<ReplayTarget> target;
        std::shared_ptr<const Assignment> assignment;
    };

    Impl(SingletonRepo& repo, SessionHistory& history, std::function<void(const Change&)> changed) :
            library  (repo.get<MeshLibrary>("MeshLibrary"))
        ,   audio    (repo.get<SynthAudioSource>("SynthAudioSource"))
        ,   history  (history)
        ,   callback (std::move(changed)) {
        replayTarget->owner = this;
        resetRows();
    }

    ~Impl() override {
        const auto operation = history.operation();
        destroying = true;
        replayTarget->owner = nullptr;
        replayTarget.reset();
        contextReady = false;
        history.end(*this);
        lease.reset();
        menu.reset();
        pending = {};
        clearReduced();
    }

    void resetRows() {
        current.gains.fill(0.5);
        current.channels.fill(-1);
        current.applicable.fill(true);
        current.dimensionNames = VertexPropertySpec().dimensionNames;
    }

    void metadata() {
        current.valid = contextReady && context && context->admitted(library);
        current.editing = lease.has_value();
        current.gestureToken = lease ? lease->token : 0;
        current.menuToken = menu ? menu->menu.token : 0;
        current.pending = pending.context != nullptr;
    }

    void notify(const MeshLibrary::LayerTarget& target, bool prepared = false, bool global = false,
                GraphicRefreshRoute graphics = GraphicRefreshRoute::Global,
                const std::shared_ptr<const void>& preparedProduct = {}) {
        metadata();
        if (callback) {
            callback({ target, prepared, global, current.pending, graphics, preparedProduct });
        }
    }

    bool checkCube(const MeshLibrary::LayerTarget& target, const Mesh& mesh,
                   const VertexScalarContext::CheckedCube& owner) {
        ++counts.cubeChecks;
        if (!juce::isPositiveAndBelow(owner.index, mesh.getNumCubes())
                || mesh.getCubes()[static_cast<std::size_t>(owner.index)] != owner.expected) {
            return false;
        }
        for (std::size_t index = 0; index < owner.corners.size(); ++index) {
            const auto& point = owner.corners[index];
            ++counts.vertexChecks;
            if (library.resolveVertexTarget(target, point.index, point.expected) != point.expected
                    || owner.expected->lineVerts[index] != point.expected) {
                return false;
            }
        }
        return true;
    }

    bool preflight(const Context& captured, bool allOwners) {
        if (!captured || !captured->admitted(library)) {
            return false;
        }
        if (allOwners) {
            for (const auto& point : captured->logicalChecked) {
                ++counts.vertexChecks;
                if (library.resolveVertexTarget(captured->target, point.index, point.expected) != point.expected) {
                    return false;
                }
            }
            for (const auto& owner : captured->owners) {
                if (!checkCube(captured->target, *captured->mesh, owner)) {
                    return false;
                }
            }
        } else {
            for (int index : captured->firstOwners) {
                if (index >= 0 && (!juce::isPositiveAndBelow(index, captured->owners.size())
                        || !checkCube(captured->target, *captured->mesh,
                                      captured->owners[static_cast<std::size_t>(index)]))) {
                    return false;
                }
            }
        }
        return true;
    }

    bool durable(const Assignment& assignment) const {
        return library.isLayerTarget(assignment.target)
                && library.getMesh(assignment.target.group, assignment.target.layer) == assignment.mesh;
    }

    bool preflight(const Assignment& assignment) {
        if (!durable(assignment)) {
            return false;
        }
        for (const auto& reference : assignment.references) {
            if (!library.isLayerTarget(reference)) {
                return false;
            }
        }
        for (const auto& owner : assignment.owners) {
            if (!checkCube(assignment.target, *assignment.mesh, owner)) {
                return false;
            }
        }
        return true;
    }

    void clearReduced() {
        const auto reduced = std::exchange(reducedContext, {});
        if (reduced && reduced->storageCurrent(library) && reduced->detail) {
            reduced->detail(false);
        }
    }

    void retire() override {
        ++bindingSerial;
        history.end(*this);
        lease.reset();
        menu.reset();
        pending = {};
        context.reset();
        contextReady = false;
        focused = false;
        resetRows();
        metadata();
    }

    void retireTarget(const MeshLibrary::LayerTarget& target, bool full = false) {
        const auto operation = history.operation();
        if (destroying || (!full && (!context || !sameTarget(context->target, target))
                && (!lease || !sameTarget(lease->context->target, target))
                && (!menu || !sameTarget(menu->context->target, target))
                && (!pending.context || !sameTarget(pending.context->target, target)))) {
            return;
        }
        const auto serial = ++bindingSerial;
        clearReduced();
        if (!operation.valid() || serial != bindingSerial) {
            return;
        }
        const bool retainedFocus = focused;
        const auto values = current;
        retire();
        if (!full) {
            focused = retainedFocus;
            current.gains = values.gains;
            current.channels = values.channels;
            current.applicable = values.applicable;
            current.dimensionNames = values.dimensionNames;
        }
        notify(target);
    }

    void summarize(const AuthoringSelectionSnapshot& selection) {
        const juce::ScopedLock gate(audio.getLock());
        contextReady = preflight(context, true);
        if (!contextReady) {
            metadata();
            return;
        }
        const auto summary = core.summarize(context->logical, selection.closestGuideGains, context->hiddenDimensions);
        std::copy(summary.gains.begin(), summary.gains.end(), current.gains.begin());
        if (summary.channels) {
            current.channels = *summary.channels;
        }
        current.dimensionNames = context->spec.dimensionNames;
        for (int dimension = 0; dimension < Vertex::numElements; ++dimension) {
            current.applicable[static_cast<std::size_t>(dimension)] = dimension == Vertex::Time
                    ? context->spec.ampVsPhaseApplicable : context->spec.guideCurveApplicable[dimension];
        }
        ++counts.summaries;
    }

    void focus(Context next, const AuthoringSelectionSnapshot& selection, bool semanticFocus) {
        if (destroying || (!semanticFocus && (!focused || !next))) {
            return;
        }
        const auto operation = history.operation();
        const auto serial = ++bindingSerial;
        clearReduced();
        if (!operation.valid() || serial != bindingSerial) {
            return;
        }
        history.end(*this);
        lease.reset();
        menu.reset();
        pending = {};
        context = std::move(next);
        focused = bool(context);
        if (semanticFocus) {
            const auto channels = current.channels;
            resetRows();
            current.channels = channels;
        }
        summarize(selection);
        notify(context ? context->target : MeshLibrary::LayerTarget {});
    }

    void prepared(Context next) {
        if (destroying || !focused || !next || !next->admitted(library)) {
            return;
        }
        context = std::move(next);
        contextReady = true;
        metadata();
    }

    bool applicable(int dimension) const {
        return !destroying && contextReady && context && context->admitted(library)
                && juce::isPositiveAndBelow(dimension, Vertex::numElements)
                && current.applicable[static_cast<std::size_t>(dimension)];
    }

    Menu openMenu(int dimension) {
        const auto operation = history.operation();
        if (!applicable(dimension) || history.active()) {
            return {};
        }
        MenuLease captured;
        ++bindingSerial;
        captured.context = context;
        captured.menu.token = ++nextToken;
        captured.menu.dimension = dimension;
        captured.menu.currentIndex = current.channels[static_cast<std::size_t>(dimension)] + 1;
        const int guide = library.getGroupBindings().guideCurve;
        const auto currentGuide = library.currentLayerTarget(guide);
        for (const auto& choice : VertexPropertiesPresentation::guideChoices(library.getLayerGroup(guide).size())) {
            if (choice.channel >= 0) {
                captured.destinations.push_back(library.layerTarget(currentGuide, choice.channel));
            }
            captured.menu.labels.push_back(choice.label);
        }
        menu = std::move(captured);
        metadata();
        return menu->menu;
    }

    void choicesChanged() {
        const auto operation = history.operation();
        const auto serial = ++bindingSerial;
        menu.reset();
        if (contextReady && context && context->admitted(library) && context->hiddenDimensions) {
            current.channels = VertexPropertySpec::inspectSelection(context->logical, true, 0).guideChannels;
        } else {
            current.channels.fill(-1);
        }
        metadata();
        if (lease) {
            finishGain(lease->token);
        }
        if (!operation.valid() || serial != bindingSerial) {
            return;
        }
        flushPending();
        if (operation.valid() && serial == bindingSerial) {
            notify(context ? context->target : MeshLibrary::LayerTarget {});
        }
    }

    bool captureReferences(Assignment& assignment, const MenuLease& captured) const {
        const auto add = [&](int channel) {
            if (channel < 0) {
                return true;
            }
            if (!juce::isPositiveAndBelow(channel, captured.destinations.size())) {
                return false;
            }
            const auto target = captured.destinations[static_cast<std::size_t>(channel)];
            assignment.references.push_back(target);
            return library.isLayerTarget(target);
        };
        for (const auto& step : assignment.packet.steps) {
            if (!add(step.before) || !add(step.after)) {
                return false;
            }
        }
        return true;
    }

    void assigned(const Assignment& assignment) {
        const auto operation = history.operation();
        library.rebuildLayerDependencies(library.getGroupBindings().guideCurve);
        ++counts.dependencyRebuilds;
        VertexScalarContext::Preparation preparation;
        if (library.isCurrentLayerTarget(assignment.target)
                && library.getEffectiveMesh(assignment.target.group) == assignment.mesh && assignment.prepare) {
            preparation = assignment.prepare();
            counts.rawPreparations += preparation.prepared;
        }
        if (operation.valid() && durable(assignment)) {
            if (context && sameTarget(context->target, assignment.target) && context->admitted(library)) {
                current.channels = VertexPropertySpec::inspectSelection(
                        context->logical, context->hiddenDimensions, 0).guideChannels;
            }
            notify(assignment.target, preparation.prepared, true, assignment.graphics, preparation.preparedProduct);
        }
    }

    bool replay(const Assignment& assignment, Direction direction) {
        const auto operation = history.operation();
        {
            const juce::ScopedLock audioGate(audio.getLock());
            const juce::ScopedLock modelGate(library.getLock());
            if (!durable(assignment) || std::any_of(assignment.references.begin(), assignment.references.end(),
                    [this](const auto& target) { return !library.isLayerTarget(target); })) {
                return true;
            }
            if (!preflight(assignment) || !assignment.packet.apply(direction)) {
                // A later no-undo field edit can invalidate this inverse. JUCE
                // clears all history on false; consume only this untouched row.
                return true;
            }
        }
        assigned(assignment);
        return operation.valid();
    }

    static std::vector<Core::Mapping> mappingFacts(const MenuLease& captured) {
        std::vector<VertCube*> owners;
        owners.reserve(captured.context->owners.size());
        for (const auto& owner : captured.context->owners) {
            owners.push_back(owner.expected);
        }
        return Core::captureMappings(owners, captured.menu.dimension);
    }

    std::shared_ptr<const Assignment> applyChoice(const MenuLease& captured, int item) {
        if (!preflight(captured.context, true) || (item > 0
                && !library.isLayerTarget(captured.destinations[static_cast<std::size_t>(item - 1)]))) {
            return {};
        }
        auto packet = Core::assign(*captured.context->mesh, mappingFacts(captured), item - 1, captured.menu.dimension);
        if (!packet || !packet->changed()) {
            return {};
        }
        auto assignment = std::make_shared<Assignment>(Assignment {
            captured.context->target, captured.context->mesh, captured.context->owners,
            {}, std::move(*packet), captured.context->gainEnd, captured.context->guideGraphics
        });
        if (!captureReferences(*assignment, captured)
                || !history.commit(*this, std::make_unique<Action>(replayTarget, assignment),
                        UndoHistoryPresentation::guideCurveAssignment)) {
            const bool restored = assignment->packet.apply(Direction::Inverse);
            jassert(restored);
            return {};
        }
        counts.assignmentWrites += assignment->packet.steps.size();
        current.channels[static_cast<std::size_t>(captured.menu.dimension)] = item - 1;
        return assignment;
    }

    bool choose(std::uint64_t token, int item) {
        const auto operation = history.operation();
        if (!menu || menu->menu.token != token || !juce::isPositiveAndBelow(item, menu->menu.labels.size())) {
            return false;
        }
        auto captured = std::move(*menu);
        menu.reset();
        metadata();
        if (item == captured.menu.currentIndex || captured.context->logical.empty() || !history.begin(*this)) {
            return false;
        }
        std::shared_ptr<const Assignment> assignment;
        {
            const juce::ScopedLock audioGate(audio.getLock());
            const juce::ScopedLock modelGate(library.getLock());
            assignment = applyChoice(captured, item);
        }
        if (!assignment) {
            history.end(*this);
            return false;
        }
        assigned(*assignment);
        return operation.valid();
    }

    void queue(const Context& captured, int detail, bool canonical, bool end = false) {
        if (pending.context && !sameTarget(pending.context->target, captured->target)) {
            pending = {};
        }
        pending.context = captured;
        pending.reductionLevel += detail;
        pending.canonical |= canonical;
        pending.end |= end;
    }

    Core::GainContext gainContext(int dimension, const std::vector<VertCube*>& owners) const {
        return { owners, current.applicable[static_cast<std::size_t>(dimension)],
                 current.channels[static_cast<std::size_t>(dimension)] < 0 };
    }

    Core::GainResult event(Core::Phase phase, int dimension, double value,
                           const std::vector<VertCube*>& owners) {
        return core.gainEvent(phase, dimension, value, gainContext(dimension, owners));
    }

    std::uint64_t beginGain(int dimension, const std::function<void(std::uint64_t)>& accepted) {
        const auto operation = history.operation();
        if (lease || !applicable(dimension) || !history.begin(*this)) {
            return 0;
        }
        const auto token = ++nextToken;
        ++bindingSerial;
        menu.reset();
        lease = Lease { context, dimension, token };
        ++counts.beginPins;
        const auto effects = event(Core::Phase::Down, dimension,
                                   current.gains[static_cast<std::size_t>(dimension)], {}).effects;
        lease->requiresCompletion = effects.reduceDetail;
        if (effects.reduceDetail) {
            queue(context, -1, false);
        }
        metadata();
        if (accepted) {
            accepted(token);
        }
        if (!operation.valid() || !lease || lease->token != token) {
            return 0;
        }
        notify(lease->context->target);
        return operation.valid() ? token : 0;
    }

    bool applyGain(const Context& captured, int dimension, double value) {
        const auto operation = history.operation();
        Core::GainResult result;
        const auto request = gainContext(dimension, captured->gainOwners);
        bool admitted = false;
        {
            const juce::ScopedLock audioGate(audio.getLock());
            const juce::ScopedLock modelGate(library.getLock());
            admitted = captured->admitted(library) && (request.guideIsNull || preflight(captured, false));
            if (admitted) {
                result = core.gainEvent(Core::Phase::Value, dimension, value, request);
                counts.gainVisits += result.ownerVisits;
                counts.gainWrites += result.writes;
                if (result.changed) {
                    history.markModified();
                    if (lease) {
                        lease->wrote = true;
                    }
                }
            }
        }
        if (!admitted) {
            retireTarget(captured->target);
            return false;
        }
        current.gains[static_cast<std::size_t>(dimension)] = value;
        VertexScalarContext::Preparation preparation;
        if (result.effects.updateRaw && captured->gainValue) {
            preparation = captured->gainValue();
            if (!operation.valid() || !captured->admitted(library)) {
                return false;
            }
            counts.rawPreparations += preparation.prepared;
            if (preparation.globalRefresh) {
                queue(captured, 0, true);
            }
            if (pending.context == captured) {
                pending.prepared = preparation.prepared;
                pending.preparedProduct = preparation.prepared ? preparation.preparedProduct : nullptr;
            }
        }
        notify(captured->target, preparation.prepared, false, captured->guideGraphics, preparation.preparedProduct);
        return result.accepted && operation.valid();
    }

    bool updateGain(std::uint64_t token, double value) {
        if (!lease || lease->token != token || !normalized(value)) {
            return false;
        }
        return applyGain(lease->context, lease->dimension, value);
    }

    bool finishGain(std::uint64_t token) {
        const auto operation = history.operation();
        if (!lease || lease->token != token) {
            return false;
        }
        const auto captured = lease->context;
        if (!captured->admitted(library)) {
            retireTarget(captured->target);
            return false;
        }
        const int dimension = lease->dimension;
        const bool requiresCompletion = lease->requiresCompletion;
        const auto effects = event(Core::Phase::End, dimension,
                                   current.gains[static_cast<std::size_t>(dimension)], {}).effects;
        if (!history.commit(*this, {})) {
            return false;
        }
        lease.reset();
        if (effects.restoreDetail || requiresCompletion) {
            queue(captured, 1, true, true);
        }
        notify(captured->target, false, false, captured->guideGraphics);
        return operation.valid();
    }

    void flushPending() {
        const auto operation = history.operation();
        const auto work = std::exchange(pending, {});
        metadata();
        if (!work.context || !work.context->admitted(library)) {
            return;
        }
        if (work.reductionLevel != 0 && work.context->detail) {
            reducedContext = work.reductionLevel < 0 ? work.context : Context {};
            work.context->detail(work.reductionLevel < 0);
        }
        VertexScalarContext::Preparation preparation;
        if (operation.valid() && work.context->admitted(library) && work.end && work.context->gainEnd) {
            preparation = work.context->gainEnd();
            counts.rawPreparations += preparation.prepared;
        }
        if (operation.valid() && work.context->admitted(library)) {
            notify(work.context->target, work.end ? preparation.prepared : work.prepared,
                   work.canonical || preparation.globalRefresh,
                   work.context->guideGraphics, work.end ? preparation.preparedProduct : work.preparedProduct);
        }
    }

    bool changed() const override { return lease && lease->wrote; }

    MeshLibrary& library;
    SynthAudioSource& audio;
    SessionHistory& history;
    std::function<void(const Change&)> callback;
    std::shared_ptr<ReplayTarget> replayTarget { std::make_shared<ReplayTarget>() };
    Core core;
    Context context;
    Context reducedContext;
    std::optional<Lease> lease;
    std::optional<MenuLease> menu;
    Pending pending;
    Product current;
    Counts counts;
    bool focused {};
    bool contextReady {};
    bool destroying {};
    std::uint64_t nextToken {};
    std::uint64_t bindingSerial {};
};

VertexGuideEdits::VertexGuideEdits(SingletonRepo& repo, SessionHistory& history,
                                 std::function<void(const Change&)> changed) :
        impl (std::make_unique<Impl>(repo, history, std::move(changed))) {
}

VertexGuideEdits::~VertexGuideEdits() = default;

void VertexGuideEdits::focus(Context context, const AuthoringSelectionSnapshot& selection) {
    impl->focus(std::move(context), selection, true);
}

void VertexGuideEdits::selectionContextChanged(Context context, const AuthoringSelectionSnapshot& selection) {
    impl->focus(std::move(context), selection, false);
}

void VertexGuideEdits::preparedContextChanged(Context context) { impl->prepared(std::move(context)); }
void VertexGuideEdits::retire(const MeshLibrary::LayerTarget& target) { impl->retireTarget(target); }
void VertexGuideEdits::retire() { impl->retireTarget({}, true); }
VertexGuideEdits::Product VertexGuideEdits::product() const {
    auto result = impl->current;
    result.valid = result.valid && impl->context && impl->context->admitted(impl->library);
    return result;
}
VertexGuideEdits::Counts VertexGuideEdits::operationCounts() const { return impl->counts; }
VertexGuideEdits::Menu VertexGuideEdits::openMenu(int dimension) { return impl->openMenu(dimension); }
bool VertexGuideEdits::choose(std::uint64_t token, int item) { return impl->choose(token, item); }

bool VertexGuideEdits::closeMenu(std::uint64_t token) {
    if (!impl->menu || impl->menu->menu.token != token) {
        return false;
    }
    impl->menu.reset();
    impl->metadata();
    return true;
}

void VertexGuideEdits::choicesChanged() { impl->choicesChanged(); }

std::uint64_t VertexGuideEdits::beginGain(int dimension, const std::function<void(std::uint64_t)>& accepted) {
    return impl->beginGain(dimension, accepted);
}
bool VertexGuideEdits::updateGain(std::uint64_t token, double value) { return impl->updateGain(token, value); }
bool VertexGuideEdits::finishGain(std::uint64_t token) { return impl->finishGain(token); }
bool VertexGuideEdits::cancelGain(std::uint64_t token) { return impl->finishGain(token); }

bool VertexGuideEdits::setDiscreteGain(int dimension, double value, bool wheel) {
    const auto operation = impl->history.operation();
    if (!normalized(value) || !impl->applicable(dimension) || impl->history.active()) {
        return false;
    }
    if (!wheel) {
        return impl->applyGain(impl->context, dimension, value) && operation.valid();
    }
    const auto token = impl->beginGain(dimension, {});
    if (!operation.valid() || token == 0) {
        return false;
    }
    const bool accepted = impl->updateGain(token, value);
    return operation.valid() && impl->finishGain(token) && accepted && operation.valid();
}

bool VertexGuideEdits::finishInput() {
    const auto operation = impl->history.operation();
    const bool finished = !impl->lease || impl->finishGain(impl->lease->token);
    if (!operation.valid()) {
        return false;
    }
    impl->menu.reset();
    impl->flushPending();
    return finished && operation.valid();
}

void VertexGuideEdits::flushPending() { impl->flushPending(); }

}
