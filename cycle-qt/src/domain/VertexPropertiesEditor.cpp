#include <algorithm>
#include <cmath>
#include <optional>
#include <utility>

#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Audio/SynthAudioSource.h>
#include <Curve/Mesh/CollisionDetector.h>
#include <Inter/MorphPositioner.h>
#include <Inter/VertexPropertyEditing.h>
#include <UI/Presentation/VertexPropertiesPresentation.h>
#include <Util/CycleEnums.h>

#include "VertexPropertiesEditor.h"
#include "VertexScalarContext.h"
#include "SessionHistory.h"

namespace CycleQt {
namespace {

bool sameTarget(const MeshLibrary::LayerTarget& a, const MeshLibrary::LayerTarget& b) {
    return a.generation == b.generation && a.slot == b.slot && a.group == b.group && a.layer == b.layer;
}

bool normalized(double value) {
    return std::isfinite(value) && value >= 0.0 && value <= 1.0;
}

}

class VertexPropertiesEditor::Impl final : public SessionHistory::Gesture {
public:
    using Context = std::shared_ptr<const VertexScalarContext>;

    struct Lease {
        Context context;
        int dimension;
        std::uint64_t token;
        bool wrote {};
    };

    struct Pending {
        Context context;
        int reductionLevel {};
        bool refresh {};
        bool persistentChanged {};
    };

    Impl(SingletonRepo& repo, SessionHistory& history, std::function<void(const Change&)> changed) :
            library   (repo.get<MeshLibrary>("MeshLibrary"))
        ,   settings  (repo.get<Settings>("Settings"))
        ,   audio     (repo.get<SynthAudioSource>("SynthAudioSource"))
        ,   positioner (repo.getMorphPosition())
        ,   history   (history)
        ,   callback  (std::move(changed)) {
        resetRows();
    }

    ~Impl() override {
        const auto operation = history.operation();
        clearReduced();
        history.end(*this);
    }

    void resetRows() {
        for (int dimension = 0; dimension < Vertex::numElements; ++dimension) {
            current.rows[static_cast<std::size_t>(dimension)] = {
                true, VertexPropertiesPresentation::row(dimension).initialName
            };
        }
    }

    void metadata() {
        current.valid = contextReady && context && context->admitted(library);
        current.editing = lease.has_value();
        current.gestureToken = lease ? lease->token : 0;
        current.pending = pending.context != nullptr;
    }

    void notify(const MeshLibrary::LayerTarget& target, bool prepared = false, bool global = false,
                GraphicRefreshRoute graphics = GraphicRefreshRoute::Target) {
        metadata();
        if (callback) {
            callback({ target, prepared, global, current.pending, graphics });
        }
    }

    bool preflight(const Context& captured, const std::vector<VertexScalarContext::CheckedPoint>& checked) {
        if (!captured || !captured->admitted(library)) {
            return false;
        }
        for (const auto& point : checked) {
            ++counts.targetPreflights;
            if (library.resolveVertexTarget(captured->target, point.index, point.expected) != point.expected) {
                return false;
            }
        }
        return true;
    }

    void inspectSelection(const Context& captured) {
        selection = inspectAuthoringSelection(captured->logical, positioner.getMorphPosition(), captured->spec.isEnvelope);
    }

    void summarize() {
        const juce::ScopedLock gate(audio.getLock());
        contextReady = context && preflight(context, context->logicalChecked);
        if (!contextReady) {
            current.valid = false;
            current.values = {};
            selection = {};
            return;
        }
        VertexPropertyEditing::Applicability applicable;
        std::copy_n(context->spec.sliderApplicable, Vertex::numElements, applicable.begin());
        const auto summary = scalar.summarize(context->logical, applicable, context->wrapsPhase);
        ++counts.summaries;
        std::copy(summary.values.begin(), summary.values.end(), current.values.begin());
        inspectSelection(context);
        if (!summary.empty) {
            const auto facts = VertexPropertySpec::inspectSelection(
                    context->logical, context->hiddenDimensions, selection.closestCubeCount);
            current.rows[Vertex::Curve].caption = VertexPropertiesPresentation::curveCaption(facts.curveUsesGuideGain);
        }
    }

