#pragma once

#include <functional>
#include <memory>
#include <optional>

#include "JuceHeader.h"

class Document;
class DocumentDetails;

class PresetFileReader {
public:
    class DecodedPreset {
    public:
        ~DecodedPreset();
        DecodedPreset(DecodedPreset&&) noexcept;
        DecodedPreset& operator=(DecodedPreset&&) noexcept;
        DecodedPreset(const DecodedPreset&) = delete;
        DecodedPreset& operator=(const DecodedPreset&) = delete;

        const juce::var& root() const { return jsonRoot; }

    private:
        friend class PresetFileReader;
        friend class Document;

        DecodedPreset(juce::var&& root, std::unique_ptr<DocumentDetails> details, juce::File sourceFile = {});

        juce::var jsonRoot;
        std::unique_ptr<DocumentDetails> details;
        juce::File sourceFile;
    };

    static constexpr int headerSizeBytes = 1024;

    static std::optional<DecodedPreset> readDetached(const juce::String& filename,
                                                   const DocumentDetails& fallback, int magicValue);
    static std::optional<DecodedPreset> readDetached(juce::InputStream* stream,
                                                   const DocumentDetails& fallback, int magicValue);

    static juce::var read(const juce::String& filename, int magicValue);
    static juce::var read(juce::InputStream* stream, DocumentDetails& details, int magicValue);
    static bool readHeader(juce::InputStream* stream, DocumentDetails& details, int magicValue);

    // Browser metadata: header first, otherwise compressed JSON details only; no migration.
    static bool readDetails(const juce::File& file, DocumentDetails& details, int magicValue,
                            const std::function<bool()>& cancelled = {});
};
