#include <cstdint>
#include <cstring>

#include <catch2/catch_test_macros.hpp>

#include <Audio/Multisample.h>
#include <Audio/PitchedSample.h>
#include <Curve/Mesh/MeshOperationDiagnostics.h>

#include "MorphDocumentTrace.h"
#include "../../../Audio/GuideCurveRuntime.h"

namespace MorphDocumentTestSupport {
    namespace {
        juce::var floatState(float value) {
            std::uint32_t bits;
            std::memcpy(&bits, &value, sizeof(bits));
            return juce::var(juce::Array<juce::var> { double(value), static_cast<juce::int64>(bits) });
        }
    }

    juce::var sampleState(Multisample& samples) {
        juce::Array<juce::var> result;
        for (int index = 0; index < samples.size(); ++index) {
            const auto* sample = samples.getSampleAt(index);
            REQUIRE(sample != nullptr);
            auto entry = PresetJson::object();
            entry->setProperty("midi", juce::Array<juce::var> { sample->midiRange.getStart(), sample->midiRange.getEnd() });
            entry->setProperty("velocity", juce::Array<juce::var> { sample->veloRange.getStart(), sample->veloRange.getEnd() });
            entry->setProperty("position", sample->playbackPos);
            entry->setProperty("frames", sample->size());
            entry->setProperty("sampleRate", sample->samplerate);
            entry->setProperty("meshLayer", sample->meshLayerIndex);
            entry->setProperty("current", samples.getCurrentSample() == sample);
            result.add(PresetJson::toVar(entry));
        }
        return juce::var(result);
    }

    juce::var approvedModelExpected(const juce::var& original, const juce::String& name, const juce::var& approved) {
        auto expected = juce::JSON::parse(juce::JSON::toString(original));
        if (name == "defaults") {
            const auto witness = PresetJson::property(approved, "sharedProjectionWitness");
            REQUIRE(witness.getDynamicObject() != nullptr);
            expected.getDynamicObject()->setProperty("oldIndependentSecond",
                    PresetJson::property(witness, "expectedSharedModelSavedState"));
        } else if (name == "quiet-live") {
            // The original fixture accepts the literal double 0.2 through the synchronous Red control.
            // Its subsequent float display roundtrip is no longer a persistence authority.
            for (const char* key : { "red-slider-call-order", "feedback-indicators-only", "playback-origin-quiet" }) {
                auto state = PresetJson::property(expected, key);
                auto xml = juce::parseXML(PresetJson::property(state, "xml").toString());
                REQUIRE(xml != nullptr);
                auto* morph = xml->getChildByName("MorphPanel");
                REQUIRE(morph->getStringAttribute("red") == "0.2000000029802322");
                morph->setAttribute("red", 0.2);
                state.getDynamicObject()->setProperty("xml", xml->toString());
            }
        } else if (name == "async") {
            const auto witnesses = PresetJson::property(approved, "queuedAndFallbackWitnesses");
            REQUIRE(witnesses.getArray() != nullptr);
            for (const auto& witness : *witnesses.getArray()) {
                const auto path = PresetJson::property(witness, "originalPath");
                const auto key = (*path.getArray())[1].toString();
                auto state = PresetJson::property(expected, key);
                auto xml = juce::parseXML(PresetJson::property(state, "xml").toString());
                REQUIRE(xml != nullptr);
                auto* morph = xml->getChildByName("MorphPanel");
                REQUIRE(morph != nullptr);
                REQUIRE(morph->getStringAttribute("blue") == PresetJson::property(witness, "originalBlueXmlAttribute").toString());
                morph->setAttribute("blue", PresetJson::property(witness, "expectedModelBlueXmlAttribute").toString());
                state.getDynamicObject()->setProperty("xml", xml->toString());
            }
        }
        return expected;
    }

    juce::var positionState(const MorphPosition& position) {
        auto result = PresetJson::object();
        for (const auto& field : { std::pair<int, const char*> { Vertex::Time, "time" },
                                   { Vertex::Red, "red" }, { Vertex::Blue, "blue" } }) {
            auto parameter = PresetJson::object();
            const auto& value = position[field.first];
            parameter->setProperty("current", floatState(value.getCurrentValue()));
            parameter->setProperty("target", floatState(value.getTargetValue()));
            parameter->setProperty("past", floatState(value.getPastCurrentValue()));
            parameter->setProperty("converted", floatState(float(value)));
            parameter->setProperty("depth", floatState(position.depthAt(field.first)));
            result->setProperty(field.second, PresetJson::toVar(parameter));
        }
        return PresetJson::toVar(result);
    }

    juce::var feedbackState(const ModulationService::Feedback& feedback) {
        auto result = PresetJson::object();
        result->setProperty("red", floatState(feedback.red.value));
        result->setProperty("redGeneration", static_cast<juce::int64>(feedback.red.generation));
        result->setProperty("blue", floatState(feedback.blue.value));
        result->setProperty("blueGeneration", static_cast<juce::int64>(feedback.blue.generation));
        return PresetJson::toVar(result);
    }

