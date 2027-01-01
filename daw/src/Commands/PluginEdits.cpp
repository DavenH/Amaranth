#include <pluginterfaces/vst/ivstcomponent.h>

#include "Commands/Session.h"
#include "../../../sdk/state-provider/v1/IStateProvider.h"

namespace Daw {

using namespace juce;

namespace {

struct StateReader final : ExtensionsVisitor {
    static void PLUGIN_API receive(void* context, const char* bytes, Steinberg::uint32 size) {
        if (bytes && size && size <= 64 * 1024 * 1024) {
            *static_cast<var*>(context) = JSON::parse(String::fromUTF8(bytes, (int) size));
        }
    }

    void visitVST3Client(const VST3Client& client) override {
        void* result = nullptr;
        auto* component = client.getIComponentPtr();
        if (!component || component->queryInterface(Amaranth::IStateProvider_iid, &result) != Steinberg::kResultOk || !result) {
            return;
        }
        auto* provider = static_cast<Amaranth::IStateProvider*>(result);
        const ScopeGuard release { [provider] { provider->release(); } };
        auto request = [&](const var& input) {
            const auto json = JSON::toString(input, true);
            var output;
            provider->request(json.toRawUTF8(), (Steinberg::uint32) json.getNumBytesAsUTF8(), &output, receive);
            return output;
        };
        const auto saved = request(object({ { "api", 1 }, { "method", "describeState" }, { "source", "lastCapture" } }));
        title = saved["state"]["data"]["title"];
        const auto& position = saved["documentPosition"];
        const auto seq = position["seq"].toString().getLargeIntValue();
        if (seq > 0) {
            const auto page = request(object({ { "api", 1 }, { "method", "readDocumentEdits" },
                    { "epoch", position["epoch"] }, { "after", String(seq - 1) }, { "through", String(seq) } }));
            if (page["events"].size() == 1) {
                label = page["events"][0]["label"];
            }
        }
    }

    String title, label;
};

}

struct Session::PluginWatch final : AudioProcessorListener {
    explicit PluginWatch(AudioPluginInstance& instance) : processor(instance) {
        capture();
        processor.addListener(this);
    }

    ~PluginWatch() override {
        processor.removeListener(this);
    }

    void capture() {
        state.reset();
        processor.getStateInformation(state);
        const int program = processor.getCurrentProgram();
        title = isPositiveAndBelow(program, processor.getNumPrograms()) ? processor.getProgramName(program) : String();
        StateReader reader;
        processor.getExtensions(reader);
        if (reader.title.isNotEmpty()) {
            title = reader.title;
        }
        label = reader.label;
        values.clear();
        for (auto* control : processor.getParameters()) {
            values.push_back(control->getValue());
        }
    }

    // Only the UI thread visits controls. Keep the stored review independent
    // of the processor and bound it for instruments with thousands of slots.
    var describeChanges(const std::vector<float>& previous) const {
        Array<var> changes;
        int count = 0;
        if (previous.size() == values.size()) {
            for (auto* control : processor.getParameters()) {
                const auto index = control->getParameterIndex();
                if (!isPositiveAndBelow(index, (int) values.size()) || previous[index] == values[index]
                        || !control->isAutomatable()) {
                    continue;
                }
                if (++count > 64) {
                    continue;
                }
                const auto from = previous[index];
                const auto to = values[index];
                auto left = control->getText(from, 48);
                auto right = control->getText(to, 48);
                if (left.isEmpty() || right.isEmpty() || left == right) {
                    left = String(from, 5);
                    right = String(to, 5);
                }
                changes.add(object({ { "name", control->getName(80) }, { "from", from }, { "to", to },
                        { "original", left.substring(0, 48) }, { "edited", right.substring(0, 48) } }));
            }
        }
        return object({ { "count", count }, { "parameters", changes } });
    }

    void audioProcessorParameterChanged(AudioProcessor*, int, float) override {}

    void audioProcessorParameterChangeGestureEnd(AudioProcessor*, int index) override {
        pending.store(index);
    }

