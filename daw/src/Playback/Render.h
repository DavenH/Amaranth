#pragma once

#include "Playback/Engine.h"

namespace Daw {

class Render final : private juce::Thread {
public:
    Render(Tree snapshot, const juce::var& options);
    ~Render() override;

    void begin(Catalog& catalog, juce::File launchDirectory = {}, int settleMilliseconds = 0);
    void cancel() { cancelled = true; }
    juce::var status() const;
    bool finished() const { return complete.load(); }

private:
    void run() override;
    juce::String write();
    juce::String isolate();

    juce::File directory;
    int settle = 0;

    Tree project;
    juce::File target;
    double start;
    double end;
    double tail;
    std::shared_ptr<Engine> engine;
    std::atomic<bool> complete { false };
    std::atomic<bool> cancelled { false };
    juce::var report;
    juce::String failure;
};

}
