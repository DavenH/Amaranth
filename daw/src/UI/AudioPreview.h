#pragma once

#include "Project/AudioAsset.h"

namespace Daw {

class AudioPreview {
public:
    enum class Style { Sample, FoldClip, MesaClip };
    static Style clipStyle(bool mesa) { return mesa ? Style::MesaClip : Style::FoldClip; }

    void refresh(Tree project);
    void setSource(AudioAsset::Ptr source);
    void paint(juce::Graphics& g, AudioAsset::Ptr asset, juce::Rectangle<int> area, juce::Colour tint,
            double offset, double framesPerPoint, float gain, Style style = Style::Sample);
    void beginPaint() { previousPaint = serial; }
    juce::Rectangle<int> row(Tree clip, juce::Rectangle<int> track) const;
    void paint(juce::Graphics& g, Tree clip, juce::Rectangle<int> area, juce::Colour tint,
            double offset, double framesPerPoint, Style style);
    bool updated();
    void zooming();

private:
    struct Band {
        int index;
        int count;
    };

    struct Peaks {
        void build(AudioAsset::Ptr source);
        std::vector<juce::Range<float>> ranges;
        std::atomic<bool> ready { false };
    };

    struct Tile {
        juce::Image mask;
        juce::Image detail;
        juce::Image coloured;
        juce::Colour colour;
        Style style = Style::Sample;
        bool refined = false;
        juce::uint64 used = 0;
        std::atomic<bool> ready { false };
        bool requested = false;

        const juce::Image& image(juce::Colour tint, Style requestedStyle);
    };

    using Key = std::tuple<juce::Uuid, double, int, int, float>;
    std::shared_ptr<Peaks> prepare(AudioAsset::Ptr source);
    void partition(Tree track);
    std::shared_ptr<Tile> tile(const Key& key, AudioAsset::Ptr asset, bool detailed);
    static juce::Image raster(const Key& key, AudioAsset::Ptr asset, const Peaks* peaks);

    std::map<juce::String, Band> bands;
    std::map<juce::Uuid, std::shared_ptr<Peaks>> summaries;
    std::map<Key, std::shared_ptr<Tile>> tiles;
    juce::uint64 previousPaint = 0;
    juce::uint64 serial = 0;
    double refineAt = 0;
    std::atomic<bool> changed { false };
    juce::ThreadPool workers { 1 };
};

}
