#include <catch2/catch_test_macros.hpp>

#include "Project/MidiMerge.h"

namespace {

using namespace juce;
using namespace Daw;

var note(String id, int pitch, int velocity = 100, double beat = 0.) {
    return object({ { "eventId", id }, { "pitch", pitch }, { "velocity", velocity },
            { "beat", beat }, { "duration", .5 } });
}

var take(String id, String field, String side) {
    return object({ { "eventId", id }, { "field", field }, { "take", side } });
}

TEST_CASE("MIDI retrieval combines independent fields and preserves unrelated coincident notes", "[daw][transfer]") {
    const var base = Array<var> { note("a", 60), note("b", 60), note("gone", 65) };
    const var before = Array<var> { note("b", 60), note("a", 60, 96, 1.), note("gone", 65), note("local", 55) };
    const var source = Array<var> { note("a", 67), note("b", 62), note("new", 62) };
    const auto original = before.clone();
    auto proposal = MidiMerge::prepare(base, before, source,
            object({ { "eventIds", Array<var> { "a", "gone", "new" } } }));
    REQUIRE(proposal.unresolved == 0);
    REQUIRE(proposal.accepted.size() == 3);
    const var expected = Array<var> { note("b", 60), note("a", 67, 96, 1.), note("local", 55), note("new", 62) };
    REQUIRE(JSONUtils::deepEqual(var(proposal.notes), expected));
    REQUIRE(JSONUtils::deepEqual(before, original));
    REQUIRE(MidiMerge::prepare(base, expected, source, {}).accepted.size() == 1);
}

TEST_CASE("Divergent additions, deletions and same-field changes require explicit decisions", "[daw][transfer]") {
    const var base = Array<var> { note("a", 60), note("b", 60), note("c", 61) };
    const var current = Array<var> { note("a", 61, 80), note("b", 61), note("d", 65) };
    const var source = Array<var> { note("a", 62, 90, 2.), note("c", 64), note("d", 66) };
    const auto unresolved = MidiMerge::prepare(base, current, source, {});
    REQUIRE(unresolved.unresolved == 5);
    REQUIRE(unresolved.accepted.size() == 1);
    const auto choices = object({ { "resolutions", Array<var> {
        take("a", "pitch", "current"), take("a", "velocity", "incoming"), take("b", "note", "incoming"),
        take("c", "note", "incoming"), take("d", "note", "current") } } });
    const auto merged = MidiMerge::prepare(base, current, source, choices);
    REQUIRE(merged.unresolved == 0);
    REQUIRE(merged.accepted.size() == 4);
    const var expected = Array<var> { note("a", 61, 90, 2.), note("d", 65), note("c", 64) };
    REQUIRE(JSONUtils::deepEqual(var(merged.notes), expected));
    REQUIRE_THROWS_AS(MidiMerge::prepare(base, source, source, choices), String);
}

TEST_CASE("MIDI merge respects defaults and rejects ambiguous event selections", "[daw][transfer]") {
    auto implicit = note("a", 64);
    implicit.getDynamicObject()->removeProperty("velocity");
    const var source = Array<var> { implicit };
    const var base = Array<var> { note("a", 64) };
    const var local = Array<var> { note("a", 64, 70) };
    REQUIRE(MidiMerge::prepare(base, local, source, {}).accepted.isEmpty());
    REQUIRE(MidiMerge::prepare(local, local, source, {}).notes[0].hasProperty("velocity") == false);
    REQUIRE_THROWS_AS(MidiMerge::prepare(base, local, Array<var> { implicit, implicit }, {}), String);
    REQUIRE_THROWS_AS(MidiMerge::prepare(base, local, source, object({ { "eventIds", Array<var> { "missing" } } })), String);
    REQUIRE_THROWS_AS(MidiMerge::prepare(base, local, source, object({ { "eventIds", Array<var>() } })), String);
}

}