    void queue(const Context& captured, int detail, bool refresh, bool persistentChanged = false) {
        if (pending.context && !sameTarget(pending.context->target, captured->target)) {
            pending = {};
        }
        pending.context = captured;
        pending.reductionLevel += detail;
        pending.refresh |= refresh;
        pending.persistentChanged |= persistentChanged;
    }

    void clearReduced() {
        const auto reduced = std::exchange(reducedContext, {});
        if (reduced && reduced->storageCurrent(library) && reduced->detail) {
            reduced->detail(false);
        }
    }

    void dropLease() {
        history.end(*this);
        lease.reset();
    }

    void retire() override {
        ++bindingSerial;
        dropLease();
        pending = {};
        context.reset();
        contextReady = false;
        focused = false;
        selection = {};
        current.values = {};
        resetRows();
        metadata();
    }

    void retireTarget(const MeshLibrary::LayerTarget& target, bool full = false) {
        const auto operation = history.operation();
        if (!full && (!context || !sameTarget(context->target, target))
                && (!lease || !sameTarget(lease->context->target, target))
                && (!pending.context || !sameTarget(pending.context->target, target))) {
            return;
        }
        const auto serial = ++bindingSerial;
        clearReduced();
        if (!operation.valid() || serial != bindingSerial) {
            return;
        }
        const bool retainedFocus = focused;
        const auto rows = current.rows;
        const auto values = current.values;
        retire();
        if (!full) {
            focused = retainedFocus;
            current.rows = rows;
            current.values = values;
        }
        notify(target);
    }

    void focus(Context next) {
        const auto operation = history.operation();
        const auto serial = ++bindingSerial;
        clearReduced();
        if (!operation.valid() || serial != bindingSerial) {
            return;
        }
        dropLease();
        pending = {};
        context = std::move(next);
        focused = bool(context);
        resetRows();
        if (context) {
            for (int dimension = 0; dimension < Vertex::numElements; ++dimension) {
                current.rows[static_cast<std::size_t>(dimension)] = {
                    context->spec.sliderApplicable[dimension], context->spec.dimensionNames[dimension]
                };
            }
        }
        summarize();
        notify(context ? context->target : MeshLibrary::LayerTarget {});
    }

    void selectionChanged(Context next) {
        if (!focused || !next) {
            return;
        }
        const auto operation = history.operation();
        const auto serial = ++bindingSerial;
        clearReduced();
        if (!operation.valid() || serial != bindingSerial) {
            return;
        }
        dropLease();
        pending = {};
        context = std::move(next);
        summarize();
        notify(context->target);
    }

    void preparedChanged(Context next) {
        if (!focused || !next || !next->admitted(library)) {
            return;
        }
        const bool wasValid = current.valid;
        context = std::move(next);
        contextReady = true;
        metadata();
        if (current.valid != wasValid) {
            notify(context->target);
        }
    }

