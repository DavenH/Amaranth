#pragma once

#include <functional>
#include <memory>

#include <App/WaveshaperMeshCommands.h>

#include "WaveshaperPointEditor.h"
#include "FlatPointCommandFrame.h"

class SingletonRepo;

namespace CycleQt {

class PresetSessionPublication;
class VertexInspector;

// Native input and document framing around the shared Waveshaper commands.
// The effect, mesh library and chooser lease retain source/storage policy.
class WaveshaperAuthoring final : private MeshLibrary::Listener {
public:
    using Token = WaveshaperMeshChooserSession::Token;
    using Target = WaveshaperMeshChooserSession::Target;
    using OwnedMesh = WaveshaperMeshChooserSession::OwnedMesh;
    using Result = WaveshaperMeshChooserSession::Result;

    WaveshaperAuthoring(SingletonRepo& repo, SessionHistory& history,
                       VertexInspector& inspector, PresetSessionPublication& publication);
    ~WaveshaperAuthoring() override;
    WaveshaperAuthoring(const WaveshaperAuthoring&) = delete;
    WaveshaperAuthoring& operator=(const WaveshaperAuthoring&) = delete;

    WaveshaperPointEditor& points() { return editor; }
    WaveshaperMeshChooserSession& chooser() { return meshChooser; }
    WaveshaperMeshCommands& commands() { return meshCommands; }
    Token open(const Target& target);
    Result replace(Token token, OwnedMesh mesh);
    Result paste(Token token);
    Result doubleMesh(Token token);
    void retire();

private:
    using Callbacks = WaveshaperMeshChooserSession::Callbacks;

    Result edit(const std::function<Result(const Callbacks&)>& apply);
    Callbacks callbacks(const std::shared_ptr<FlatPointCommandFrame::Receipt>& command);
    void effectiveMeshChanged(int group, Mesh* mesh) override;

    MeshLibrary& library;
    PresetSessionPublication& publication;
    FlatPointCommandFrame frame;
    WaveshaperPointEditor editor;
    WaveshaperMeshChooserSession meshChooser;
    WaveshaperMeshCommands meshCommands;
    std::unique_ptr<MeshLibrary::ListenerSubscription> subscription;
    Token issuedToken {};
};

}