    juce::var workState(SingletonRepo& repo) {
        const auto counts = MeshOperationDiagnostics::counts();
        const auto& guides = repo.get<GuideCurveRuntime>("GuideCurveRuntime");
        auto result = PresetJson::object();
        result->setProperty("meshCopies", static_cast<juce::int64>(counts.deepMeshCopies));
        result->setProperty("ownerCopies", static_cast<juce::int64>(counts.ownerEntriesCopied));
        result->setProperty("jsonWrites", static_cast<juce::int64>(counts.jsonWrites));
        result->setProperty("xmlWrites", static_cast<juce::int64>(counts.xmlWrites));
        result->setProperty("jsonReads", static_cast<juce::int64>(Mesh::getJsonReadCount()));
        result->setProperty("guideFills", static_cast<juce::int64>(guides.preparationCount()));
        result->setProperty("guideBakes", static_cast<juce::int64>(guides.waveformPreparationCount()));
        return PresetJson::toVar(result);
    }

    juce::var workDifference(const juce::var& before, const juce::var& after) {
        auto result = PresetJson::object();
        const auto& fields = before.getDynamicObject()->getProperties();
        for (int index = 0; index < fields.size(); ++index) {
            const auto key = fields.getName(index);
            result->setProperty(key, static_cast<juce::int64>(PresetJson::property(after, key))
                    - static_cast<juce::int64>(fields.getValueAt(index)));
        }
        return PresetJson::toVar(result);
    }

    RouteRecorder::RouteRecorder(SynthAudioSource& source) : source(source) {
    }

    void RouteRecorder::deliver(float value, int voice, int output, int dimension) {
        REQUIRE(count < static_cast<int>(events.size()));
        events[static_cast<size_t>(count++)] = { phase, value, voice, output, dimension };
        source.deliver(value, voice, output, dimension);
    }

    void RouteRecorder::clear() {
        count = 0;
        phase = -1;
    }

    juce::var RouteRecorder::writeJSON() const {
        juce::Array<juce::var> result;
        for (int index = 0; index < count; ++index) {
            const auto& event = events[static_cast<size_t>(index)];
            auto item = PresetJson::object();
            item->setProperty("phase", event.phase);
            item->setProperty("value", floatState(event.value));
            item->setProperty("voice", event.voice);
            item->setProperty("output", event.output);
            item->setProperty("dimension", event.dimension);
            result.add(PresetJson::toVar(item));
        }
        return juce::var(result);
    }

    PositionReads::PositionReads(MorphPositioner& delegate) : delegate(delegate) {
    }

    MorphPosition PositionReads::getMorphPosition() {
        positions.fetch_add(1, std::memory_order_relaxed);
        return delegate.getMorphPosition();
    }

    MorphPosition PositionReads::getOffsetPosition(bool withDepths) {
        offsets.fetch_add(1, std::memory_order_relaxed);
        return delegate.getOffsetPosition(withDepths);
    }

    int PositionReads::getPrimaryDimension() {
        other.fetch_add(1, std::memory_order_relaxed);
        return delegate.getPrimaryDimension();
    }

    bool PositionReads::usesLineDepthFor(int dimension) {
        other.fetch_add(1, std::memory_order_relaxed);
        return delegate.usesLineDepthFor(dimension);
    }

    float PositionReads::getDepth(int dimension) {
        other.fetch_add(1, std::memory_order_relaxed);
        return delegate.getDepth(dimension);
    }

    float PositionReads::getValue(int dimension) {
        other.fetch_add(1, std::memory_order_relaxed);
        return delegate.getValue(dimension);
    }

    float PositionReads::getYellow() {
        yellow.fetch_add(1, std::memory_order_relaxed);
        return delegate.getYellow();
    }

    float PositionReads::getRed() {
        other.fetch_add(1, std::memory_order_relaxed);
        return delegate.getRed();
    }

    float PositionReads::getBlue() {
        other.fetch_add(1, std::memory_order_relaxed);
        return delegate.getBlue();
    }

    float PositionReads::getDistortedTime(int channel) {
        other.fetch_add(1, std::memory_order_relaxed);
        return delegate.getDistortedTime(channel);
    }

    void PositionReads::clear() {
        positions.store(0, std::memory_order_relaxed);
        offsets.store(0, std::memory_order_relaxed);
        yellow.store(0, std::memory_order_relaxed);
        other.store(0, std::memory_order_relaxed);
    }

    juce::var PositionReads::writeJSON() const {
        auto result = PresetJson::object();
        result->setProperty("positions", positions.load(std::memory_order_relaxed));
        result->setProperty("offsets", offsets.load(std::memory_order_relaxed));
        result->setProperty("yellow", yellow.load(std::memory_order_relaxed));
        result->setProperty("other", other.load(std::memory_order_relaxed));
        return PresetJson::toVar(result);
    }
}