    std::uint64_t begin(int dimension, const std::function<void(std::uint64_t)>& accepted) {
        const auto operation = history.operation();
        if (lease || !contextReady || !context || !context->admitted(library)
                || !juce::isPositiveAndBelow(dimension, Vertex::numElements)
                || !context->spec.sliderApplicable[dimension] || !history.begin(*this)) {
            return 0;
        }
        const auto token = ++nextToken;
        lease = Lease { context, dimension, token };
        ++counts.beginPins;
        const auto effects = VertexPropertyEditing::phaseEffects(VertexPropertyEditing::Phase::Down,
                settings.getGlobalSettingValue(AppSettings::UpdateGfxRealtime) != 0);
        if (effects.reduceDetail) {
            queue(context, -1, effects.prepare);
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

    bool apply(const Context& captured, int dimension, double value) {
        VertexPropertyEditing::Result result;
        bool admitted = false;
        bool wrote = false;
        {
            const juce::ScopedLock gate(audio.getLock());
            admitted = captured && preflight(captured, captured->checked);
            if (admitted) {
                result = scalar.setValue(dimension, value,
                    { captured->targets, captured->mesh, *captured->collision, captured->limits[static_cast<std::size_t>(dimension)],
                      captured->spec.sliderApplicable[dimension] });
            }
            if (admitted && result.accepted()) {
                const auto writes = static_cast<std::size_t>(std::count_if(
                        result.packet.writes.begin(), result.packet.writes.end(),
                        [](const auto& write) { return write.delta.changed(); }));
                counts.scalarWrites += writes;
                wrote = writes != 0;
                if (wrote) {
                    history.markModified();
                    if (lease) {
                        lease->wrote = true;
                    }
                }
                if (result.refreshSelectedCube) {
                    inspectSelection(captured);
                }
                if (captured->acceptedValue) {
                    captured->acceptedValue();
                }
            }
            const auto effects = VertexPropertyEditing::phaseEffects(
                    VertexPropertyEditing::Phase::Value, false, result.status);
            if (admitted && effects.completeValue && captured->valueCompleted) {
                captured->valueCompleted();
            }
        }
        if (!admitted) {
            retireTarget(captured->target);
            return false;
        }
        current.values[static_cast<std::size_t>(dimension)] = result.controlValue;
        const auto effects = VertexPropertyEditing::phaseEffects(VertexPropertyEditing::Phase::Value,
                settings.getGlobalSettingValue(AppSettings::UpdateGfxRealtime) != 0, result.status);
        if (effects.refresh) {
            queue(captured, 0, effects.prepare, wrote);
        }
        notify(captured->target);
        return result.accepted();
    }

    bool update(std::uint64_t token, double value) {
        const auto operation = history.operation();
        if (!lease || lease->token != token || !normalized(value)) {
            return false;
        }
        const auto captured = lease->context;
        if (!captured->admitted(library)) {
            retireTarget(captured->target);
            return false;
        }
        const int dimension = lease->dimension;
        const bool accepted = apply(captured, dimension, value);
        return accepted && operation.valid();
    }

    bool finish(std::uint64_t token) {
        const auto operation = history.operation();
        if (!lease || lease->token != token) {
            return false;
        }
        const auto captured = lease->context;
        if (!captured->admitted(library)) {
            retireTarget(captured->target);
            return false;
        }
        if (!history.commit(*this, {})) {
            return false;
        }
        const bool wrote = lease->wrote;
        lease.reset();
        const auto effects = VertexPropertyEditing::phaseEffects(VertexPropertyEditing::Phase::End, false);
        queue(captured, effects.restoreDetail ? 1 : 0, effects.prepare, wrote);
        notify(captured->target);
        return operation.valid();
    }

    void flushPending() {
        const auto operation = history.operation();
        const auto work = std::exchange(pending, {});
        metadata();
        if (!work.context) {
            return;
        }
        {
            const juce::ScopedLock gate(audio.getLock());
            if (!(work.refresh ? preflight(work.context, work.context->checked) : work.context->admitted(library))) {
                notify(work.context->target);
                return;
            }
        }
        if (work.reductionLevel != 0 && work.context->detail) {
            reducedContext = work.reductionLevel < 0 ? work.context : Context {};
            work.context->detail(work.reductionLevel < 0);
            if (!operation.valid() || !work.context->admitted(library)) {
                return;
            }
        }
        VertexScalarContext::Preparation preparation;
        if (work.refresh && work.context->prepare) {
            preparation = work.context->prepare(work.persistentChanged);
            if (!operation.valid() || !work.context->admitted(library)) {
                return;
            }
            counts.localPreparations += preparation.prepared;
        }
        notify(work.context->target, preparation.prepared, preparation.globalRefresh, preparation.graphics);
    }

    bool changed() const override { return lease && lease->wrote; }

    MeshLibrary& library;
    Settings& settings;
    SynthAudioSource& audio;
    MorphPositioner& positioner;
    SessionHistory& history;
    std::function<void(const Change&)> callback;
    VertexPropertyEditing scalar;
    Context context;
    Context reducedContext;
    std::optional<Lease> lease;
    Pending pending;
    AuthoringSelectionSnapshot selection;
    Product current;
    Counts counts;
    bool focused {};
    std::uint64_t nextToken {};
    std::uint64_t bindingSerial {};
    bool contextReady {};
};

VertexPropertiesEditor::VertexPropertiesEditor(
        SingletonRepo& repo, SessionHistory& history, std::function<void(const Change&)> changed) :
        impl (std::make_unique<Impl>(repo, history, std::move(changed))) {
}

VertexPropertiesEditor::~VertexPropertiesEditor() = default;

void VertexPropertiesEditor::focus(std::shared_ptr<const VertexScalarContext> context) {
    impl->focus(std::move(context));
}

void VertexPropertiesEditor::selectionContextChanged(std::shared_ptr<const VertexScalarContext> context) {
    impl->selectionChanged(std::move(context));
}

void VertexPropertiesEditor::preparedContextChanged(std::shared_ptr<const VertexScalarContext> context) {
    impl->preparedChanged(std::move(context));
}

void VertexPropertiesEditor::retire(const MeshLibrary::LayerTarget& target) { impl->retireTarget(target); }
void VertexPropertiesEditor::retire() { impl->retireTarget({}, true); }
VertexPropertiesEditor::Product VertexPropertiesEditor::product() const {
    auto result = impl->current;
    result.valid = result.valid && impl->context && impl->context->admitted(impl->library);
    return result;
}
VertexPropertiesEditor::Counts VertexPropertiesEditor::operationCounts() const { return impl->counts; }
std::uint64_t VertexPropertiesEditor::begin(int dimension, const std::function<void(std::uint64_t)>& accepted) {
    return impl->begin(dimension, accepted);
}
bool VertexPropertiesEditor::update(std::uint64_t token, double value) { return impl->update(token, value); }
bool VertexPropertiesEditor::finish(std::uint64_t token) { return impl->finish(token); }
bool VertexPropertiesEditor::cancel(std::uint64_t token) { return impl->finish(token); }

bool VertexPropertiesEditor::setDiscrete(int dimension, double value, bool wheel) {
    const auto operation = impl->history.operation();
    if (!normalized(value) || impl->lease || impl->history.active() || !impl->contextReady || !impl->context
            || !juce::isPositiveAndBelow(dimension, Vertex::numElements)
            || !impl->context->spec.sliderApplicable[dimension]) {
        return false;
    }
    if (!wheel) {
        return impl->apply(impl->context, dimension, value) && operation.valid();
    }
    const auto token = impl->begin(dimension, {});
    if (token == 0 || !operation.valid()) {
        return false;
    }
    const bool accepted = impl->update(token, value);
    if (!operation.valid()) {
        return false;
    }
    return impl->finish(token) && accepted && operation.valid();
}

bool VertexPropertiesEditor::finishInput() {
    const auto operation = impl->history.operation();
    const bool finished = !impl->lease || impl->finish(impl->lease->token);
    if (!operation.valid()) {
        return false;
    }
    impl->flushPending();
    return finished && operation.valid();
}

void VertexPropertiesEditor::flushPending() { impl->flushPending(); }
bool VertexPropertiesEditor::hasFocus() const { return impl->focused; }
std::optional<CubeSelectionSnapshot> VertexPropertiesEditor::selectedCube() const {
    return impl->context && impl->context->admitted(impl->library) ? impl->selection.cube : std::nullopt;
}

AuthoringSelectionSnapshot VertexPropertiesEditor::authoringSelection() const {
    return impl->selection;
}

}
