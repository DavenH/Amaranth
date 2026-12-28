#include <utility>

#include <App/SingletonRepo.h>

#include "SessionHistory.h"
#include "VertexInspector.h"

namespace CycleQt {

struct VertexInspector::Lifetime {
    VertexInspector* owner {};
    std::uint64_t serial {};
};

struct VertexInspector::SelectedReceipt {
    std::weak_ptr<Lifetime> lifetime;
    Source source;
    Context context;
    std::uint64_t serial;
    SelectedCommandKind kind;
};

VertexInspector::VertexInspector(SingletonRepo& repo, SessionHistory& history,
        std::function<void(const VertexPropertiesEditor::Change&)> scalarChanged,
        std::function<void(const VertexGuideEdits::Change&)> guideChanged) :
        library  (repo.get<MeshLibrary>("MeshLibrary"))
    ,   history  (history)
    ,   scalar   (repo, history, std::move(scalarChanged))
    ,   guide    (repo, history, std::move(guideChanged))
    ,   lifetime (std::make_shared<Lifetime>()) {
    lifetime->owner = this;
}

VertexInspector::~VertexInspector() { lifetime->owner = nullptr; }

VertexScalarContext::Observer VertexInspector::observer() {
    VertexScalarContext::Observer result;
    result.bindSource = [weak = std::weak_ptr<Lifetime>(lifetime)](Source source) {
        const auto active = weak.lock();
        return active && active->owner ? active->owner->bind(std::move(source)) : VertexScalarContext::Observer {};
    };
    return result;
}

VertexScalarContext::Observer VertexInspector::bind(Source source) {
    const std::weak_ptr<Lifetime> weak = lifetime;
    VertexScalarContext::Observer result;
    result.focused = [weak, source](Context context) {
        if (const auto active = weak.lock(); active && active->owner) {
            active->owner->focus(source, std::move(context));
        }
    };
    result.selectionChanged = [weak, source](const Context& context) {
        if (const auto active = weak.lock(); active && active->owner) {
            active->owner->selectionChanged(source, context);
        }
    };
    result.retired = [weak, source](const auto& target) {
        if (const auto active = weak.lock(); active && active->owner) {
            active->owner->retire(source, target);
        }
    };
    result.prepared = [weak, source](Context context) {
        if (const auto active = weak.lock(); active && active->owner) {
            active->owner->prepared(source, std::move(context));
        }
    };
    return result;
}

template<class ScalarChange, class GuideChange>
void VertexInspector::deliverToEditors(ScalarChange scalarChange, GuideChange guideChange) {
    const auto operation = history.operation();
    const auto active = lifetime;
    const auto serial = active->serial;
    scalarChange(scalar);
    if (auto* owner = active->owner; owner && active->serial == serial && operation.valid()) {
        guideChange(*owner);
    }
}

bool VertexInspector::currentEvent(const Source& source, const Context& context) const {
    const auto active = source.lock();
    return active && active->alive() && context && active->context() == context && context->admitted(library);
}

bool VertexInspector::focused(const Source& source) const {
    const auto active = source.lock();
    return active && active == focusedSource.lock();
}

void VertexInspector::focus(const Source& source, Context context) {
    if (!currentEvent(source, context)) {
        return;
    }
    ++lifetime->serial;
    focusedSource = source;
    current = context;
    deliverToEditors([context](auto& editor) { editor.focus(context); }, [context](auto& owner) {
        owner.guide.focus(owner.current, owner.scalar.authoringSelection());
    });
}

void VertexInspector::selectionChanged(const Source& source, const Context& context) {
    if (!current || !current->admitted(library) || !currentEvent(source, context)) {
        return;
    }
    ++lifetime->serial;
    if (current->sameBinding(*context)) {
        current = VertexScalarContext::composeSelection(current, context);
    }
    const auto delivered = current;
    deliverToEditors([delivered](auto& editor) { editor.selectionContextChanged(delivered); }, [delivered](auto& owner) {
        owner.guide.selectionContextChanged(owner.current, owner.scalar.authoringSelection());
    });
}

void VertexInspector::prepared(const Source& source, Context context) {
    if (!focused(source) || !currentEvent(source, context)) {
        return;
    }
    if (current && current->admitted(library) && current->sameBinding(*context)) {
        context = VertexScalarContext::composeSelection(context, current);
    } else {
        ++lifetime->serial;
    }
    current = context;
    deliverToEditors([context](auto& editor) { editor.preparedContextChanged(context); }, [context](auto& owner) {
        owner.guide.preparedContextChanged(context);
    });
}

void VertexInspector::retire(const Source& source, const MeshLibrary::LayerTarget& target) {
    if (!focused(source)) {
        return;
    }
    const auto publisher = source.lock();
    if (!publisher || !publisher->alive()) {
        retire();
        return;
    }
    ++lifetime->serial;
    current.reset();
    deliverToEditors([target](auto& editor) { editor.retire(target); }, [target](auto& owner) {
        owner.guide.retire(target);
    });
}

void VertexInspector::retire() {
    ++lifetime->serial;
    focusedSource.reset();
    current.reset();
    deliverToEditors([](auto& editor) { editor.retire(); }, [](auto& owner) { owner.guide.retire(); });
}

bool VertexInspector::finishInput() {
    const auto operation = history.operation();
    const auto active = lifetime;
    const auto serial = active->serial;
    const auto guideBefore = guide.product();
    if (!scalar.finishInput() || !active->owner || active->serial != serial || !operation.valid()) {
        return false;
    }
    auto* owner = active->owner;
    const auto guideAfter = owner->guide.product();
    if (owner->scalar.product().gestureToken != 0
            || (guideAfter.gestureToken != 0 && guideAfter.gestureToken != guideBefore.gestureToken)
            || (guideAfter.menuToken != 0 && guideAfter.menuToken != guideBefore.menuToken)) {
        return false;
    }
    if (!owner->guide.finishInput() || !active->owner || active->serial != serial || !operation.valid()) {
        return false;
    }
    owner = active->owner;
    const auto completedGuide = owner->guide.product();
    return owner->scalar.product().gestureToken == 0 && completedGuide.gestureToken == 0
            && completedGuide.menuToken == 0;
}

bool VertexInspector::canSelectedCommand(SelectedCommandKind kind) const {
    const auto source = focusedSource.lock();
    return source && source->canSelectedCommand(kind, current, library);
}

SelectedCommand VertexInspector::captureSelectedCommand(SelectedCommandKind kind) const {
    if (!current || !current->admitted(library) || !focusedSource.lock()) {
        return {};
    }
    const auto receipt = std::make_shared<SelectedReceipt>(SelectedReceipt {
        lifetime, focusedSource, current, lifetime->serial, kind
    });
    return {
        [receipt] {
            const auto active = receipt->lifetime.lock();
            return active && active->owner && active->owner->canSelectedCommand(*receipt);
        }, [receipt] {
            const auto active = receipt->lifetime.lock();
            return active && active->owner && active->owner->performSelectedCommand(*receipt);
        }
    };
}

bool VertexInspector::canEraseSelected() const {
    return canSelectedCommand(SelectedCommandKind::Erase);
}

EraseSelectedCommand VertexInspector::captureEraseSelected() const {
    return captureSelectedCommand(SelectedCommandKind::Erase);
}

bool VertexInspector::canSelectedCommand(const SelectedReceipt& receipt) const {
    const auto active = receipt.lifetime.lock();
    const auto source = receipt.source.lock();
    return active && active == lifetime && active->owner == this && active->serial == receipt.serial
            && source && source == focusedSource.lock()
            && source->canSelectedCommand(receipt.kind, receipt.context, library);
}

bool VertexInspector::performSelectedCommand(const SelectedReceipt& receipt) {
    const auto operation = history.operation();
    const auto active = lifetime;
    if (!canSelectedCommand(receipt) || !finishInput()) {
        return false;
    }
    auto* owner = active->owner;
    if (!owner || !operation.valid() || !owner->canSelectedCommand(receipt)) {
        return false;
    }
    const auto source = receipt.source.lock();
    const bool performed = source && source->performSelectedCommand(receipt.kind, receipt.context, owner->library);
    return performed && operation.valid() && active->owner != nullptr;
}

}
