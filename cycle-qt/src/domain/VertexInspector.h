#pragma once

#include "VertexGuideEdits.h"
#include "VertexPropertiesEditor.h"
#include "VertexScalarContext.h"

namespace CycleQt {

// Composes the original inspector's two edit roles and one semantic summary.
class VertexInspector final {
    struct Lifetime;
    struct SelectedReceipt;

public:
    VertexInspector(SingletonRepo& repo, SessionHistory& history,
                    std::function<void(const VertexPropertiesEditor::Change&)> scalarChanged,
                    std::function<void(const VertexGuideEdits::Change&)> guideChanged);
    ~VertexInspector();

    VertexScalarContext::Observer observer();
    void retire();
    bool finishInput();
    bool canSelectedCommand(SelectedCommandKind kind) const;
    SelectedCommand captureSelectedCommand(SelectedCommandKind kind) const;
    bool canEraseSelected() const;
    EraseSelectedCommand captureEraseSelected() const;
    VertexPropertiesEditor& scalars() { return scalar; }
    VertexGuideEdits& guides() { return guide; }

private:
    using Context = VertexScalarContext::Context;
    using Source = VertexScalarContext::Source;

    VertexScalarContext::Observer bind(Source source);
    void focus(const Source& source, Context context);
    void selectionChanged(const Source& source, const Context& context);
    void prepared(const Source& source, Context context);
    void retire(const Source& source, const MeshLibrary::LayerTarget& target);
    bool currentEvent(const Source& source, const Context& context) const;
    bool focused(const Source& source) const;
    bool canSelectedCommand(const SelectedReceipt& receipt) const;
    bool performSelectedCommand(const SelectedReceipt& receipt);
    template<class ScalarChange, class GuideChange>
    void deliverToEditors(ScalarChange scalarChange, GuideChange guideChange);

    MeshLibrary& library;
    SessionHistory& history;
    VertexPropertiesEditor scalar;
    VertexGuideEdits guide;
    Source focusedSource;
    Context current;
    std::shared_ptr<Lifetime> lifetime;
};

}
