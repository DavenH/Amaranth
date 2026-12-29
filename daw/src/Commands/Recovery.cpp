#include "Commands/Session.h"
#include "Project/History.h"

namespace Daw {

using namespace juce;

struct AutomaticRecovery::Job {
    explicit Job(int current) : version(current) {}

    const int version;
    std::atomic<bool> cancelled { false };
    std::atomic<bool> finished { false };
    Result result = Result::ok();
};

AutomaticRecovery::~AutomaticRecovery() {
    if (workers) {
        workers->removeAllJobs(false, -1);
    }
}

void AutomaticRecovery::cancelPending() {
    if (pending) {
        pending->cancelled = true;
    }
}

void AutomaticRecovery::protectedThrough(int revision) {
    cancelPending();
    protectedVersion = revision;
    observedVersion = revision;
    attempted.reset();
    error.clear();
}

var AutomaticRecovery::status() const {
    const bool writing = pending && !pending->cancelled;
    return object({ { "writing", writing }, { "error", error }, { "protectedRevision", protectedVersion } });
}

Result AutomaticRecovery::complete() {
    const auto job = std::move(pending);
    if (job->cancelled) {
        return Result::ok();
    }
    if (job->result.wasOk()) {
        protectedVersion = job->version;
    }
    return job->result;
}

String AutomaticRecovery::poll(Session& session, uint32 now, bool interacting) {
    if (observedVersion != session.revision() || interacting) {
        observedVersion = session.revision();
        lastChange = now;
    }
    if (pending) {
        if (!pending->finished) {
            return {};
        }
        error = complete().getErrorMessage();
        return error;
    }

    const bool checkEditor = session.mayHavePluginEdits || !session.windows.empty();
    if (session.busy() || session.playRequested() || now - lastChange < 15000
            || (attempted && now - *attempted < 60000)
            || (protectedVersion == observedVersion && !checkEditor)) {
        return {};
    }
    attempted = now;
    error = capture(session).getErrorMessage();
    return error;
}

Result AutomaticRecovery::capture(Session& session) {
    auto& engine = session.audio();
    if (auto failure = engine.failedHelper(); failure.isNotEmpty()) {
        return Result::fail(failure);
    }
    StringArray unavailable;
    for (auto track : session.project()) {
        for (auto slot : track) {
            if (slot.hasProperty("plugin") && !engine.plugin(slot["id"])) {
                unavailable.add(slot["id"]);
            }
        }
    }
    engine.capture(session.project());
    if (auto failure = engine.failedHelper(); failure.isNotEmpty()) {
        return Result::fail(failure);
    }
    enqueue(session, unavailable);
    return Result::ok();
}

void AutomaticRecovery::enqueue(Session& session, const StringArray& unavailable) {
    auto capture = std::make_shared<RevisionStore::Capture>(session.project(), session.selection());
    if (!writer || lineage != capture->projectId) {
        lineage = capture->projectId;
        writer = std::make_shared<ProjectHistory>(session.historyDirectory(), lineage);
    }
    if (!workers) {
        workers = std::make_unique<ThreadPool>(1);
    }
    session.saveJournal(workers.get());
    pending = std::make_shared<Job>(observedVersion);
    // Only the writer accesses this history instance. Manual commands have their own generation.
    workers->addJob([job = pending, history = writer, capture, unavailable] {
        job->result = history->refresh();
        if (job->result.wasOk() && !job->cancelled) {
            job->result = history->writeRecovery(*capture, unavailable);
        }
        job->finished = true;
    });
}

}
