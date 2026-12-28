#include <App/SingletonRepo.h>
#include <UI/MiscGraphics.h>
#include <UI/Presentation/HSliderPresentation.h>
#include <UI/Presentation/HSliderInput.h>
#include <Util/Arithmetic.h>
#include <Util/StringFunction.h>
#include <UI/IConsole.h>
#include <Obj/Color.h>

#include "HSlider.h"

#include <Definitions.h>

#include <utility>
#include <Util/Util.h>

#include "../CycleGraphicsUtils.h"
#include "../Panels/Console.h"

namespace {

HSliderPresentation::Input presentationInput(HSlider& slider, bool horizontal) {
    HSliderPresentation::Input input;
    input.width = slider.getWidth();
    input.height = slider.getHeight();
    input.horizontal = horizontal;
    input.value = slider.getValue();
    input.maximum = slider.getMaximum();

    return input;
}

}

HSlider::HSlider(SingletonRepo* repo, const String& name, String  message, bool horizontal) :
        Slider			(name)
    ,	SingletonAccessor(repo, name)
    ,	name			(name)
    ,	message			(std::move(message))
    ,	hztl			(horizontal)
    ,	usesRightClick	(false)
    ,	valueUpdater	(*this) {
    setMouseCursor(hztl ? MouseCursor::LeftRightResizeCursor : MouseCursor::UpDownResizeCursor);
    setTextBoxStyle(NoTextBox, true, 0, 0);
    setSliderStyle(hztl ? LinearHorizontal : LinearVertical);
    setWantsKeyboardFocus(false);

    colour = Color(1.f, 0.75f, 0.26f).toColour();
}

void HSlider::setColour(Colour c) {
    colour = c;
}

const String& HSlider::getName() {
    return name;
}

void HSlider::setName(const String& name) {
    this->name = name;
    repaint();
}

void HSlider::paintSecond(Graphics& g) {
    const Font& font = *getObj(MiscGraphics).getSilkscreen();
    auto input = presentationInput(*this, hztl);
    input.colour = colour;
    input.labelWidth = hztl ? int(Util::getStringWidth(font, name)) : 0;
    input.feedbackVisible = drawsValue;
    input.feedbackValue = currentValue;
    const auto pass = HSliderPresentation::secondPass(input);

    ColourGradient gradient;
    for (const auto& stop : pass.fill.stops) {
        gradient.addColour(stop.position, stop.colour);
    }
    gradient.isRadial = false;
    gradient.point1 = pass.fill.gradientStart;
    gradient.point2 = pass.fill.gradientEnd;
    g.setGradientFill(gradient);
    g.setOpacity(pass.fill.opacity);
    g.fillRect(pass.fill.bounds);

    g.setFont(font);
    g.setOpacity(1.f);
    g.setColour(pass.text.ink);
    {
        Graphics::ScopedSaveState saved(g);
        g.addTransform(AffineTransform::rotation(pass.text.rotationRadians)
                .translated(pass.text.baseline.x, pass.text.baseline.y));
        g.drawSingleLineText(name, 0, 0, Justification::left);
    }

    g.setColour(pass.border.ink);
    Path border;
    border.addRectangle(pass.border.bounds);
    g.strokePath(border, PathStrokeType(pass.border.thickness),
                 AffineTransform::translation(pass.border.translation.x, pass.border.translation.y));

    if (pass.feedback.visible) {
        g.setColour(pass.feedback.ink);
        g.fillRect(pass.feedback.bounds);
    }
}

void HSlider::paintFirst(Graphics& g) {
    auto input = presentationInput(*this, hztl);
    input.enabled = isEnabled();
    const auto pass = HSliderPresentation::firstPass(input);
    if (!pass.visible) {
        return;
    }

    getObj(CycleGraphicsUtils).fillBlackground(this, g);
    g.setColour(pass.scanlines.ink);
    for (int i = 0; i < pass.scanlines.count; ++i) {
        if (pass.scanlines.horizontal) {
            g.drawHorizontalLine(i * pass.scanlines.spacing, 0, pass.scanlines.length);
        } else {
            g.drawVerticalLine(i * pass.scanlines.spacing, 0, pass.scanlines.length);
        }
    }
}

int HSlider::getSliderPosition() {
    return HSliderPresentation::sliderPosition(presentationInput(*this, hztl));
}


void HSlider::paint(Graphics& g) {
    paintFirst(g);
    paintSecond(g);
}


void HSlider::mouseEnter(const MouseEvent& e) {
    Slider::mouseEnter(e);

    String valueText = consoleString.toString(getValue());
    getObj(Console).write(valueText + " - " + message, IConsole::DefaultPriority);
    getObj(Console).setMouseUsage(true, true, true, usesRightClick);
}


void HSlider::mouseMove(const MouseEvent& e) {
    Slider::mouseMove(e);

    String valueText = consoleString.toString(getValue());
    getObj(Console).write(valueText + " - " + message, IConsole::DefaultPriority);
}


void HSlider::mouseDown(const MouseEvent& e) {
    if (!e.mods.isRightButtonDown()) {
        Slider::mouseDown(e);
    }
}


void HSlider::mouseDrag(const MouseEvent& e) {
    if (!e.mods.isRightButtonDown()) {
        Slider::mouseDrag(e);
    }

    String valueText = consoleString.toString(getValue());
    getObj(Console).write(valueText + " - " + message, IConsole::DefaultPriority);
}

void HSlider::mouseWheelMove(const MouseEvent& e, const MouseWheelDetails& wheel) {
    if (!isEnabled() || !isScrollWheelEnabled()
            || (getSliderStyle() != LinearHorizontal && getSliderStyle() != LinearVertical)) {
        Slider::mouseWheelMove(e, wheel);
        return;
    }
    if (e.eventTime == lastMouseWheelTime) {
        return;
    }
    lastMouseWheelTime = e.eventTime;
    const auto range = getNormalisableRange();
    if (range.end <= range.start || e.mods.isAnyMouseButtonDown()) {
        return;
    }
    hideTextBox(false);
    const auto next = HSliderInput::wheelValue(getValue(), range, wheel.deltaX, wheel.deltaY, wheel.isReversed);
    if (next != getValue()) {
        ScopedDragNotification drag(*this);
        setValue(snapValue(next, notDragging), sendNotificationSync);
    }
}


void HSlider::setStringFunctions(const StringFunction& toString, const StringFunction& toConsole) {
    valueString = toString;
    consoleString = toConsole;
}

void HSlider::setStringFunction(const StringFunction& toString, const String& postString) {
    valueString = toString;
    consoleString = toString.withPostString(postString);
}


void HSlider::setCurrentValue(float value) {
    SliderFeedbackState::publish(value);
    valueUpdater.triggerAsyncUpdate();
}


void HSlider::repaintAndResetTimer() {
    repaint();
    stopTimer();
    startTimer(SliderFeedbackState::holdMilliseconds);
}


void HSlider::timerCallback() {
    SliderFeedbackState::expire();
    repaint();
}

