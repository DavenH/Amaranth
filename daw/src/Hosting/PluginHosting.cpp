#include "Hosting/PluginHosting.h"
#include "UserSettings.h"

namespace Daw {

using namespace juce;

static constexpr auto flIdentifier = "AudioUnit:Synths/aumu,BNDL,FLAU";

File hostingSettingsFile() {
    return settingsDirectory().getChildFile("plugin-hosting.xml");
}

void initialiseHostingSettings() {
  #if JUCE_MAC
    const auto file = hostingSettingsFile();
    if (file.exists()) {
        return;
    }
    XmlElement settings("hosting");
    auto* rule = settings.createNewChildElement("plugin");
    rule->setAttribute("id", flIdentifier);
    rule->setAttribute("mode", "isolated");
    rule->setAttribute("profile", "fl-studio-macos");
    if (file.getParentDirectory().createDirectory().failed() || !settings.writeTo(file)) {
        Logger::writeToLog("Cannot create " + file.getFullPathName());
    }
  #endif
}

static File findFLStudio() {
    const auto apps = File::getSpecialLocation(File::globalApplicationsDirectory);
    auto versions = apps.findChildFiles(File::findDirectories, false, "FL Studio*.app");
    versions.sort();
    for (int i = versions.size(); --i >= 0;) {
        if (versions[i].getChildFile("Contents/Libs/FLEngine_x64.dylib").existsAsFile()) {
            return versions[i];
        }
    }
    return {};
}

HostingRule hostingRule(const PluginDescription& type, const File& settings) {
    auto xml = parseXML(settings);
    const auto id = type.createIdentifierString();
    const bool fl = type.fileOrIdentifier == flIdentifier;
    if (!xml || !xml->hasTagName("hosting")) {
        const auto text = settings.loadFileAsString();
        if (fl || text.contains(id) || (type.fileOrIdentifier.isNotEmpty() && text.contains(type.fileOrIdentifier))) {
            return { false, {}, "Cannot read " + settings.getFullPathName() };
        }
        return {};
    }
    for (auto* item : xml->getChildIterator()) {
        const auto key = item->getStringAttribute("id");
        if (key != id && key != type.fileOrIdentifier) {
            continue;
        }
        const auto mode = item->getStringAttribute("mode");
        const auto profile = item->getStringAttribute("profile");
        if (mode == "in-process") {
            return {};
        }
        if (!item->hasTagName("plugin") || mode != "isolated"
                || (profile.isNotEmpty() && (profile != "fl-studio-macos" || !fl))) {
            return { false, {}, "Invalid rule in " + settings.getFullPathName() };
        }
        if (profile.isEmpty()) {
            return { true, {}, {} };
        }
        const auto path = item->getStringAttribute("application");
        const auto app = path.isEmpty() ? findFLStudio() : (File::isAbsolutePath(path) ? File(path) : File());
        if (app == File() || !app.getChildFile("Contents/Libs/FLEngine_x64.dylib").existsAsFile()
                || !app.getChildFile("Contents/Resources/FL/Data/System/Empty.flp").existsAsFile()) {
            return { false, {}, "Check FL Studio application in " + settings.getFullPathName() };
        }
        return { true, app, {} };
    }
    return {};
}

}
