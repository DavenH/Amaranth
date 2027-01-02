#pragma once

#include <future>

#include "DistortionModel.h"

namespace Effects {

void drawImpulseSamples(Graphics&, Rectangle<float>, const AudioBuffer<float>&, int length, Colour);

class ImpulseLoadDialog final : public Component, private Timer {
public:
    explicit ImpulseLoadDialog(Processor& owner);
    void open(const File& file);
    std::function<void(DistortionModel)> onLoad;
    std::function<void()> onClose;

private:
    class Choice final : public Button {
    public:
        Choice(String title, bool fit, ImpulseLoadDialog& dialog);
        void paintButton(Graphics&, bool, bool) override;
        bool keyPressed(const KeyPress& key) override { return owner.keyPressed(key); }

    private:
        const bool fitted;
        ImpulseLoadDialog& owner;
    };

    void paint(Graphics&) override;
    void resized() override;
    void mouseDown(const MouseEvent&) override;
    bool keyPressed(const KeyPress&) override;
    void timerCallback() override;
    Rectangle<int> panel() const;
    int length() const;
    void prepare();
    void close(bool apply);

    Processor& effect;
    Choice direct { "Use samples directly", false, *this };
    Choice model { "Model as a curve", true, *this };
    TextButton cancel { "Cancel" };
    TextButton confirm { "Load IR" };
    File source;
    int samples {};
    DistortionModel candidate;
    AudioBuffer<float> preview;
    std::future<DistortionModel> loading;
};

}
