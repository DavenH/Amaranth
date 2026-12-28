#include <App/Settings.h>

#include <memory>
#include <utility>
#include "Doc/PresetJson.h"
#include "SingletonRepo.h"
#include "../Inter/Interactor.h"
#include "../Audio/AudioHub.h"

#define addSetting(X, Y) globalSettingsMap[X] = Setting(#X, Y)

Settings::Settings(SingletonRepo* repo) : SingletonAccessor(repo, "Settings") {
}

Settings::~Settings() {
    writePropertiesFile();

    propsElem = nullptr;
    settingsFileElem = nullptr;
}

void Settings::init() {
    initialiseSettings();
    if (inMemoryOnly) {
        propsElem = std::make_unique<XmlElement>("Properties");
        return;
    }

    String appDir(File::getSpecialLocation(File::userApplicationDataDirectory).getFullPathName());
    const String path = appDir + propertiesPath + "/settings.json";
    File parentDir = File(path).getParentDirectory();

    if (! parentDir.exists()) {
        (void) parentDir.createDirectory();
    }

    createPropertiesFile(path);
    createSettingsFile(path);

    // TODO need to decouple this with a listener
    if (!repo->shouldSuppressAudioDeviceInit()) {
        XmlElement* midiSettings = settingsFileElem ? settingsFileElem->getChildByName("DEVICESETUP") : nullptr;
        getObj(AudioHub).initialiseAudioDevice(midiSettings);
    }
}

void Settings::initialiseSettings() {
    using namespace AppSettings;

    addSetting(CurrentMorphAxis,        Vertex::Time);
    addSetting(CollisionDetection,      true);
    addSetting(DrawScales,              true);
    addSetting(FirstLaunch,             true);
    addSetting(IgnoringEditMessages,    false);
    addSetting(LastPopupClickedHorz,    false);
    addSetting(LastPopupClickedTransp,  false);
    addSetting(LinkBlue,                true);
    addSetting(LinkRed,                 true);
    addSetting(LinkYellow,              true);
    addSetting(PointSizeScale,          ScaleSizes::ScaleSmall);
    addSetting(ProbeEditRefreshPolicy,  0);
    addSetting(PreviewVoiceLengthMilliseconds, 1000);
    addSetting(GuideShelfMinimized,   false);
    addSetting(SpyShelfMinimized,     false);
    addSetting(GuideSpyDockExpanded,  true);
    addSetting(GuideSpyDockHeight,     190);
    addSetting(SelectWithRight,         false);
    addSetting(Tool,                    Tools::Selector);
    addSetting(UpdateGfxRealtime,       true);
    addSetting(ViewVertsOnlyOnHover,    false);
}

void Settings::addDocumentSetting(int setting, const String& key, int defaultValue, bool resetWhenMissing) {
    jassert(! key.isEmpty());
    documentSettingsMap[setting] = Setting(key, defaultValue);
    if (resetWhenMissing) {
        documentSettingsMap[setting].missingValue = defaultValue;
    }
}

void Settings::readGlobalSettings(XmlElement* settingsDocElem) {
    XmlElement* bodyElem = formatSplit(settingsFileElem.get(), settingsDocElem->getChildByName("SettingsDocument"));

    XmlElement* settingsElem = bodyElem ? bodyElem->getChildByName("Settings") : nullptr;

    if (settingsElem != nullptr) {
        for (auto & settingPair : globalSettingsMap) {
            Setting& setting = settingPair.second;
            if (setting.key.isNotEmpty()) {
                setting.value = settingsElem->getIntAttribute(setting.key, setting.value);
            }
        }
    }
}

