#include <charconv>

#include "Graph/DocumentReport.h"
#include "Graph/GraphSerializer.h"
#include "Graph/PatchDiff.h"

namespace CycleV2::State {

namespace {

uint64_t number(const var& field) {
    uint64_t result {};
    auto text = field.toString();
    auto* first = text.toRawUTF8();
    auto* end = first + text.getNumBytesAsUTF8();
    auto parsed = std::from_chars(first, end, result);
    if (!field.isString() || parsed.ec != std::errc() || parsed.ptr != end || text != String(result)) {
        throw Error { "invalidRequest", "Expected a decimal string identifier" };
    }
    return result;
}

var row(const DocumentHistory& history, uint64_t seq) {
    const auto event = history.event(seq);
    auto changes = history.changes(seq);
    String label = "Document edit";
    if (event.operation == "replace") {
        label = "Replace document";
    } else if (changes.size() > 0) {
        label = changes[0]["label"].toString();
    }
    if (event.original) {
        label = (event.operation == "undo" ? "Undo " : "Redo ") + label;
    }
    auto result = object({ { "seq", String(seq) }, { "operation", event.operation },
            { "before", String(event.before) }, { "after", String(event.after) },
            { "created", event.created }, { "label", label }, { "changes", changes } });
    if (event.original) {
        result.getDynamicObject()->setProperty("of", String(event.original));
    }
    return result;
}

var page(const DocumentHistory& history, const var& input) {
    auto limit = input.getProperty("limit", 50);
    auto cursor = input.hasProperty("after") ? number(input["after"]) : history.oldestCursor();
    auto through = input.hasProperty("through") ? number(input["through"]) : history.sequence();
    if (!limit.isInt() || (int) limit < 1 || (int) limit > 200 || through > history.sequence()) {
        throw Error { "invalidRequest", "Invalid limit or high-water mark" };
    }
    if (cursor < history.oldestCursor()) {
        throw Error { "cursorExpired", "Read a fresh baseline" };
    }
    if (cursor > through) {
        throw Error { "invalidRequest", "Cursor exceeds high-water mark" };
    }

    Array<var> events;
    while (cursor < through && events.size() < (int) limit) {
        events.add(row(history, ++cursor));
    }
    auto head = through == history.sequence() ? history.head() : history.event(through + 1).before;
    return object({ { "through", String(through) }, { "head", String(head) }, { "next", String(cursor) },
            { "hasMore", cursor < through }, { "events", std::move(events) }, { "oversized", history.oversized() } });
}

var report(const DocumentHistory& history, const String& method, const var& input) {
    const bool poll = method == "readDocumentEdits";
    if (input.hasProperty("epoch")) {
        if (!input["epoch"].isString()) {
            throw Error { "invalidRequest", "Expected an epoch string" };
        }
        if (input["epoch"].toString() != history.epoch()) {
            throw Error { "epochMismatch", "The document has been replaced" };
        }
    } else if (!poll || input.hasProperty("after") || input.hasProperty("through")) {
        throw Error { "invalidRequest", "Expected a document epoch" };
    }
    if (poll) {
        return page(history, input);
    }
    if (method == "compareDocumentEdits") {
        return object({ { "changes", history.compare(number(input["before"]), number(input["after"])) } });
    }
    auto point = number(input["point"]);
    auto document = history.describe(point);
    if (!document) {
        throw Error { "unknownPoint", "Document point is no longer available" };
    }
    return object({ { "provider", provider }, { "documentSchema", GraphSerializer::currentFormatVersion },
            { "point", String(point) }, { "document", document->writeJSON() } });
}

}

var documentPosition(const DocumentHistory& history) {
    return object({ { "epoch", history.epoch() }, { "point", String(history.head()) },
            { "seq", String(history.sequence()) } });
}

var documentReport(const DocumentHistory& history, const String& method, const var& input) {
    var result;
    try {
        result = report(history, method, input);
    } catch (const Error& error) {
        result = object({ { "error", object({ { "code", error.code }, { "message", error.message } }) },
                { "head", String(history.head()) } });
    }
    auto* response = result.getDynamicObject();
    response->setProperty("api", 1);
    response->setProperty("ok", !result.hasProperty("error"));
    response->setProperty("epoch", history.epoch());
    response->setProperty("oldestCursor", String(history.oldestCursor()));
    return result;
}

}
