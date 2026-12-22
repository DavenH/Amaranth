#pragma once

#include <JuceHeader.h>

#include <functional>

namespace Amaranth {

class SessionTransport {
public:
    using CommandHandler = std::function<juce::var(const juce::var&)>;

    explicit SessionTransport(CommandHandler commandHandler);
    ~SessionTransport();

    bool start(const juce::String& socketPath, juce::String& message);
    bool isRunning() const;

private:
    class Server;

    CommandHandler handleCommand;
    std::unique_ptr<Server> server;

    static juce::var handleRequest(const juce::var& request, const CommandHandler& handler);
};

}
