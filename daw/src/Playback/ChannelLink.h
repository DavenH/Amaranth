#pragma once

#include "Playback/Nodes.h"

namespace Daw {

class ChannelLink final : public InternalNode {
public:
    struct Reading {
        float input = 0;
        float gainDb = 0;
    };
    static_assert(std::atomic<Reading>::is_always_lock_free);

    ChannelLink(const Timeline& timeline, bool send);
    void configure(Tree slot, double rate, double tempo);
    void processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) override;
    std::atomic<bool> silent { false };
    std::atomic<Reading> meter { Reading {} };

private:
    const Timeline& clock;
    const bool send;
    float envelope = 0;
    int remaining = 0;
    std::atomic<float> rise { 1 }, fall { 1 }, curve { 1 }, depth { 0 };
    std::atomic<int> hold { 0 };
    std::atomic<bool> bypass { false };
};

class RoomReturn final : public InternalNode {
public:
    explicit RoomReturn(const Timeline& timeline);
    void prepareToPlay(double rate, int) override;
    void processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) override;

private:
    const Timeline& clock;
    juce::Reverb reverb;
};

}
