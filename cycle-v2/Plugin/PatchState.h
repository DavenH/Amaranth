#pragma once

#include "PatchControls.h"

namespace CycleV2::State {

constexpr auto provider = "com.amaranth.cycle2";
constexpr int schema = 1;

struct Error {
    String code;
    String message;
};

var object(std::initializer_list<NamedValueSet::NamedValue> fields);
var capture(const String& patch, const String& title, const Assignments&, const PluginParameters&);
Assignments readAssignments(const var& state);
var describe(const var& captured);
void validate(const var& state, PluginParameters&);
var compare(const var& before, const var& after);
var compose(const var& before, const var& after, const var& take);

}
