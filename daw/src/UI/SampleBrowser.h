#pragma once

#include "Commands/Session.h"
#include "UI/AudioPreview.h"
#include "UI/Icons.h"
#include "UI/Palette.h"
#include "UI/SampleLibrary.h"

namespace Daw {

class SampleBrowser final :
        public juce::Component
    ,   private juce::ListBoxModel
    ,   private juce::Timer {
public:
    SampleBrowser(Session& session, const juce::File& settings);
    ~SampleBrowser() override;

    void setTarget(const juce::String& lane, Tree sample);
    void updateProject();
    void setTheme(const Theme& theme);
    void visibilityChanged() override;
    void resized() override;
    void paint(juce::Graphics& g) override;
    bool keyPressed(const juce::KeyPress& key) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void stop();
    bool auditioning() const { return cursorSeconds >= 0.; }
    void updateCursor(double displayTime);
    std::function<void()> auditionStarted;
    bool withPreview(const juce::File&, std::function<void(AudioAsset::Ptr)> apply);
    std::function<void(const juce::File&, juce::Range<int>)> insert;
    std::function<void()> close;
    std::function<void()> resetSample;

private:
    using Area = juce::Rectangle<int>;
    struct Search final : juce::TextEditor {
        Search();
        juce::Colour hint;
        void paint(juce::Graphics&) override;
        void paintOverChildren(juce::Graphics&) override;
    };
    struct Folders final : juce::ListBoxModel {
        explicit Folders(SampleBrowser& browser) : owner(browser) {}
        int getNumRows() override;
        void paintListBoxItem(int, juce::Graphics&, int, int, bool) override;
        void selectedRowsChanged(int row) override;
        juce::var getDragSourceDescription(const juce::SparseSet<int>&) override;
        SampleBrowser& owner;
    };
    struct Decode {
        std::atomic<bool> ready { false };
        AudioAsset::Ptr source;
        juce::String error;
        std::shared_ptr<const AudioAsset::Samples> output;
        double rate = 0.;
    };

    int getNumRows() override;
    void paintListBoxItem(int, juce::Graphics&, int, int, bool) override;
    void selectedRowsChanged(int row) override;
    void listBoxItemClicked(int row, const juce::MouseEvent&) override;
    void returnKeyPressed(int row) override;
    juce::var getDragSourceDescription(const juce::SparseSet<int>&) override;
    void timerCallback() override;
    void chooseFolder();
    void scan(const juce::File& folder);
    void filter(bool revealSample = false);
    void showResults();
    void updateScan();
    void select(int row, bool listen);
    void load(AudioAsset::Ptr existing = {});
    void play(int frame);
    void toggle();
    void updateButtons();
    void sendToSampler();
    juce::TextButton send { "Send to Inlay" };
    std::map<juce::String, Tree> destinations;
    int frameAt(int x) const;
    AudioAsset::Ptr source() const;
    void setCursorSeconds(double seconds);
    juce::Rectangle<float> cursorBounds() const;
    void paintPreview(juce::Graphics& g);
    void paintFooter(juce::Graphics& g);
    enum class Shortcuts { Results, Folders, Search };
    Shortcuts shortcuts = Shortcuts::Results;

    Session& session;
    SampleLibrary library;
    Theme palette;
    Folders folders { *this };
    juce::ListBox locations { "Sample folders", &folders };
    juce::ListBox results { "Sample results", this };
    Search search;
    juce::TextButton choose { "Choose folder..." }, rescan { "Refresh" }, dismiss { "Close" };
    juce::TextButton star { "Favorite" }, automatic { "Auto play" }, add { "Insert" };
    juce::String targetLane;
    juce::TextButton restore { "Restore default" };
    IconButton listen { Icon::Play };
    juce::Slider level;
    std::unique_ptr<juce::FileChooser> chooser;
    Area sidebar, centre, inspector, waveform;
    juce::File selected;
    juce::Range<int> region;
    juce::String error;
    int anchor = -1;
    double cursorSeconds = -1.;
    bool filtering = false;
    bool locateAfterScan = false;
    bool playResult = false;
    std::function<void(AudioAsset::Ptr)> pendingInsert;
    bool cancelled = false;
    int scanned = 0;
    int pendingFrame = -1;
    bool published = false;
    std::shared_ptr<Decode> decoded;
    AudioPreview preview;
    juce::ThreadPool decoder { 1 };
};

}