    void audioProcessorChanged(AudioProcessor*, const ChangeDetails& details) override {
        if (details.nonParameterStateChanged || details.programChanged) {
            pending.store(-1);
        }
    }

    AudioPluginInstance& processor;
    MemoryBlock state;
    std::vector<float> values;
    String title, label;
    static constexpr int idle = -2;
    std::atomic<int> pending { idle };
};

Session::PluginWatch& Session::watchPlugin(const String& id) {
    auto& watch = watches[id];
    if (!watch) {
        watch = std::make_shared<PluginWatch>(*live->plugin(id));
    }
    return *watch;
}

void Session::flushPluginEdits() {
    if (busy()) {
        return;
    }
    if (live->refreshParameterLabels() && changed) {
        changed();
    }
    for (auto& [id, watch] : watches) {
        const auto index = watch->pending.exchange(PluginWatch::idle);
        if (index != PluginWatch::idle) {
            recordPlugin(id, index, "editPlugin");
        }
    }
}

void Session::recordPlugin(const String& id, int parameter, const String& operation) {
    auto& watch = *watches.at(id);
    watch.pending.store(PluginWatch::idle);
    MemoryBlock before;
    before.swapWith(watch.state);
    const auto previousTitle = watch.title;
    auto previousValues = std::move(watch.values);
    watch.capture();
    if (before.isEmpty() || watch.state.isEmpty()) {
        mayHavePluginEdits = true;
        return;
    }
    if (before == watch.state) {
        return;
    }
    auto slot = locate(root, id);
    const auto& controls = watch.processor.getParameters();
    String setting;
    if (isPositiveAndBelow(parameter, controls.size())) {
        auto* control = controls[parameter];
        setting = control->getName(80) + " " + control->getCurrentValueAsText();
    } else if (watch.title != previousTitle || operation == "selectProgram") {
        setting = "Preset " + watch.title;
    } else {
        setting = watch.label.isNotEmpty() ? watch.label : "Settings";
    }
    const auto track = slot.getParent()["name"].toString();
    const auto owner = (track.isEmpty() ? String() : track + " / ") + watch.processor.getName();
    const auto label = (owner + " - " + setting).replaceCharacter('\t', ' ');
    // Never expand a sampler-sized state into a journal larger than the
    // writer can publish. Keep the visible event and live undo in that case.
    const bool retain = before.getSize() + watch.state.getSize() <= EditJournal::budget * 3 / 4;
    const auto encode = [retain](const MemoryBlock& data) {
        return retain ? Base64::toBase64(data.getData(), data.getSize()) : String();
    };
    const auto digest = SHA256(watch.state).toHexString();
    auto payload = object({ { "id", id }, { "type", slot["plugin"] }, { "digest", digest },
            { "before", encode(before) }, { "after", encode(watch.state) } });
    auto review = watch.describeChanges(previousValues);
    auto* fields = review.getDynamicObject();
    fields->setProperty("subject", owner);
    fields->setProperty("setting", setting);
    if (watch.title != previousTitle || operation == "selectProgram") {
        fields->setProperty("previousPreset", previousTitle);
        fields->setProperty("preset", watch.title);
    }
    payload.getDynamicObject()->setProperty("review", review);
    slot.setProperty("state", var(before), nullptr);
    EditJournal::Transaction transaction(root);
    history.beginNewTransaction("Plugin\t" + id + "\t" + label);
    slot.setProperty("state", var(watch.state), &history);
    slot.setProperty("pluginSetting", setting, &history);
    slot.setProperty("pluginEditId", digest, &history);
    discardFuture();
    transaction.commit(journal, operation, Time::getCurrentTime(), label, std::move(payload));
    publish();
}

void Session::restorePlugin(Tree slot) {
    const String id = slot["id"];
    auto* instance = live->plugin(id);
    const auto* data = slot["state"].getBinaryData();
    if (!instance || !data || data->isEmpty()) {
        throw String("Missing plug-in state");
    }
    instance->setStateInformation(data->getData(), (int) data->getSize());
    live->programChanged(id);
    if (auto it = watches.find(id); it != watches.end()) {
        it->second->capture();
        it->second->pending.store(PluginWatch::idle);
    }
}

}
