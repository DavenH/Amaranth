#include <algorithm>
#include <cmath>

#include "Graph/PresetPresentation.h"

namespace CycleV2 {

namespace {

constexpr int kPresentationVersion = 1;
constexpr int kMaximumPreviewWidth = 1024;
constexpr int kMaximumPreviewHeight = 1024;
constexpr size_t kMaximumPreviewBytes = 512 * 1024;

std::optional<double> sequenceNumber(const juce::var& value, double minimum, double maximum, bool whole = false) {
    if (!value.isInt() && !value.isInt64() && !value.isDouble()) {
        return std::nullopt;
    }
    const double number = (double) value;
    if (!std::isfinite(number) || number < minimum || number > maximum
            || (whole && std::floor(number) != number)) {
        return std::nullopt;
    }
    return number;
}

std::optional<PresetMidiSequence> readSequence(const juce::var& value) {
    const auto* object = value.getDynamicObject();
    if (object == nullptr) {
        return std::nullopt;
    }
    const auto durationValue = sequenceNumber(object->getProperty("durationSeconds"),
            0.0, PresetMidiSequence::maximumDurationSeconds);
    if (!durationValue.has_value() || *durationValue <= 0.0) {
        return std::nullopt;
    }
    const double duration = *durationValue;
    PresetMidiSequence sequence;
    sequence.durationSeconds = duration;
    if (object->hasProperty("tempoBpm")) {
        const auto tempo = sequenceNumber(object->getProperty("tempoBpm"),
                PresetMidiSequence::minimumTempoBpm, PresetMidiSequence::maximumTempoBpm);
        if (!tempo.has_value()) {
            return std::nullopt;
        }
        sequence.tempoBpm = *tempo;
    }
    const juce::var notesValue = object->getProperty("notes");
    const juce::var controlsValue = object->getProperty("controls");
    const auto* notes = notesValue.getArray();
    const auto* controls = controlsValue.getArray();
    if ((object->hasProperty("notes") && notes == nullptr)
            || (object->hasProperty("controls") && controls == nullptr)
            || !PresetMidiSequence::fitsEventBudget(
                    notes != nullptr ? notes->size() : 0, controls != nullptr ? controls->size() : 0)) {
        return std::nullopt;
    }
    if (notes != nullptr) {
        for (const auto& item : *notes) {
            const auto* note = item.getDynamicObject();
            if (note == nullptr) {
                return std::nullopt;
            }
            const auto pitch = sequenceNumber(note->getProperty("pitch"), 0, 127, true);
            const auto velocity = sequenceNumber(note->getProperty("velocity"), 1, 127, true);
            const auto start = sequenceNumber(note->getProperty("startSeconds"), 0, duration + .001);
            const auto length = sequenceNumber(note->getProperty("durationSeconds"), 0, duration + .001);
            if (!pitch.has_value() || !velocity.has_value() || !start.has_value() || !length.has_value()
                    || *length <= 0.0 || *start + *length > duration + 0.001) {
                return std::nullopt;
            }
            sequence.notes.push_back({ (int) *pitch, (int) *velocity, *start, *length });
        }
    }
    if (controls != nullptr) {
        for (const auto& item : *controls) {
            const auto* control = item.getDynamicObject();
            if (control == nullptr) {
                return std::nullopt;
            }
            const auto controller = sequenceNumber(control->getProperty("controller"), 0, 127, true);
            const auto amount = sequenceNumber(control->getProperty("value"), 0, 127, true);
            const auto time = sequenceNumber(control->getProperty("timeSeconds"), 0, duration);
            if (!controller.has_value() || !amount.has_value() || !time.has_value()) {
                return std::nullopt;
            }
            sequence.controls.push_back({ (int) *controller, (int) *amount, *time });
        }
    }
    return sequence;
}

juce::var writeSequence(const PresetMidiSequence& sequence) {
    auto result = std::make_unique<juce::DynamicObject>();
    result->setProperty("durationSeconds", sequence.durationSeconds);
    result->setProperty("tempoBpm", sequence.tempoBpm);
    juce::Array<juce::var> notes;
    for (const auto& note : sequence.notes) {
        auto item = std::make_unique<juce::DynamicObject>();
        item->setProperty("pitch", note.pitch);
        item->setProperty("velocity", note.velocity);
        item->setProperty("startSeconds", note.startSeconds);
        item->setProperty("durationSeconds", note.durationSeconds);
        notes.add(juce::var(item.release()));
    }
    result->setProperty("notes", std::move(notes));
    juce::Array<juce::var> controls;
    for (const auto& control : sequence.controls) {
        auto item = std::make_unique<juce::DynamicObject>();
        item->setProperty("controller", control.controller);
        item->setProperty("value", control.value);
        item->setProperty("timeSeconds", control.timeSeconds);
        controls.add(juce::var(item.release()));
    }
    result->setProperty("controls", std::move(controls));
    return juce::var(result.release());
}

bool isValidDimension(int value, int maximum) {
    return value > 0 && value <= maximum;
}

std::optional<PresetPreviewImage> readPreview(const juce::var& value, juce::String& warning) {
    const auto* object = value.getDynamicObject();
    if (object == nullptr
            || object->getProperty("mediaType").toString() != "image/jpeg") {
        warning = "Preset preview must be a JPEG object";
        return std::nullopt;
    }

    PresetPreviewImage preview;
    preview.width = (int) object->getProperty("width");
    preview.height = (int) object->getProperty("height");
    const auto view = presetPreviewViewForId(object->getProperty("view").toString());
    if (!isValidDimension(preview.width, kMaximumPreviewWidth)
            || !isValidDimension(preview.height, kMaximumPreviewHeight)
            || !view.has_value()) {
        warning = "Preset preview dimensions or view are invalid";
        return std::nullopt;
    }
    preview.view = *view;

    juce::MemoryOutputStream decoded;
    const juce::String data = object->getProperty("data").toString();
    if (data.isEmpty() || !juce::Base64::convertFromBase64(decoded, data)
            || decoded.getDataSize() > kMaximumPreviewBytes) {
        warning = "Preset preview data is invalid or too large";
        return std::nullopt;
    }
    preview.jpegData = decoded.getMemoryBlock();

    const juce::Image image = juce::ImageFileFormat::loadFrom(preview.jpegData.getData(),
            preview.jpegData.getSize());
    if (!image.isValid()
            || image.getWidth() != preview.width
            || image.getHeight() != preview.height) {
        warning = "Preset preview JPEG does not match its declared dimensions";
        return std::nullopt;
    }
    return preview;
}

void readTags(
        const juce::var& value,
        PresetPresentationDecodeResult& result) {
    if (const auto* tags = value.getArray()) {
        result.presentation.tagsSpecified = true;
        for (const auto& tag : *tags) {
            if (tag.isString() && tag.toString().isNotEmpty()) {
                result.presentation.tags.addIfNotAlreadyThere(tag.toString());
            }
        }
    } else if (!value.isVoid()) {
        result.warning = "Preset presentation tags must be an array";
    }
}

PresetPresentationDecodeResult readPresentation(
        const juce::var& value,
        bool includePreview) {
    PresetPresentationDecodeResult result;
    if (value.isVoid()) {
        return result;
    }

    const auto* object = value.getDynamicObject();
    if (object == nullptr || (int) object->getProperty("version") != kPresentationVersion) {
        result.warning = "Preset presentation has an unsupported schema";
        return result;
    }

    result.presentation.title = object->getProperty("title").toString();
    result.presentation.author = object->getProperty("author").toString();
    result.presentation.pack = object->getProperty("pack").toString();
    result.presentation.description = object->getProperty("description").toString();
    result.presentation.timeSurfaceStyle = object->getProperty("timeSurfaceStyle").toString();
    result.presentation.waveformColourStyle = object->getProperty("waveformColourStyle").toString();
    result.presentation.bipolarSpectralSurfaceStyle =
            object->getProperty("bipolarSpectralSurfaceStyle").toString();
    const auto& note = object->getProperty("auditionNote");
    if (note.isInt() && juce::isPositiveAndBelow((int) note, 128)) {
        result.presentation.auditionNote = (int) note;
    }
    result.presentation.patternId = object->getProperty("patternId").toString();
    result.presentation.rating = juce::jlimit(0, 5, (int) object->getProperty("rating"));
    if (object->hasProperty("outputSpyVisible")) {
        result.presentation.outputSpyVisible = (bool) object->getProperty("outputSpyVisible");
    }
    if (const auto view = presetPreviewViewForId(object->getProperty("outputSpyView").toString())) {
        result.presentation.outputSpyView = *view;
    } else if (object->hasProperty("outputSpyFrequencyView")) {
        result.presentation.outputSpyView = (bool) object->getProperty("outputSpyFrequencyView")
                ? PresetPreviewView::Spectrum : PresetPreviewView::Time;
    }
    if (object->hasProperty("outputSpyX") && object->hasProperty("outputSpyY")) {
        const float x = (float) object->getProperty("outputSpyX");
        const float y = (float) object->getProperty("outputSpyY");
        if (std::isfinite(x) && std::isfinite(y)) {
            result.presentation.outputSpyPosition = juce::Point<float>(x, y);
        }
    }

    if (const auto* times = object->getProperty("spyNoteOffTimes").getDynamicObject()) {
        for (const auto& entry : times->getProperties()) {
            const auto& value = entry.value;
            const double time = (double) value;
            if ((value.isDouble() || value.isInt() || value.isInt64())
                    && std::isfinite(time) && time >= 0. && time < 1.) {
                result.presentation.spyNoteOffTimes.emplace(entry.name.toString(), time);
            }
        }
    }

    const juce::var pinsValue = object->getProperty("comparisonSpyPins");
    if (const auto* pins = pinsValue.getArray()) {
        for (const auto& item : *pins) {
            const juce::String id = item.toString();
            if (item.isString() && item.toString().isNotEmpty()
                    && std::find(result.presentation.comparisonSpyPins.begin(),
                            result.presentation.comparisonSpyPins.end(), id)
                            == result.presentation.comparisonSpyPins.end()
                    && result.presentation.comparisonSpyPins.size() < 32) {
                result.presentation.comparisonSpyPins.push_back(id);
            }
        }
    }

    readTags(object->getProperty("tags"), result);

    const juce::var previewValue = object->getProperty("preview");
    if (includePreview && !previewValue.isVoid()) {
        result.presentation.preview = readPreview(previewValue, result.warning);
    }
    const juce::var sequenceValue = object->getProperty("sequence");
    if (!sequenceValue.isVoid()) {
        result.presentation.sequence = readSequence(sequenceValue);
        if (!result.presentation.sequence.has_value()) {
            result.warning = "Preset MIDI sequence is invalid";
        }
    }
    return result;
}

}

bool PresetPreviewImage::isValid() const {
    return width > 0 && height > 0 && !jpegData.isEmpty();
}

bool PresetPresentation::empty() const {
    return title.isEmpty()
            && author.isEmpty()
            && pack.isEmpty()
            && description.isEmpty()
            && timeSurfaceStyle.isEmpty()
            && waveformColourStyle.isEmpty()
            && bipolarSpectralSurfaceStyle.isEmpty()
            && tags.isEmpty()
            && !tagsSpecified
            && rating == 0
            && !preview.has_value()
            && !auditionNote.has_value()
            && patternId.isEmpty()
            && !sequence.has_value()
            && !outputSpyPosition.has_value()
            && outputSpyVisible
            && outputSpyView == PresetPreviewView::Spectrum
            && comparisonSpyPins.empty()
            && spyNoteOffTimes.empty();
}

juce::var PresetPresentationCodec::writeJSON(const PresetPresentation& presentation) {
    auto result = std::make_unique<juce::DynamicObject>();
    result->setProperty("version", kPresentationVersion);
    if (presentation.title.isNotEmpty()) {
        result->setProperty("title", presentation.title);
    }
    if (presentation.waveformColourStyle.isNotEmpty()) {
        result->setProperty("waveformColourStyle", presentation.waveformColourStyle);
    }
    if (presentation.timeSurfaceStyle.isNotEmpty()) {
        result->setProperty("timeSurfaceStyle", presentation.timeSurfaceStyle);
    }
    if (presentation.bipolarSpectralSurfaceStyle.isNotEmpty()) {
        result->setProperty(
                "bipolarSpectralSurfaceStyle",
                presentation.bipolarSpectralSurfaceStyle);
    }
    if (presentation.author.isNotEmpty()) {
        result->setProperty("author", presentation.author);
    }
    if (presentation.pack.isNotEmpty()) {
        result->setProperty("pack", presentation.pack);
    }
    if (presentation.description.isNotEmpty()) {
        result->setProperty("description", presentation.description);
    }
    if (presentation.tagsSpecified || !presentation.tags.isEmpty()) {
        juce::Array<juce::var> tags;
        for (const auto& tag : presentation.tags) {
            tags.add(tag);
        }
        result->setProperty("tags", std::move(tags));
    }
    if (presentation.rating > 0) {
        result->setProperty("rating", juce::jlimit(0, 5, presentation.rating));
    }
    if (presentation.preview.has_value() && presentation.preview->isValid()) {
        const PresetPreviewImage& preview = *presentation.preview;
        auto encoded = std::make_unique<juce::DynamicObject>();
        encoded->setProperty("mediaType", "image/jpeg");
        encoded->setProperty("width", preview.width);
        encoded->setProperty("height", preview.height);
        encoded->setProperty("view", idForPresetPreviewView(preview.view));
        encoded->setProperty("data", juce::Base64::toBase64(
                preview.jpegData.getData(), preview.jpegData.getSize()));
        result->setProperty("preview", juce::var(encoded.release()));
    }
    if (presentation.auditionNote.has_value()) {
        result->setProperty("auditionNote", *presentation.auditionNote);
    }
    if (presentation.patternId.isNotEmpty()) {
        result->setProperty("patternId", presentation.patternId);
    } else if (presentation.sequence.has_value()) {
        result->setProperty("sequence", writeSequence(*presentation.sequence));
    }
    if (presentation.outputSpyPosition.has_value()) {
        result->setProperty("outputSpyX", presentation.outputSpyPosition->x);
        result->setProperty("outputSpyY", presentation.outputSpyPosition->y);
    }
    if (!presentation.outputSpyVisible) {
        result->setProperty("outputSpyVisible", false);
    }
    if (presentation.outputSpyView != PresetPreviewView::Spectrum) {
        result->setProperty("outputSpyView", idForPresetPreviewView(presentation.outputSpyView));
    }
    if (!presentation.spyNoteOffTimes.empty()) {
        auto times = std::make_unique<juce::DynamicObject>();
        for (const auto& [probeId, time] : presentation.spyNoteOffTimes) {
            times->setProperty(juce::Identifier(probeId), time);
        }
        result->setProperty("spyNoteOffTimes", juce::var(times.release()));
    }
    if (!presentation.comparisonSpyPins.empty()) {
        juce::Array<juce::var> pins;
        for (const auto& id : presentation.comparisonSpyPins) {
            pins.add(id);
        }
        result->setProperty("comparisonSpyPins", std::move(pins));
    }
    return juce::var(result.release());
}

PresetPresentationDecodeResult PresetPresentationCodec::readJSON(const juce::var& value) {
    return readPresentation(value, true);
}

PresetPresentationDecodeResult PresetPresentationCodec::readMetadataJSON(
        const juce::var& value) {
    return readPresentation(value, false);
}

juce::var PresetPresentationCodec::writeSequenceJSON(
        const PresetMidiSequence& sequence) {
    return writeSequence(sequence);
}

std::optional<PresetMidiSequence> PresetPresentationCodec::readSequenceJSON(
        const juce::var& value) {
    return readSequence(value);
}

juce::String idForPresetPreviewView(PresetPreviewView view) {
    switch (view) {
        case PresetPreviewView::Time:     return "time";
        case PresetPreviewView::Spectrum: return "spectrum";
        case PresetPreviewView::Waveform: return "waveform";
    }
    jassertfalse;
    return "time";
}

std::optional<PresetPreviewView> presetPreviewViewForId(const juce::String& id) {
    if (id == "waveform") {
        return PresetPreviewView::Waveform;
    }
    if (id == "time") {
        return PresetPreviewView::Time;
    }
    if (id == "spectrum") {
        return PresetPreviewView::Spectrum;
    }
    return std::nullopt;
}

}
