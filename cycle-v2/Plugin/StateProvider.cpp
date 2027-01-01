#include "StateProvider.h"
#include "PatchState.h"
#include "Graph/GraphDocument.h"
#include "Graph/DocumentReport.h"
#include "../../sdk/state-provider/v1/IStateProvider.h"

namespace CycleV2 {

namespace {

constexpr int maxBytes = 64 * 1024 * 1024;

// Bound recursion before entering JUCE's recursive JSON parser.
bool framed(const char* bytes, int size) {
    if (!CharPointer_UTF8::isValidString(bytes, size)) {
        return false;
    }
    int depth = 0;
    bool quoted = false, escaped = false, finished = false;
    for (int i = 0; i < size; ++i) {
        const char c = bytes[i];
        if (!c) {
            return false;
        }
        if (quoted) {
            if (!escaped && c == '"') {
                quoted = false;
            }
            escaped = !escaped && c == '\\';
        } else if (c == ' ' || c == '\n' || c == '\r' || c == '\t') {
            continue;
        } else if (finished || (!depth && c != '{')) {
            return false;
        } else if (c == '"') {
            quoted = true;
        } else if (c == '{' || c == '[') {
            if (++depth > 128) {
                return false;
            }
        } else if (c == '}' || c == ']') {
            finished = --depth == 0;
        }
    }
    return finished;
}

var failure(const State::Error& error) {
    return State::object({ { "api", 1 }, { "ok", false },
            { "error", State::object({ { "code", error.code }, { "message", error.message } }) } });
}

var dispatch(const var& input, PluginParameters& parameters, const StateProvider::Capture& capture,
        const StateProvider::Document& document) {
    using State::object;
    if (!input["method"].isString() || !input["api"].isInt()) {
        throw State::Error { "invalidRequest", "Expected an API version and method" };
    }
    if ((int) input["api"] != 1) {
        throw State::Error { "unsupportedApi", "Expected API 1" };
    }
    const String method = input["method"];
    if (method == "voiceTargets") {
        if (input["transport"] == Amaranth::VoiceModulation::transport) {
            parameters.utilityBus.store(true);
        }
        return object({ { "transport", Amaranth::VoiceModulation::transport }, { "targets", parameters.voiceTargets() } });
    }
    if (method == "capabilities") {
        return object({ { "minor", 1 }, { "provider", State::provider }, { "schema", State::schema },
                { "sources", Array<var> { "current", "lastCapture" } },
                { "methods", Array<var> { "describeState", "compareStates", "composeState", "validateState", "voiceTargets",
                        "readDocumentEdits", "describeDocumentAt", "compareDocumentEdits" } } });
    }
    if (method == "readDocumentEdits" || method == "describeDocumentAt" || method == "compareDocumentEdits") {
        auto owner = document();
        if (!owner) {
            throw State::Error { "unavailable", "No document is loaded" };
        }
        return State::documentReport(owner->history(), method, input);
    }
    if (method == "describeState") {
        const auto source = input.getProperty("source", "current");
        if (!source.isString() || (source != "current" && source != "lastCapture")) {
            throw State::Error { "invalidRequest", "Unknown capture source" };
        }
        auto snapshot = capture(source == "lastCapture");
        auto result = object({ { "state", State::describe(snapshot.state) } });
        if (snapshot.position.isObject()) {
            result.getDynamicObject()->setProperty("documentPosition", snapshot.position);
        }
        return result;
    }
    if (method == "validateState") {
        State::validate(input["state"], parameters);
        return object({ { "valid", true } });
    }
    if (method != "compareStates" && method != "composeState") {
        throw State::Error { "unsupportedMethod", "Unknown provider method" };
    }
    const auto& before = input["before"];
    const auto& after = input["after"];
    State::validate(before, parameters);
    State::validate(after, parameters);
    if (method == "compareStates") {
        return object({ { "changes", State::compare(before, after) } });
    }
    const auto candidate = State::compose(before, after, input["take"]);
    State::validate(candidate, parameters);
    return object({ { "state", candidate } });
}

}

class StateProvider::Service final : public Amaranth::IStateProvider {
public:
    Service(PluginParameters& controls, Capture read, Document owner) :
            parameters(&controls)
        ,   capture(std::move(read))
        ,   document(std::move(owner)) {}

    Steinberg::tresult PLUGIN_API queryInterface(const Steinberg::TUID id, void** out) override {
        if (!out) {
            return Steinberg::kInvalidArgument;
        }
        *out = nullptr;
        if (!Steinberg::FUnknownPrivate::iidEqual(id, Amaranth::IStateProvider_iid)
                && !Steinberg::FUnknownPrivate::iidEqual(id, Steinberg::FUnknown_iid)) {
            return Steinberg::kNoInterface;
        }
        *out = static_cast<Amaranth::IStateProvider*>(this);
        addRef();
        return Steinberg::kResultOk;
    }

    Steinberg::uint32 PLUGIN_API addRef() override { return ++references; }

    Steinberg::uint32 PLUGIN_API release() override {
        const auto count = --references;
        if (count == 0) {
            delete this;
        }
        return count;
    }

    Steinberg::tresult PLUGIN_API request(const char* bytes, Steinberg::uint32 size,
            void* context, Reply reply) override {
        if (!bytes || !size || size > maxBytes || !reply) {
            return Steinberg::kInvalidArgument;
        }
        try {
            auto response = handle(bytes, (int) size);
            auto text = JSON::toString(response, true, 17);
            if (text.getNumBytesAsUTF8() > maxBytes) {
                text = JSON::toString(failure({ "tooLarge", "Reply exceeds the transport limit" }), true);
            }
            reply(context, text.toRawUTF8(), (Steinberg::uint32) text.getNumBytesAsUTF8());
            return Steinberg::kResultOk;
        } catch (...) {
            return Steinberg::kInternalError;
        }
    }

    void disconnect() {
        parameters = nullptr;
        capture = {};
        document = {};
    }

private:
    var handle(const char* bytes, int size) const {
        const auto* manager = MessageManager::getInstanceWithoutCreating();
        if (!manager || !manager->isThisTheMessageThread() || !parameters) {
            return failure({ "unavailable", "Call on the main thread while the component is active" });
        }
        var input;
        if (!framed(bytes, size) || JSON::parse(String::fromUTF8(bytes, size), input).failed()) {
            return failure({ "invalidRequest", "Expected a UTF-8 JSON object" });
        }
        try {
            auto response = dispatch(input, *parameters, capture, document);
            response.getDynamicObject()->setProperty("api", 1);
            response.getDynamicObject()->setProperty("ok", !response.hasProperty("error"));
            return response;
        } catch (const State::Error& error) {
            return failure(error);
        }
    }

    std::atomic<Steinberg::uint32> references { 1 };
    PluginParameters* parameters;
    Capture capture;
    Document document;
};

StateProvider::StateProvider(PluginParameters& parameters, Capture capture, Document document) :
        service(new Service(parameters, std::move(capture), std::move(document))) {}

StateProvider::~StateProvider() {
    service->disconnect();
    service->release();
}

int32_t StateProvider::queryIAudioProcessor(const Steinberg::TUID id, void** out) {
    // The wrapper owns its own FUnknown and all standard VST3 interfaces.
    if (!Steinberg::FUnknownPrivate::iidEqual(id, Amaranth::IStateProvider_iid)) {
        return VST3ClientExtensions::queryIAudioProcessor(id, out);
    }
    return service->queryInterface(id, out);
}

}
