#pragma once

#include <optional>

#include "Commands/Edits.h"
#include "Commands/Recovery.h"
#include "Hosting/EditorWindow.h"
#include "Playback/Render.h"
#include "Playback/SampleAudition.h"
#include "Project/EditJournal.h"

namespace Daw {

class ProjectHistory;
class JournalFile;

class Session final : public juce::AudioSource {
public:
    explicit Session(Catalog& registry, juce::File preferences = {}, juce::File library = {});
    ~Session() override;

    juce::String startDevice();
    double displayTime(double frameSeconds = 0.) const;
    OutputClock::Position audiblePosition(double frameSeconds = 0.) const;
    double audibleBeat() const { return audiblePosition().beat; }
    const juce::AudioDeviceManager& devices() const { return *device; }
    void setEditorTheme(bool light);
    int displayDelay() const { return displayDelayMs; }
    juce::String configureOutput(const juce::AudioDeviceManager::AudioDeviceSetup&, int delayMs);
    juce::var dispatch(const juce::var& command);
    Tree project() const { return root; }
    Engine& audio() const { return *live; }
    Tree transportProject() const { return preview ? preview->project : root; }
    Engine& transport() const { return preview ? *preview->engine : *live; }
    bool playRequested() const { return queuedPlay.has_value() || transport().playing.load(); }
    // The status callback stays registered until the next request or dismissal.
    void auditionHistory(const juce::var& point, std::function<void(juce::String)> ready);
    void endHistoryAudition();
    bool busy() const { return pending != nullptr; }
    const juce::String& selection() const { return selected; }
    int revision() const { return version; }
    int versionListRevision() const { return versionListGeneration; }
    juce::String nextEdit(bool undo) const;
    void flushPluginEdits();
    bool dirty() const { return version != savedVersion || mayHavePluginEdits; }

    juce::String pollRecovery(juce::uint32 now, bool interacting) {
        return recovery.poll(*this, now, interacting);
    }

    Catalog& catalog;
    juce::File renderDirectory;
    SampleAudition audition;
    std::function<void()> changed;
    std::function<juce::PopupMenu(Tree)> parameterMenu;
    std::function<void(const juce::File&)> fileChanged;
    std::function<bool(const juce::File&)> screenshot;

private:
    friend class AutomaticRecovery;
    const juce::File& historyDirectory();
    juce::var execute(const juce::var& command);
    juce::var pluginCommand(const juce::var& command);
    juce::var apply(const juce::var& command, const juce::String& label = {});
    struct MidiProposal {
        juce::String id, head;
        juce::var command, receipt;
        juce::String auditionError;
    };
    juce::var previewMidiTransfer(const juce::var& command);
    juce::var applyMidiTransfer(const juce::var& command);
    juce::var midiTransferStatus() const;
    juce::var auditionMidiTransfer(const juce::var& command);
    void stopMidiAudition();
    Tree proposedMidiProject(const juce::String& id);
    void captureForTransfer();
    juce::var files(const juce::var& command);
    juce::var jobs(const juce::var& command);
    juce::var inspect(const juce::var& command);
    using Prepared = std::vector<std::shared_ptr<const AudioAsset::Samples>>;
    static bool prepareAudio(Tree project, double rate, Prepared& buffers, const ProjectChanges* changes = nullptr);
    juce::var editScore(const juce::String& id) const;
    juce::var openVersion(const juce::var& command);
    juce::var versionCommand(const juce::var& command);
    void installProject(Tree next, Prepared buffers, const juce::File* opened);
    void reload(Prepared buffers);
    void matchOutput();
    Tree historyProject(const juce::var& point);
    void activatePreview();
    void failPreview(const juce::String& error);
    void publish();
    void saveJournal(juce::ThreadPool* writer = nullptr);
    void beginJournal();
    void travelJournal(bool undo);
    void discardFuture();
    struct PluginWatch;
    PluginWatch& watchPlugin(const juce::String& id);
    void recordPlugin(const juce::String& id, int parameter, const juce::String& operation);
    void restorePlugin(Tree slot);
    juce::String journalError() const;
    void prepareToPlay(int size, double rate) override;
    void releaseResources() override {}
    void getNextAudioBlock(const juce::AudioSourceChannelInfo&) override;

    Tree root = newProject();
    EditJournal journal { root };
    std::optional<MidiProposal> proposal;
    juce::UndoManager history;
    EditJournal::Cursor previous;
    Tree redoAnchor;
    size_t anchorDepth = 0;
    juce::File historyLibrary;
    std::shared_ptr<JournalFile> journalFile;
    AutomaticRecovery recovery;
    std::unique_ptr<ProjectHistory> versions;
    int version = 0;
    int savedVersion = 0;
    int versionListGeneration = 0;
    bool mayHavePluginEdits = false;
    juce::String selected;
    juce::String job;
    juce::var lastRender;
    juce::String scanStatus;
    Catalog::ScanResult scanResult;
    juce::String scanId;
    std::unique_ptr<juce::AudioDeviceManager> device;
    juce::File outputPreferences;
    bool lightEditors = false;
    int displayDelayMs = 0;
    OutputPlayer player;
    std::unique_ptr<RenderPool> renderPool;
    juce::SpinLock lock;
    double outputRate = 48000.;
    int outputBlock = 512;
    bool outputReady = true;
    std::shared_ptr<Engine> live;
    std::shared_ptr<Engine> pending;
    struct HistoryPreview {
        juce::String id;
        Tree project;
        std::shared_ptr<Engine> engine;
        bool ready = false;

        bool matchOutput(const Engine& live);
    };
    std::unique_ptr<HistoryPreview> preview, alternate;
    std::function<void(juce::String)> previewStatus;
    std::optional<double> queuedPlay;
    std::map<juce::String, std::shared_ptr<PluginWatch>> watches;
    std::map<juce::String, std::unique_ptr<EditorWindow>> windows;
    std::unique_ptr<Render> render;
    std::shared_ptr<bool> alive { std::make_shared<bool>(true) };
};

}
