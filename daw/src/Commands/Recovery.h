#pragma once

#include <optional>

#include <JuceHeader.h>

namespace Daw {

class ProjectHistory;
class Session;

class AutomaticRecovery {
public:
    ~AutomaticRecovery();

    juce::String poll(Session&, juce::uint32 now, bool interacting);
    void cancelPending();
    void protectedThrough(int revision);
    juce::var status() const;

private:
    struct Job;
    juce::Result capture(Session&);
    juce::Result complete();
    void enqueue(Session&, const juce::StringArray& unavailable);

    int protectedVersion = 0;
    int observedVersion = 0;
    juce::uint32 lastChange = 0;
    std::optional<juce::uint32> attempted;
    juce::String error;
    juce::String lineage;
    std::shared_ptr<ProjectHistory> writer;
    std::shared_ptr<Job> pending;
    std::unique_ptr<juce::ThreadPool> workers;
};

}
