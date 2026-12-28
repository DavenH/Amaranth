#include <UI/Presentation/KnobPresentation.h>
#include <Util/Util.h>

#include "Knob.h"

#include "../IConsole.h"
#include "../MiscGraphics.h"
#include "../../App/SingletonRepo.h"
#include "../../Definitions.h"

namespace {

ColourGradient gradientFor(const KnobPresentation::RadialGradient& spec) {
    return { spec.inner, spec.centre.x, spec.centre.y, spec.outer, spec.edge.x, spec.edge.y, true };
}

}

Knob::Knob(SingletonRepo* repo) :
        Slider(String())
    ,   SingletonAccessor(repo, "Knob")
{
    setDefaults();

    defaultValue = 0.5f;
    id = 0;
    hint = String();

    setValue(defaultValue, dontSendNotification);
    setWantsKeyboardFocus(false);
}

Knob::Knob(SingletonRepo* repo, int id, String hint, float defaultValue) :
        Slider(hint)
    ,   SingletonAccessor(repo, "Knob")
    ,   id(id)
    ,   hint(hint)
    ,   defaultValue(defaultValue) {
    setDefaults();
    setValue(defaultValue, dontSendNotification);
}

Knob::Knob(SingletonRepo* repo, float defaultValue) :
        Slider(String())
    ,   defaultValue(defaultValue)
    ,   SingletonAccessor(repo, "Knob") {
    setDefaults();

    id = 0;
    hint = String();

    setValue(defaultValue, dontSendNotification);
}

void Knob::setDefaults() {
    setSliderStyle(RotaryVerticalDrag);
    setMouseDragSensitivity(KnobPresentation::dragSensitivity);
    setTextBoxStyle(NoTextBox, true, 0, 0);

    theta           = 1.2f;
    r1              = 0.6f;
    r2              = 0.3f;
    expandedSize    = 28;
    collapsedSize   = 24;
    drawValueText   = true;
    consoleString.withPrecision(2);

    setRange(0, 1);

    colour = Colour::greyLevel(0.65f);
    font = getObj(MiscGraphics).getSilkscreen();
    glow.setGlowProperties(3, Colours::black.withAlpha(0.4f));
}

void Knob::setStringFunctions(const StringFunction& toString,
                              const StringFunction& toConsole) {
    valueString  = toString;
    consoleString = toConsole;
}

void Knob::paint(Graphics& g) {
    KnobPresentation::Input input;
    input.width = getWidth();
    input.height = getHeight();
    input.value = getValue();
    input.gapAngle = theta;
    input.radii = { r1, r2 };
    input.colour = colour;
    const auto pass = KnobPresentation::calculate(input);
    glow.setGlowProperties(pass.glow.radius, pass.glow.colour);

    Image positive(Image::ARGB, getWidth(), getHeight(), true);
    Graphics temp(positive);
    temp.setGradientFill(gradientFor(pass.darkGradient));
    temp.fillPath(pass.band);
    glow.applyEffect(positive, temp, 1.f, 1.f);

    g.drawImageAt(positive, 0, 0);
    g.setGradientFill(gradientFor(pass.lightGradient));
    g.fillPath(pass.light);
    g.setOpacity(1.0f);
    g.setColour(pass.divider.ink);
    g.fillPath(pass.divider.shape);

    if (drawValueText) {
        String text = getDisplayText();
        if (font.isNull()) {
            font = getObj(MiscGraphics).getSilkscreen();
        }

        if (font.isNull()) {
            return;
        }

        g.setFont(*font);

        int width = Util::getStringWidth(*font, text);
        const auto textSpec = KnobPresentation::textForBounds(getWidth(), getHeight(), width);
        g.setColour(textSpec.ink);
        g.drawSingleLineText(text, textSpec.baseline.x, textSpec.baseline.y);
    }
}

String Knob::getDisplayText() {
    return valueString.toString(getValue());
}

void Knob::mouseEnter(const MouseEvent& e) {
    setMouseCursor(MouseCursor::UpDownResizeCursor);

    String consoleStr = consoleString.toString(getValue());
    if(hint.isNotEmpty()) {
        consoleStr = consoleStr + " - " + hint;
    }

    repo->getConsole().write(consoleStr);
    repo->getConsole().setMouseUsage(true, true, true, false);
}

void Knob::mouseDrag(const MouseEvent& e) {
    String consoleStr = consoleString.toString(getValue());
    repo->getConsole().write(consoleStr);
    Slider::mouseDrag(e);
}

void Knob::mouseDown(const MouseEvent& e) {
    if (e.mods.isMiddleButtonDown()) {
        setValue(defaultValue);
    } else {
        Slider::mouseDown(e);
    }
}

void Knob::mouseUp(const MouseEvent& e) {
    Slider::mouseUp(e);
}

Rectangle<int> Knob::getBoundsInParentDelegate() const {
    int size = isCurrentCollapsed ? getCollapsedSize() : getExpandedSize();
    return {getX(), getY(), size, size};
}

void Knob::setStringFunction(const StringFunction& toBoth) {
    setStringFunctions(toBoth, toBoth);
}

void Knob::resized() {
    const auto radii = KnobPresentation::resizedFactors(getWidth(), getHeight());
    r1 = radii.inner;
    r2 = radii.band;
}
