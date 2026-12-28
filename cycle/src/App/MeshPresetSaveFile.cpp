#include <Util/Util.h>

#include "MeshPresetSaveFile.h"

namespace MeshPresetSaveFile {

juce::String formatFolder(const juce::String& folder) {
    return folder.isNotEmpty() && !folder.endsWithChar(juce::File::getSeparatorChar())
            ? folder + juce::File::getSeparatorChar() : folder;
}

juce::String formatFilename(const juce::String& name, const juce::String& extension) {
    return name.endsWith("." + extension) ? name : name + "." + extension;
}

Location locate(const juce::String& basePath, const juce::String& folder,
                const juce::String& name, const juce::String& extension) {
    Location result;
    result.folder = formatFolder(folder);
    result.filename = formatFilename(name, extension);
    const auto directory = basePath + result.folder;
    result.directory = juce::File(directory);
    result.file = juce::File(directory + result.filename);
    result.hasName = name.containsNonWhitespaceChars();
    return result;
}

Result save(const Location& location, const Savable& mesh) {
    if (!location.hasName) {
        return Result::EmptyName;
    }
    if (!location.directory.exists() && location.directory.createDirectory().failed()) {
        return Result::DirectoryFailed;
    }
    return Util::saveXml(location.file, &mesh, "MeshPreset") ? Result::Saved : Result::WriteFailed;
}

juce::String errorMessage(Result result) {
    switch (result) {
        case Result::EmptyName: return "Please enter a name";
        case Result::DirectoryFailed: return "Problem creating directory";
        case Result::WriteFailed: return "Problem saving mesh";
        case Result::Saved: return {};
    }
    return {};
}

}
