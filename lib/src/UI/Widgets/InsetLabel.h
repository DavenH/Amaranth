#pragma once

#include <utility>

#include <Util/Util.h>

#include "../Presentation/InsetLabelPresentation.h"
#include "../../App/SingletonAccessor.h"

class InsetLabel :
        public juce::Component
    ,   public SingletonAccessor {
public:
    InsetLabel(SingletonRepo* repo, juce::String name, float saturation = 0.f) :
            SingletonAccessor (repo, "InsetLabel")
        ,   style             (InsetLabelPresentation::defaultStyle())
        ,   name              (std::move(name))
        ,   font              (juce::FontOptions(InsetLabelPresentation::fontHeight, juce::Font::bold)) {
    }

    void setLabelTitle(const juce::String& name) {
        this->name = name;
    }

    void setOffsets(float a, float b) {
        style.offset = { a, b };
    }

    void setColorHSV(float saturation, float brightness) {
        style = InsetLabelPresentation::coloured(saturation, brightness, style.offset);
    }

    void paint(juce::Graphics& graphics) override {
        InsetLabelPresentation::paint(graphics, getLocalBounds(), name, style, font);
    }

    int getFullSize() {
        return int(Util::getStringWidth(font, name));
    }

private:
    InsetLabelPresentation::Style style;
    juce::String name;
    juce::Font font;
};
