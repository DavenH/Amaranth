#pragma once

#include <App/SingletonAccessor.h>
#include <UI/Presentation/SliderFeedbackState.h>
#include <Util/StringFunction.h>

#include "JuceHeader.h"

class SingletonRepo;

class HSlider :
        public Slider
    ,	public Timer
    ,	public SingletonAccessor
    ,   protected SliderFeedbackState {
public:
    HSlider(SingletonRepo* repo, const String& name, String message, bool horizontal = true);

    ~HSlider() override = default;

    const String& getName() override;
    int getSliderPosition();
    void paintFirst(Graphics& g);
    void paintSecond(Graphics& g);
    void repaintAndResetTimer();
    void setColour(Colour c);
    void setCurrentValue(float value);
    void setName(const String& name) override;
    void timerCallback() override;

    void paint(Graphics& g) override;
    void mouseEnter(const MouseEvent& e) override;

    void mouseMove(const MouseEvent& e) override;
    void mouseDown(const MouseEvent& e) override;
    void mouseDrag(const MouseEvent& e) override;
    void mouseWheelMove(const MouseEvent& e, const MouseWheelDetails& wheel) override;

    void setStringFunction(const StringFunction& toBoth, const String& postString = {});
    void setStringFunctions(const StringFunction& toString,
                            const StringFunction& toConsole);

    class ValueAsyncUpdater : public AsyncUpdater {
    public:
        explicit ValueAsyncUpdater(HSlider& slider) : slider(slider) {}

        void handleAsyncUpdate() override {
            slider.repaintAndResetTimer();
        }

    private:
        HSlider& slider;
    };

    int id;
    String name, message;
    Colour colour;

    StringFunction consoleString, valueString;

protected:
    using SliderFeedbackState::currentValue;
    using SliderFeedbackState::drawsValue;

    bool hztl;
    bool usesRightClick;

    Time lastMouseWheelTime;
    ValueAsyncUpdater valueUpdater;

    JUCE_LEAK_DETECTOR(HSlider)
};
