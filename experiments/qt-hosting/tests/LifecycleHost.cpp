#include <atomic>
#include <memory>
#include <stdexcept>

#include <juce_audio_utils/juce_audio_utils.h>
#include <QGuiApplication>
#include <QImage>
#include <QPointer>
#include <QQuickItem>
#include <QQuickView>
#include <QVariant>

namespace {
void require(bool condition, const juce::String& message) {
    if (!condition) {
        throw std::runtime_error(message.toStdString());
    }
}

QGuiApplication* qtApplication() { return qobject_cast<QGuiApplication*>(QCoreApplication::instance()); }

QList<QQuickView*> hostingViews() {
    QList<QQuickView*> result;
    if (qtApplication() != nullptr) {
        for (auto* window : QGuiApplication::allWindows()) {
            if (auto* view = qobject_cast<QQuickView*>(window);
                    view != nullptr && view->objectName() == "amaranthHostingView") {
                result.append(view);
            }
        }
    }
    return result;
}

class EditorWindow final : public juce::DocumentWindow {
public:
    using juce::DocumentWindow::DocumentWindow;
    void closeButtonPressed() override { juce::JUCEApplication::getInstance()->systemRequestedQuit(); }
};

struct HostedPlugin {
    std::unique_ptr<juce::AudioPluginInstance> processor;
    std::unique_ptr<EditorWindow> window;
    QPointer<QQuickView> view;
    std::shared_ptr<std::atomic<int>> frames;

    QObject* child(const char* name) const {
        auto* root = view != nullptr ? view->rootObject() : nullptr;
        require(root != nullptr && root->objectName() == "workbench", "Missing workbench root");
        auto* object = root->findChild<QObject*>(QString::fromUtf8(name));
        require(object != nullptr, juce::String("Missing Qt object: ") + name);
        return object;
    }
    bool ready() const { return view != nullptr && view->isVisible() && frames->load() > 0; }
    void open() {
        const auto previous = hostingViews();
        auto* editor = processor->createEditorIfNeeded();
        require(editor != nullptr, "VST3 editor creation failed");
        window = std::make_unique<EditorWindow>("VST3 Qt lifecycle", juce::Colours::black,
                juce::DocumentWindow::closeButton, true);
        window->setUsingNativeTitleBar(true);
        window->setContentOwned(editor, true);
        window->setSize(1200, 800);
        window->setTopLeftPosition(previous.isEmpty() ? 30 : 100, previous.isEmpty() ? 30 : 100);
        frames = std::make_shared<std::atomic<int>>(0);
        for (auto* candidate : hostingViews()) {
            if (!previous.contains(candidate)) {
                require(view == nullptr, "Editor created multiple Qt views");
                view = candidate;
            }
        }
        require(view != nullptr, "VST3 editor has no discoverable Qt view");
        QObject::connect(view.data(), &QQuickWindow::frameSwapped, view.data(),
                [count = frames]() { ++*count; }, Qt::DirectConnection);
        window->setVisible(true);
        view->update();
        require(window->getPeer() != nullptr && window->getPeer()->getNativeHandle() != nullptr,
                "Editor has no native desktop parent");
    }
    void close() {
        window.reset();
        require(view == nullptr && processor->getActiveEditor() == nullptr,
                "Editor/Qt view was not destroyed synchronously");
    }
    void destroy() {
        close();
        processor->releaseResources();
        processor.reset();
    }
    void verifyAudio(float expected) {
        juce::AudioBuffer<float> audio(2, 64);
        juce::MidiBuffer midi;
        for (int channel = 0; channel < 2; ++channel) {
            juce::FloatVectorOperations::fill(audio.getWritePointer(channel), 1.0f, 64);
        }
        processor->processBlock(audio, midi);
        for (int channel = 0; channel < 2; ++channel) {
            const auto range = audio.findMinMax(channel, 0, 64);
            require(range.getStart() >= expected - 0.00001f && range.getEnd() <= expected + 0.00001f,
                    "Loaded VST3 audio gain mismatch");
        }
    }
};

class LifecycleHost final : public juce::JUCEApplication, private juce::Timer {
public:
    const juce::String getApplicationName() override { return "QtHostingLifecycle"; }
    const juce::String getApplicationVersion() override { return "0.1.0"; }

