#pragma once

#include <functional>
#include <memory>

#include <App/IrModellerMeshCommands.h>

#include "FlatPointCommandFrame.h"
#include "FlatPointEditor.h"

class SingletonRepo;

namespace CycleQt {

class PresetSessionPublication;
class VertexInspector;

// Native flat-point and chooser composition. The shared IR owner retains
// binding, graphic requests, deferred audio and original SourceIr intent.
class IrModellerAuthoring final : private MeshLibrary::Listener {
public:
    using Token = IrModellerMeshChooserSession::Token;
    using Target = IrModellerMeshChooserSession::Target;
    using OwnedMesh = IrModellerMeshChooserSession::OwnedMesh;
    using Result = IrModellerMeshChooserSession::Result;

    IrModellerAuthoring(SingletonRepo& repo, SessionHistory& history,
                       VertexInspector& inspector, PresetSessionPublication& publication);
    ~IrModellerAuthoring() override;
    IrModellerAuthoring(const IrModellerAuthoring&) = delete;
    IrModellerAuthoring& operator=(const IrModellerAuthoring&) = delete;

    FlatPointEditor& points() { return editor; }
    IrModellerMeshChooserSession& chooser() { return meshChooser; }
    IrModellerMeshCommands& commands() { return meshCommands; }
    Token open(const Target& target);
    Result replace(Token token, OwnedMesh mesh);
    Result paste(Token token);
    Result doubleMesh(Token token);
    void retire();

private:
    using Callbacks = IrModellerMeshChooserSession::Callbacks;

    Result edit(const std::function<Result(const Callbacks&)>& apply);
    Callbacks callbacks(const std::shared_ptr<FlatPointCommandFrame::Receipt>& command);
    void effectiveMeshChanged(int group, Mesh* mesh, MeshLibrary::ChangeCause cause) override;

    MeshLibrary& library;
    PresetSessionPublication& publication;
    FlatPointCommandFrame frame;
    FlatPointEditor editor;
    IrModellerMeshChooserSession meshChooser;
    IrModellerMeshCommands meshCommands;
    std::unique_ptr<MeshLibrary::ListenerSubscription> subscription;
    Token issuedToken {};
};

}
