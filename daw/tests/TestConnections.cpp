#include <catch2/catch_test_macros.hpp>

#include "Commands/Session.h"
#include "Project/Connection.h"

namespace {
using namespace Daw;
using namespace juce;

TEST_CASE("Channel links survive archives, reject feedback and reconnect on undo", "[connections]") {
    ScopedJuceInitialiser_GUI gui;
    Catalog catalog(File {});
    Session session(catalog);
    auto run = [&](var cmd) {
        auto result = session.dispatch(cmd);
        INFO(result["message"].toString());
        REQUIRE((bool) result["ok"]);
    };
    for (auto id : { "bass", "kit" }) {
        run(object({ { "type", "addTrack" }, { "trackId", id }, { "name", id } }));
    }
    run(object({ { "type", "addConnection" }, { "trackId", "bass" }, { "slotId", "duck" },
            { "connection", "duck" }, { "peerId", "kit" } }));
    auto slot = find(find(session.project(), "bass"), "duck");
    auto feedback = session.dispatch(object({ { "type", "addConnection" }, { "trackId", "kit" },
            { "connection", "link" }, { "peerId", "bass" } }));
    REQUIRE_FALSE((bool) feedback["ok"]);
    REQUIRE(effectSlots(find(session.project(), "kit")).empty());
    run(object({ { "type", "setConnection" }, { "trackId", "bass" }, { "slotId", "duck" }, { "amount", 5.5 } }));
    run(object({ { "type", "deleteTrack" }, { "trackId", "kit" } }));
    REQUIRE(Connection::label(slot) == "Missing");
    run(object({ { "type", "undo" } }));
    REQUIRE(Connection::label(slot) == "kit");
    run(object({ { "type", "addConnection" }, { "trackId", "bass" }, { "connection", "send" } }));
    TemporaryFile archive(".amr");
    REQUIRE(saveProject(session.project(), archive.getFile(), {}).wasOk());
    Tree restored;
    REQUIRE(readProject(archive.getFile(), restored).wasOk());
    auto bass = find(restored, "bass");
    REQUIRE(Connection::value(find(bass, "duck"), Connection::amount) == 5.5);
    REQUIRE(Connection::peer(bass.getChildWithProperty("connection", "send"))["name"].toString() == "Room");
    const auto send = find(session.project(), "bass").getChildWithProperty("connection", "send");
    const auto room = Connection::peer(send);
    run(object({ { "type", "deleteTrack" }, { "trackId", room["id"] } }));
    REQUIRE_FALSE(Connection::peer(send).isValid());
    run(object({ { "type", "setConnection" }, { "trackId", "bass" }, { "slotId", send["id"] }, { "createRoom", true } }));
    REQUIRE((bool) Connection::peer(send)["room"]);
    run(object({ { "type", "undo" } }));
    REQUIRE_FALSE(Connection::peer(send).isValid());
    run(object({ { "type", "undo" } }));
    REQUIRE(Connection::peer(send) == room);
}

}
