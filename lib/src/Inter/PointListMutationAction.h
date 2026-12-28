#pragma once

#include <Curve/Mesh/PointListMutation.h>

#include "MeshMembershipTarget.h"
#include "UndoableActions.h"

// C1 history transport for the shared quiet point-membership delta. Domain
// admission and Guide table preparation retain the captured replay boundary.
class PointListMutationAction final : public ResponsiveUndoableAction {
public:
    static bool apply(Interactor& interactor, PointListMutation mutation);

    bool perform() override;
    bool undo() override;
    void performDelegate() override;
    void undoDelegate() override;
    void handleAsyncUpdate() override;

private:
    struct Context {
        Interactor* interactor;
        MeshMembershipTarget target;
        Mesh* mesh;
        VertexTransformReplay replay;
        SingletonRepo* repo;
        int updateSource;

        bool admitted() const;
        bool current() const;
        void clearSelection() const;
        void prepare() const;
        void complete(bool repaint) const;
    };

    PointListMutationAction(Interactor& interactor, Mesh& mesh, PointListMutation mutation);
    bool write(bool forward);
    bool replay(bool forward);

    Context context;
    PointListMutation mutation;
    bool prepareAsynchronously { true };
};
