#pragma once

#include <JuceHeader.h>

namespace CycleV2::State {

using namespace juce;

constexpr auto provider = "com.amaranth.cycle2";
constexpr int schema = 1;

struct Error {
    String code;
    String message;
};

var object(std::initializer_list<NamedValueSet::NamedValue> fields);
var parameterChange(const String& node, const String& field, const var& before, const var& after);
var compareGraph(const var& before, const var& after);
var compare(const var& before, const var& after);
var compose(const var& before, const var& after, const var& take);

}