    void initialise(const juce::String&) override {
        started = juce::Time::getMillisecondCounterHiRes();
        report->setProperty("checks", juce::var(checks.get()));
        report->setProperty("proofBoundaries", "Real VST3 loader; offline audio; full-window image comparison only. "
                "Native input, SDK AudioPluginHost execution, realtime audio, DAW coexistence and dlclose are unproved.");
        try {
            const auto args = getCommandLineParameterArray();
            const int outputIndex = args.indexOf("--output");
            require(outputIndex >= 0 && outputIndex + 1 < args.size(), "Required: --plugin absolute.vst3 --output artifactdir");
            const auto output = juce::File::getCurrentWorkingDirectory().getChildFile(args[outputIndex + 1]);
            require(output.createDirectory().wasOk(), "Cannot create output directory");
            reportFile = output.getChildFile("result.json");
            const int pluginIndex = args.indexOf("--plugin");
            require(args.size() == 4 && (pluginIndex == 0 || pluginIndex == 2)
                    && outputIndex == 2 - pluginIndex, "Expected exactly --plugin and --output pairs");
            const auto path = args[pluginIndex + 1];
            require(juce::File::isAbsolutePath(path), "Plugin bundle path must be absolute");
            require(juce::File(path).isDirectory() && path.endsWithIgnoreCase(".vst3"), "Missing .vst3 bundle");
            report->setProperty("plugin", path);
            record("initialQtApplicationAbsent", QCoreApplication::instance() == nullptr);
            auto* format = new juce::VST3PluginFormat;
            formats.addFormat(format);
            juce::OwnedArray<juce::PluginDescription> types;
            format->findAllTypesForFile(types, path);
            require(types.size() == 1, "Expected exactly one VST3 plugin type in bundle");
            description = *types[0];
            load(first);
            load(second);
            first.open();
            second.open();
            advance(Stage::twoViews);
            startTimer(100);
        } catch (const std::exception& error) {
            finish(error.what());
        } catch (...) {
            finish("Unknown initialization exception");
        }
    }
    void shutdown() override {
        stopTimer();
        for (auto* plugin : { &first, &second }) {
            plugin->window.reset();
            if (plugin->processor != nullptr) {
                plugin->processor->releaseResources();
                plugin->processor.reset();
            }
        }
    }
    void systemRequestedQuit() override { finish("Host closed before lifecycle completed"); }

private:
    enum class Stage { twoViews, delivery, changedImage, animation, firstReopened,
                       firstDestroyed, secondReopened, allDestroyed, reloaded };
    void load(HostedPlugin& plugin) {
        juce::String error;
        plugin.processor = formats.createPluginInstance(description, 48000.0, 64, error);
        require(plugin.processor != nullptr, "VST3 load failed: " + error);
        plugin.processor->setPlayConfigDetails(2, 2, 48000.0, 64);
        plugin.processor->prepareToPlay(48000.0, 64);
    }
    void record(const juce::String& name, bool passed) {
        checks->setProperty(name, passed);
        require(passed, "Check failed: " + name);
    }
    void advance(Stage next) {
        stage = next;
        stageStarted = juce::Time::getMillisecondCounterHiRes();
    }
    void finish(const juce::String& error = {}) {
        stopTimer();
        report->setProperty("status", error.isEmpty() ? "passed" : "failed");
        report->setProperty("elapsedMs", juce::Time::getMillisecondCounterHiRes() - started);
        report->setProperty("exceptions", juce::Array<juce::var>{});
        if (error.isNotEmpty()) {
            report->setProperty("exceptions", juce::Array<juce::var>{ error });
            checks->setProperty("stage" + juce::String(static_cast<int>(stage)), false);
            juce::Logger::writeToLog(error);
        }
        report->setProperty("stage", static_cast<int>(stage));
        const bool written = reportFile != juce::File()
                && reportFile.replaceWithText(juce::JSON::toString(juce::var(report.get())));
        if (!written) {
            juce::Logger::writeToLog("Cannot write result.json (check --output)");
        }
        setApplicationReturnValue(error.isEmpty() && written ? 0 : 1);
        quit();
    }
    void saveHostGraph() {

        juce::PluginDescription actual;
        first.processor->fillInPluginDescription(actual);
        actual.fileOrIdentifier = description.fileOrIdentifier;
        auto xml = actual.createXml();
        const auto descriptionFile = reportFile.getSiblingFile("plugin-description.xml");
        require(xml->writeTo(descriptionFile), "Cannot save plugin description");
        report->setProperty("pluginDescriptionFile", descriptionFile.getFullPathName());
        // SDK PluginGraph::createNodeXml and PluginWindow::getOpenProp(Type::normal).
        juce::XmlElement graph("FILTERGRAPH");
        auto* node = graph.createNewChildElement("FILTER");
        node->setAttribute("uid", 1);
        node->setAttribute("x", 0.5);
        node->setAttribute("y", 0.5);
        node->setAttribute("uiopen_Normal", 1);
        node->addChildElement(xml.release());
        node->createNewChildElement("STATE")->addTextElement(savedState.toBase64Encoding());
        // Optional LAYOUT is omitted: the SDK reader retains the plugin's default stereo buses.
        const auto file = reportFile.getSiblingFile("hosting.filtergraph");
        require(graph.writeTo(file), "Cannot save SDK host filtergraph");
        report->setProperty("audioPluginHostGraph", file.getFullPathName());
    }
    void startAnimation() {
        phase = first.child("surfaceViewport")->property("phase").toDouble();
        require(first.child("animationToggle")->setProperty("checked", true), "Cannot enable animation");
        advance(Stage::animation);
    }
    void step() {
        const bool needsFirst = stage == Stage::twoViews || stage == Stage::firstReopened || stage == Stage::reloaded;
        const bool needsSecond = stage == Stage::twoViews || stage == Stage::secondReopened;
        if ((needsFirst && !first.ready()) || (needsSecond && !second.ready())) {
            return;
        }
        switch (stage) {
            case Stage::twoViews:
                record("twoRenderedNativeEditors", hostingViews().size() == 2);
                first.child("heightSlider");
                before = first.view->grabWindow();
                record("embeddedScreenshot", !before.isNull() && before.save(
                        QString::fromStdString(reportFile.getSiblingFile("embedded-window.png").getFullPathName().toStdString())));
                require(QMetaObject::invokeMethod(qtApplication(), [this]() { queuedDelivered = true; },
                        Qt::QueuedConnection), "Cannot queue host Qt callback");
                advance(Stage::delivery);
                break;
            case Stage::delivery: {
                auto* app = qtApplication();
                require(app != nullptr, "Plugin Qt application disappeared");
                if (!queuedDelivered || app->property("amaranthTimerTicks").toInt() <= 1
                        || app->property("amaranthQueuedCalls").toInt() < 1
                        || app->property("amaranthDeferredDeletes").toInt() < 1) {
                    return;
                }
                record("pluginDrivenQtDelivery", true);

                require(!first.processor->getParameters().isEmpty(), "Plugin has no gain parameter");
                auto* gain = first.processor->getParameters()[0];
                gain->beginChangeGesture();
                gain->setValueNotifyingHost(0.25f);
                gain->endChangeGesture();
                first.verifyAudio(0.25f);
                first.processor->getStateInformation(savedState);
                record("hostGainAudioAndState", savedState.getSize() > 0);
                saveHostGraph();
                require(first.child("surfaceViewport")->setProperty("heightScale", 1.1), "Cannot set surface height");
                advance(Stage::changedImage);
                break;
            }
            case Stage::changedImage: {
                const auto after = first.view->grabWindow();
                if (after.isNull() || after == before) {
                    return;
                }
                record("propertyEditChangedWindowImage", first.child("surfaceViewport")->property("heightScale").toDouble() == 1.1);
                require(first.child("nameField")->setProperty("text", "Lifecycle property edit"), "Cannot set text property");
                record("textPropertyEditNotNativeInput", first.child("nameField")->property("text").toString() == "Lifecycle property edit");
                startAnimation();
                break;
            }
            case Stage::animation:
                if (first.child("surfaceViewport")->property("phase").toDouble() == phase) {
                    return;
                }
                record("animationAdvanced", true);
                first.close();
                first.verifyAudio(0.25f);
                record("audioAfterActiveEditorClose", hostingViews().size() == 1 && second.ready());
                if (reopens < 5) {
                    first.open();
                    advance(Stage::firstReopened);
                } else {
                    first.destroy();
                    advance(Stage::firstDestroyed);
                }
                break;
            case Stage::firstReopened:
                first.verifyAudio(0.25f);
                record("firstReopen" + juce::String(++reopens), hostingViews().size() == 2);
                startAnimation();
                break;
            case Stage::firstDestroyed:
                record("secondSurvivesFirstProcessor", qtApplication() != nullptr && second.ready());
                second.close();
                record("runtimeSurvivesEditorlessProcessor", qtApplication() != nullptr && hostingViews().isEmpty());
                second.verifyAudio(0.5f);
                second.open();
                advance(Stage::secondReopened);
                break;
            case Stage::secondReopened:
                record("secondEditorReopened", hostingViews().size() == 1);
                second.destroy();
                advance(Stage::allDestroyed);
                break;
            case Stage::allDestroyed:
                record("ownedQtApplicationReleased", QCoreApplication::instance() == nullptr);
                load(first);
                first.processor->setStateInformation(savedState.getData(), static_cast<int>(savedState.getSize()));
                first.verifyAudio(0.25f);
                first.open();
                advance(Stage::reloaded);
                break;
            case Stage::reloaded:
                record("runtimeReinitializedAndStateRestored", qtApplication() != nullptr && hostingViews().size() == 1);
                first.destroy();
                record("reinitializedQtApplicationReleased", QCoreApplication::instance() == nullptr);
                finish();
                break;
        }
    }
    void timerCallback() override {
        try {
            const auto now = juce::Time::getMillisecondCounterHiRes();
            require(now - started < 30000.0, "Total lifecycle timeout (30 seconds)");
            require(now - stageStarted < 5000.0, "Lifecycle stage timeout (5 seconds)");
            step();
        } catch (const std::exception& error) {
            finish(error.what());
        } catch (...) {
            finish("Unknown lifecycle exception");
        }
    }

    juce::AudioPluginFormatManager formats;
    juce::PluginDescription description;
    HostedPlugin first;
    HostedPlugin second;
    juce::DynamicObject::Ptr report = new juce::DynamicObject;
    juce::DynamicObject::Ptr checks = new juce::DynamicObject;
    juce::File reportFile;
    juce::MemoryBlock savedState;
    QImage before;
    Stage stage = Stage::twoViews;
    double started = 0.0;
    double stageStarted = 0.0;
    double phase = 0.0;
    int reopens = 0;
    bool queuedDelivered = false;
};
}

START_JUCE_APPLICATION(LifecycleHost)
