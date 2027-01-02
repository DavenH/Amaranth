#include <Midi/CanvasChromePalette.h>

#include "ImpulseLoadDialog.h"

namespace Effects {

namespace Chrome = Amaranth::CanvasChromePalette;
static const Colour accent(0xff8ecac2);

ImpulseLoadDialog::Choice::Choice(String title, bool fit, ImpulseLoadDialog& dialog) :
        Button(title)
    ,   fitted(fit)
    ,   owner(dialog) {
    setComponentID(fit ? "loadModel" : "loadDirect");
    setRadioGroupId(1);
    setClickingTogglesState(true);
    setMouseCursor(MouseCursor::PointingHandCursor);
}

void ImpulseLoadDialog::Choice::paintButton(Graphics& g, bool over, bool down) {
    const bool selected = getToggleState();
    auto bounds = getLocalBounds().toFloat().reduced(0.75f);
    g.setColour(selected ? Colour(0xff1b3033) : Colour(0xff151b22));
    g.fillRoundedRectangle(bounds, 6);
    g.setColour(hasKeyboardFocus(false) ? Colour(0xff83baff)
            : selected || over || down ? accent : Colour(0xff465464));
    g.drawRoundedRectangle(bounds, 6, selected ? 1.5f : 1.f);
    g.drawEllipse(15, 16, 12, 12, 1.3f);
    if (selected) {
        g.fillEllipse(18, 19, 6, 6);
    }
    g.setFont(FontOptions(15.f, Font::bold));
    g.setColour(isEnabled() ? Chrome::text : Chrome::mutedText);
    g.drawText(getButtonText(), 36, 9, getWidth() - 46, 26, Justification::centredLeft);
    const auto area = bounds.reduced(14, 0).withY(41).withHeight(99);
    g.setColour(Chrome::surface);
    g.fillRect(area);
    Plot { g, area, area }.grid(16, 8, 4, 4);
    if (owner.candidate.imported) {
        Graphics::ScopedSaveState clip(g);
        g.reduceClipRegion(area.getSmallestIntegerContainer());
        drawImpulseSamples(g, area, owner.candidate.imported->audio, owner.samples,
                Colour(0xffff9eb3).withAlpha(fitted ? 0.45f : 0.85f));
        if (fitted && owner.candidate.modelled) {
            drawImpulseSamples(g, area, owner.preview, owner.preview.getNumSamples(), Chrome::text);
            for (const auto& point : owner.candidate.body) {
                Plot::intercept(g, { area.getX() + point.x * area.getWidth(),
                        area.getCentreY() - point.y * area.getHeight() * 0.5f }, Colour(0xffffaa64));
            }
        }
    }
    g.setColour(Colour(0xff35404b));
    g.drawRoundedRectangle(area, 3, 1);
    g.setFont(FontOptions(14.f));
    g.setColour(Colour(0xffb3c0d0));
    const String description = !fitted ? "Keep the recorded waveform. You can still edit its gain envelope."
            : owner.candidate.imported && !isEnabled() ? "No curve could be fitted in this interval."
            : "Fit editable points to the recording. The curve approximates the original.";
    g.drawFittedText(description, 14, 147, getWidth() - 28, 42, Justification::centredLeft, 2, 1.f);
}

ImpulseLoadDialog::ImpulseLoadDialog(Processor& owner) : effect(owner) {
    setComponentID("irLoadDialog");
    setWantsKeyboardFocus(true);
    setFocusContainerType(FocusContainerType::keyboardFocusContainer);
    addAndMakeVisible(direct);
    addAndMakeVisible(model);
    addAndMakeVisible(cancel);
    addAndMakeVisible(confirm);
    cancel.setComponentID("cancelIR");
    cancel.setColour(TextButton::buttonColourId, Colour(0xff293441));
    confirm.setComponentID("confirmIR");
    confirm.setColour(TextButton::buttonColourId, accent);
    confirm.setColour(TextButton::textColourOffId, Chrome::surface);
    cancel.onClick = [this] { close(false); };
    confirm.onClick = [this] { close(true); };
}

Rectangle<int> ImpulseLoadDialog::panel() const {
    return getLocalBounds().withSizeKeepingCentre(548, 362);
}

void ImpulseLoadDialog::resized() {
    const auto box = panel();
    direct.setBounds(box.getX() + 21, box.getY() + 83, 247, 201);
    model.setBounds(box.getRight() - 268, direct.getY(), 247, 201);
    confirm.setBounds(box.getRight() - 104, box.getBottom() - 44, 83, 30);
    cancel.setBounds(confirm.getX() - 87, confirm.getY(), 78, 30);
}

void ImpulseLoadDialog::paint(Graphics& g) {
    g.fillAll(Colour(0xb3080c11));
    const auto box = panel();
    g.setColour(Colour(0xff1c242e));
    g.fillRoundedRectangle(box.toFloat(), 10);
    g.setColour(Colour(0xff536173));
    g.drawRoundedRectangle(box.toFloat().reduced(0.5f), 10, 1);
    g.setColour(Colour(0xff35404b));
    g.drawHorizontalLine(box.getBottom() - 58, (float) box.getX(), (float) box.getRight());
    auto title = box.reduced(21, 16);
    g.setColour(Chrome::text);
    g.setFont(FontOptions(19.f, Font::bold));
    g.drawText("Load impulse response", title.removeFromTop(30), Justification::centredLeft);
    auto info = title.removeFromTop(27);
    String details = "Reading audio and fitting curve...";
    if (const auto& ir = candidate.imported) {
        const int count = ir->audio.getNumSamples();
        const auto rate = String(ir->rate / 1000, 2).trimCharactersAtEnd("0").trimCharactersAtEnd(".");
        details = String::fromUTF8("Mono  ·  ") + rate + " kHz     " + (count > samples
                ? "First " + String(samples) + " of " + String(count) + " samples"
                : String(count) + " samples" + (count < samples ? " padded to " + String(samples) : String()));
    } else if (!loading.valid()) {
        details = "Choose a non-silent audio file.";
    }
    g.setFont(FontOptions(15.f, Font::bold));
    const auto name = source.getFileName();
    const int width = jmin(190, GlyphArrangement::getStringWidthInt(g.getCurrentFont(), name) + 12);
    g.drawText(name, info.removeFromLeft(width).withTrimmedRight(8), Justification::centredLeft);
    g.setColour(Chrome::mutedText);
    g.setFont(FontOptions(14.f));
    g.drawText(details, info, Justification::centredLeft);
}

void ImpulseLoadDialog::open(const File& file) {
    if (isVisible()) {
        return;
    }
    source = file;
    setBounds(getParentComponent()->getLocalBounds());
    setVisible(true);
    toFront(false);
    grabKeyboardFocus();
    direct.setToggleState(true, dontSendNotification);
    prepare();
}

int ImpulseLoadDialog::length() const {
    return DistortionModel::samples((int) effect.state.getRawParameterValue("length")->load());
}

void ImpulseLoadDialog::prepare() {
    candidate = {};
    samples = length();
    direct.setEnabled(false);
    model.setEnabled(false);
    confirm.setEnabled(false);
    loading = std::async(std::launch::async, [file = source, count = samples] {
        DistortionModel result;
        if (result.importFile(file)) {
            result.fit(count);
        }
        return result;
    });
    startTimerHz(30);
    repaint();
}

void ImpulseLoadDialog::timerCallback() {
    if (loading.valid()) {
        if (loading.wait_for(std::chrono::seconds(0)) != std::future_status::ready) {
            return;
        }
        candidate = loading.get();
        if (candidate.modelled) {
            preview.setSize(1, 513);
            candidate.bodyPreview(Buffer<float>(preview));
        } else {
            direct.setToggleState(true, dontSendNotification);
        }
        direct.setEnabled(candidate.imported != nullptr);
        model.setEnabled(candidate.modelled);
        confirm.setEnabled(direct.isEnabled());
        repaint();
    }
    if (length() != samples) {
        prepare();
    }
}

void ImpulseLoadDialog::close(bool apply) {
    if (apply && (!confirm.isEnabled() || length() != samples)) {
        return;
    }
    stopTimer();
    setVisible(false);
    if (apply) {
        candidate.modelled = model.getToggleState();
        onLoad(std::move(candidate));
    }
    candidate = {};
    onClose();
}

bool ImpulseLoadDialog::keyPressed(const KeyPress& key) {
    if (key == KeyPress::escapeKey || key == KeyPress::returnKey) {
        close(key == KeyPress::returnKey);
        return true;
    }
    if (key == KeyPress::leftKey || key == KeyPress::rightKey) {
        auto& choice = key == KeyPress::leftKey ? direct : model;
        if (choice.isEnabled()) {
            choice.setToggleState(true, sendNotificationSync);
            choice.grabKeyboardFocus();
        }
        return true;
    }
    return false;
}

void ImpulseLoadDialog::mouseDown(const MouseEvent& e) {
    if (!panel().contains(e.getPosition())) {
        close(false);
    }
}

}
