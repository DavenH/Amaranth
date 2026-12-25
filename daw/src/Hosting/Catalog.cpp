#include "Hosting/Catalog.h"

namespace Daw {

using namespace juce;

Catalog::Catalog(File cacheFile) :
        cache(std::move(cacheFile)) {
    formats.addDefaultFormats();
    if (auto xml = parseXML(cache)) {
        plugins.recreateFromXml(*xml);
    }
}

Catalog::~Catalog() {
    *active = false;
    pool.removeAllJobs(true, -1);
}

bool Catalog::scanChild(const String& identifier, const File& output) {
    AudioPluginFormatManager manager;
    manager.addDefaultFormats();
    KnownPluginList found;
    for (auto* format : manager.getFormats()) {
        if (format->fileMightContainThisPluginType(identifier)) {
            OwnedArray<PluginDescription> types;
            found.scanAndAddFile(identifier, false, types, *format);
        }
    }
    return !found.getTypes().isEmpty() && found.createXml()->writeTo(output);
}

static String scanIsolated(const String& identifier, const File& output) {
    ChildProcess child;
    const auto executable = File::getSpecialLocation(File::currentExecutableFile);
    if (!child.start(StringArray { executable.getFullPathName(), "--scan-child",
            identifier, output.getFullPathName() }, 0)) {
        return "Could not start scan worker";
    }
    const auto deadline = Time::getMillisecondCounterHiRes() + 30000;
    while (!child.waitForProcessToFinish(100)) {
        if (Thread::currentThreadShouldExit() || Time::getMillisecondCounterHiRes() > deadline) {
            child.kill();
            return "Scan interrupted or timed out";
        }
    }
    return output.existsAsFile() ? String() : "Scan failed for " + identifier;
}

void Catalog::scan(String identifier, Completion done) {
    pool.addJob([this, alive = active, identifier, done] {
        TemporaryFile file(".xml");
        auto error = scanIsolated(identifier, file.getFile());
        const auto xml = file.getFile().loadFileAsString();
        MessageManager::callAsync([this, alive, identifier, done, xml, error] {
            if (!*alive) {
                return;
            }
            KnownPluginList result;
            if (auto root = parseXML(xml)) {
                result.recreateFromXml(*root);
            }
            if (result.getTypes().isEmpty()) {
                plugins.addToBlacklist(identifier);
            } else {
                plugins.removeFromBlacklist(identifier);
                for (const auto& type : result.getTypes()) {
                    plugins.addType(type);
                }
            }
            cache.getParentDirectory().createDirectory();
            plugins.createXml()->writeTo(cache);
            done(error);
        });
    });
}

EditorWindow::EditorWindow(AudioPluginInstance& processor) :
        DocumentWindow(processor.getName(), Colour(0xff171d24), closeButton) {
    setUsingNativeTitleBar(true);
    auto* editor = processor.createEditorIfNeeded();
    if (editor == nullptr) {
        editor = new GenericAudioProcessorEditor(processor);
    }
    setContentOwned(editor, true);
    setResizable(editor->isResizable(), false);
    centreWithSize(getWidth(), getHeight());
    setVisible(true);
}

}
