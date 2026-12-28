#include "ConsoleState.h"

const ConsoleState::Snapshot& ConsoleState::snapshot() const {
    return current;
}

ConsoleState::Transition ConsoleState::write(const juce::String& text, int priority) {
    if (current.priority > priority) {
        current.priority = priority;
    } else if (current.priority != priority) {
        return {};
    }

    current.text = text;
    activeMessage = true;
    firstCallback = true;
    current.opacity = 1.f;
    return { true, 3000, true, priority <= 3 };
}

ConsoleState::Transition ConsoleState::tick(const Metadata& metadata) {
    return tick([&metadata] {
        return metadata;
    });
}

ConsoleState::Transition ConsoleState::tick(const MetadataProvider& metadata) {
    int timerMs = 0;

    if (firstCallback) {
        timerMs = 40;
        firstCallback = false;
        fading = true;
        current.opacity = 1.f;
    } else if (fading) {
        current.opacity *= 0.6f;

        if (current.opacity < 0.1f) {
            fading = false;
        }
    } else {
        applyIdleMetadata(metadata());
    }

    return { true, timerMs, true, false };
}

ConsoleState::Transition ConsoleState::reset(const Metadata& metadata) {
    return reset([&metadata] {
        return metadata;
    });
}

ConsoleState::Transition ConsoleState::reset(const MetadataProvider& metadata) {
    if (current.priority > IConsole::DefaultPriority) {
        return {};
    }

    applyMetadata(metadata());
    current.usage = MouseUsage(false, false, false, false);
    return write({}, IConsole::DefaultPriority);
}

ConsoleState::Transition ConsoleState::refreshIdleMetadata(const Metadata& metadata) {
    if (activeMessage) {
        return {};
    }

    applyIdleMetadata(metadata);
    return { true, 0, true, false };
}

void ConsoleState::applyMetadata(const Metadata& metadata) {
    current.text = metadata.name;
    current.keys = "by " + metadata.author;
}

void ConsoleState::applyIdleMetadata(const Metadata& metadata) {
    applyMetadata(metadata);
    current.priority = 10;
    current.opacity = 1.f;
    activeMessage = false;
}

void ConsoleState::setKeys(const juce::String& keys) {
    current.keys = keys;
}

void ConsoleState::setMouseUsage(const MouseUsage& usage) {
    current.usage = usage;
}
