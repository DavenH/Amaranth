#pragma once

#include "Graph/GraphCommandDispatcher.h"
#include "IDocumentGesture.h"

namespace CycleV2::Test {

// Test-only VST3 input fixture. Hosts discover the production reader independently.
class DocumentGesture final : public IDocumentGesture {
public:
    using Select = std::function<bool(const File&)>;
    DocumentGesture(std::weak_ptr<GraphDocument> target, Select select) :
            load(std::move(select))
        ,   document(std::move(target)) {}

    Steinberg::tresult PLUGIN_API selectPreset(const char* path) override {
        return !document.expired() && load(File(String::fromUTF8(path))) ? Steinberg::kResultOk : Steinberg::kResultFalse;
    }

    Steinberg::tresult PLUGIN_API queryInterface(const Steinberg::TUID id, void** out) override {
        if (!out) {
            return Steinberg::kInvalidArgument;
        }
        *out = nullptr;
        if (!Steinberg::FUnknownPrivate::iidEqual(id, gestureId)
                && !Steinberg::FUnknownPrivate::iidEqual(id, Steinberg::FUnknown_iid)) {
            return Steinberg::kNoInterface;
        }
        *out = static_cast<IDocumentGesture*>(this);
        addRef();
        return Steinberg::kResultOk;
    }

    Steinberg::uint32 PLUGIN_API addRef() override { return ++references; }

    Steinberg::uint32 PLUGIN_API release() override {
        auto count = --references;
        if (!count) {
            delete this;
        }
        return count;
    }

    Steinberg::tresult PLUGIN_API drag(double value) override {
        auto owner = document.lock();
        if (!owner) {
            return Steinberg::kResultFalse;
        }
        GraphCommandDispatcher commands(*owner);
        commands.beginTransientEdit();
        commands.setNodeParameter("delay", "wet", "Wet", "0.57");
        auto edit = commands.setNodeParameter("delay", "wet", "Wet", String(value, 3));
        commands.commitTransientEdit();
        return edit.succeeded() ? Steinberg::kResultOk : Steinberg::kResultFalse;
    }

    Steinberg::tresult PLUGIN_API undo() override {
        auto owner = document.lock();
        return owner && owner->undo() ? Steinberg::kResultOk : Steinberg::kResultFalse;
    }

    Steinberg::tresult PLUGIN_API redo() override {
        auto owner = document.lock();
        return owner && owner->redo() ? Steinberg::kResultOk : Steinberg::kResultFalse;
    }

private:
    Select load;
    std::weak_ptr<GraphDocument> document;
    std::atomic<Steinberg::uint32> references { 1 };
};

class GestureExtensions final : public VST3ClientExtensions {
public:
    GestureExtensions(VST3ClientExtensions& next, const std::shared_ptr<GraphDocument>& owner,
            DocumentGesture::Select select) :
            provider(next)
        ,   document(owner)
        ,   load(std::move(select)) {}

    int32_t queryIAudioProcessor(const Steinberg::TUID id, void** out) override {
        if (out && Steinberg::FUnknownPrivate::iidEqual(id, gestureId)) {
            *out = static_cast<IDocumentGesture*>(new DocumentGesture(document, load));
            return Steinberg::kResultOk;
        }
        return provider.queryIAudioProcessor(id, out);
    }

private:
    VST3ClientExtensions& provider;
    const std::shared_ptr<GraphDocument>& document;
    DocumentGesture::Select load;
};

}
