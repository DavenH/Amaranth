#pragma once

#include "HostParameters.h"
#include "CycleDsp/UnisonCore.h"

namespace Amaranth {

// Both instruments publish this exact VST3 contract. JUCE owns the parameters
// once the groups are added, so the bindings can outlive this list of handles.
struct CycleHostControls {
    static constexpr size_t utilityCount = 20;
    using Parameter = HostParameter;
    using Group = juce::AudioProcessorParameterGroup;

    explicit CycleHostControls(juce::AudioProcessor& processor) {
        auto morph = std::make_unique<Group>("morph", "Morph", " / ");
        blue = add(*morph, "morph.blue", "Morph Blue (Mod Wheel)", 0.f);
        processor.addParameterGroup(std::move(morph));

        auto modulation = std::make_unique<Group>("mod", "Modulation", " / ");
        for (size_t i = 0; i < utilities.size(); ++i) {
            const auto number = juce::String((int) i + 1).paddedLeft('0', 2);
            utilities[i] = add(*modulation, "mod.utility" + number, "Modulation Utility " + number, 0.f);
        }
        processor.addParameterGroup(std::move(modulation));

        auto voices = std::make_unique<Group>("unison", "Unison", " / ");
        width = add(*voices, "unison.detune", "Unison Detune", 0.5f,
                CycleDsp::maximumUnisonDetuneCents, "cents");
        pan = add(*voices, "unison.spread", "Unison Pan Spread", 1.f);
        phase = add(*voices, "unison.phase", "Unison Group Phase", 0.5f);
        jitter = add(*voices, "unison.jitter", "Unison Jitter", 0.5f);
        processor.addParameterGroup(std::move(voices));

        auto effects = std::make_unique<Group>("effects", "Effects", " / ");
        auto delay = std::make_unique<Group>("delay", "Delay", " / ");
        delayWet = add(*delay, "delay.wet", "Delay Wet", 0.5f);
        feedback = add(*delay, "delay.feedback", "Delay Feedback", 0.5f);
        spin = add(*delay, "delay.spin", "Delay Spin", 0.5f);
        effects->addChild(std::move(delay));
        auto reverb = std::make_unique<Group>("reverb", "Reverb", " / ");
        reverbWet = add(*reverb, "reverb.wet", "Reverb Wet", 0.4f);
        reverbWidth = add(*reverb, "reverb.width", "Reverb Width", 1.f);
        effects->addChild(std::move(reverb));
        processor.addParameterGroup(std::move(effects));
    }

    Parameter* blue {};
    std::array<Parameter*, utilityCount> utilities {};
    Parameter* width {};
    Parameter* pan {};
    Parameter* phase {};
    Parameter* jitter {};
    Parameter* delayWet {};
    Parameter* feedback {};
    Parameter* spin {};
    Parameter* reverbWet {};
    Parameter* reverbWidth {};

protected:
    Parameter* add(Group& group, const juce::String& id, const juce::String& name,
            float initial, float scale = 100.f, const juce::String& unit = "%") {
        auto target = std::make_unique<Parameter>(id, name, initial, scale, unit);
        all.push_back(target.get());
        group.addChild(std::move(target));
        return all.back();
    }

    std::vector<Parameter*> all;
};

}