void Settings::saveGlobalSettings(XmlElement* pluginElem) {
    auto* settingsElem = new XmlElement("Settings");

    for (auto& settingPair : globalSettingsMap) {
        const Setting& setting = settingPair.second;

        if (setting.key.isNotEmpty()) {
            settingsElem->setAttribute(setting.key, setting.value);
        }
    }

    std::unique_ptr<XmlElement> settingsDocElem(new XmlElement("SettingsDocument"));
    settingsDocElem->addChildElement(settingsElem);

  #if PLUGIN_MODE
    pluginElem->addChildElement(settingsDocElem.release());
  #else

    if(settingsFile.existsAsFile()) {
        (void) settingsFile.deleteFile();
    }

    std::unique_ptr outStream(settingsFile.createOutputStream());

    if (outStream == nullptr) {
        showConsoleMsg("Problem saving settings file");
        return;
    }

    String filedata = settingsDocElem->toString();
    outStream->writeString(filedata);
  #endif
}

void Settings::writeXML(XmlElement* topElement) const {
    auto* prstElem = new XmlElement("Settings");

    for (const auto& settingPair : documentSettingsMap) {
        const Setting& setting = settingPair.second;
        prstElem->setAttribute(setting.key, setting.value);
    }

    topElement->addChildElement(prstElem);
}

bool Settings::readXML(const XmlElement* element) {
    XmlElement* prstElem = element->getChildByName("Settings");

    for (auto& settingPair : documentSettingsMap) {
        Setting& setting = settingPair.second;
        const int fallback = setting.missingValue.value_or(setting.value);
        setting.value = prstElem != nullptr ? prstElem->getIntAttribute(setting.key, fallback) : fallback;
    }

    return prstElem != nullptr;
}

var Settings::writeJSON() const {
    auto json = PresetJson::object();

    for (const auto& settingPair : documentSettingsMap) {
        const Setting& setting = settingPair.second;
        json->setProperty(setting.key, setting.value);
    }

    return PresetJson::toVar(json);
}

bool Settings::readJSON(const var& object) {
    for (auto& settingPair : documentSettingsMap) {
        Setting& setting = settingPair.second;
        setting.value = PresetJson::intProperty(object, setting.key, setting.missingValue.value_or(setting.value));
    }

    return PresetJson::getObject(object) != nullptr;
}

String Settings::getProperty(const String& key, const String& defaultStr) {
    jassert(propsElem != nullptr);

    return propsElem == nullptr ? defaultStr : propsElem->getStringAttribute(key, defaultStr);
}

void Settings::readMissingJSON() {
    for (auto& settingPair : documentSettingsMap) {
        auto& setting = settingPair.second;
        setting.value = setting.missingValue.value_or(setting.value);
    }
}

void Settings::setProperty(const String& key,
                           const String& value) {
    if (propsElem != nullptr) {
        propsElem->setAttribute(key, value);
    }
}

void Settings::createSettingsFile(const String& path) {
    if(path.isEmpty()) {
        throw std::runtime_error("No properties file specified");
    }
    settingsFile = File(path);

    if(! settingsFile.existsAsFile()) {
        return;
    }

    std::unique_ptr stream(settingsFile.createInputStream());
    XmlDocument xmlDoc(stream->readEntireStreamAsString());
    settingsFileElem = xmlDoc.getDocumentElement();
}

void Settings::createPropertiesFile(const String& path) {
    if(path.isEmpty()) {
        throw std::runtime_error("No properties file specified");
    }

    propertiesFile = File(path);

    if (!propertiesFile.existsAsFile()) {
        (void) propertiesFile.create();
    }

    std::unique_ptr fileStream(propertiesFile.createInputStream());

    if (fileStream != nullptr) {
        XmlDocument xmlDoc(fileStream->readEntireStreamAsString());
        propsElem = xmlDoc.getDocumentElement();
    }

    if (propsElem == nullptr) {
        propsElem = std::make_unique<XmlElement>("Properties");
    }
}

void Settings::writePropertiesFile() {
    if (propertiesFile == File() || propsElem == nullptr) {
        return;
    }

    if (propertiesFile.existsAsFile() && !propertiesFile.deleteFile()) {
        return;
    }

    std::unique_ptr fileStream(propertiesFile.createOutputStream());
    if (fileStream == nullptr) {
        return;
    }

    fileStream->writeString(propsElem->toString());
    fileStream->flush();
}
