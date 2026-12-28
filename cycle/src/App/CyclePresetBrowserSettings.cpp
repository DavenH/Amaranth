#include "CyclePresetBrowserSettings.h"

#include "../../CycleDefs.h"

namespace {
    juce::String contentBelow(const juce::File& directory) {
        return directory.getFullPathName()
                + juce::File::getSeparatorString() + ProjectInfo::companyName
                + juce::File::getSeparatorString() + ProjectInfo::projectName
                + juce::File::getSeparatorString();
    }
}

juce::String CyclePresetBrowserSettings::contentDirectory(const juce::String& configured) {
    auto content = configured;

  #ifdef JUCE_MAC
    const auto documents = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory);
    const auto library = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory);

    if (content == contentBelow(documents) || content == contentBelow(library)) {
        content = {};
    }
  #endif

    if (content.isNotEmpty()) {
        return content;
    }

  #ifdef JUCE_MAC
    const auto base = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
            .getChildFile("Application Support");
  #else
    const auto base = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory);
  #endif

    return contentBelow(base);
}

juce::String CyclePresetBrowserSettings::presetDirectory(const juce::String& content) {
    auto path = content;

    if (!path.endsWithChar(juce::File::getSeparatorChar())) {
        path += juce::File::getSeparatorString();
    }

    return path + "presets" + juce::File::getSeparatorString();
}

juce::String CyclePresetBrowserSettings::userPresetDirectory(const juce::String& content) {
    return presetDirectory(content) + "user" + juce::File::getSeparatorString();
}

juce::String CyclePresetBrowserSettings::repositoryPresetDirectory() {
    const auto directory = juce::File(juce::String(CYCLE_SOURCE_DIR))
            .getChildFile("content").getChildFile("presets");

    if (!directory.isDirectory()) {
        return {};
    }

    return directory.getFullPathName() + juce::File::getSeparatorString();
}

juce::StringArray CyclePresetBrowserSettings::presetSearchDirectories(const juce::String& content) {
    juce::StringArray directories;
    directories.add(presetDirectory(content));
    const auto repository = repositoryPresetDirectory();

    if (repository.isNotEmpty()) {
        directories.addIfNotAlreadyThere(repository);
    }

    directories.add(userPresetDirectory(content));
    return directories;
}

juce::File CyclePresetBrowserSettings::preferencesFile() {
    const auto appData = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
            .getFullPathName();

  #ifdef JUCE_WINDOWS
    return juce::File(appData + "/Amaranth Audio/" + ProjectInfo::projectName + "/presets.xml");
  #else
    return juce::File(appData + "/Preferences/com.amaranthaudio." + ProjectInfo::projectName + ".presets.xml");
  #endif
}

CyclePresetBrowserPreferences CyclePresetBrowserSettings::readPreferences(const juce::File& file) {
    CyclePresetBrowserPreferences preferences;
    preferences.fileExists = file.existsAsFile();

    if (!preferences.fileExists) {
        return preferences;
    }

    juce::XmlDocument document(file);
    const auto element = document.getDocumentElement(false);

    if (element == nullptr) {
        return preferences;
    }

    if (auto* ratings = element->getChildByName("Ratings")) {
        for (auto* rating : ratings->getChildWithTagNameIterator("Rating")) {
            const int code = rating->getIntAttribute("code", 0);

            if (code != 0) {
                preferences.catalog.ratings[code] = static_cast<float>(rating->getDoubleAttribute("value", 0));
            }
        }
    }

    if (auto* dismissed = element->getChildByName("Dismissed")) {
        for (auto* dismissal : dismissed->getChildWithTagNameIterator("Dismissal")) {
            const int code = dismissal->getIntAttribute("code", 0);

            if (code != 0) {
                preferences.catalog.dismissed.insert(code);
            }
        }
    }

    if (auto* downloaded = element->getChildByName("DownloadedPresets")) {
        for (auto* download : downloaded->getChildWithTagNameIterator("Download")) {
            const int code = download->getIntAttribute("code", 0);

            if (code != 0) {
                preferences.downloaded.insert(code);
            }
        }
    }

    return preferences;
}
