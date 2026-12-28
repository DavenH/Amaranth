#include <memory>
#include <iostream>

#include "SingletonRepo.h"
#include "AppConstants.h"
#include "MemoryPool.h"
#include "DocumentLibrary.h"
#include "Transforms.h"
#include "Doc/Document.h"

#include "../Definitions.h"
#include "../Algo/AutoModeller.h"
#include "../App/EditWatcher.h"
#include "../App/MeshLibrary.h"
#include "../App/Settings.h"
#include "../Audio/AudioHub.h"
#include "../Audio/PluginProcessor.h"
#include "../Curve/Rasterization/Rasterizer/Rasterizer.h"
#include "../Curve/Mesh/PathRepo.h"
#include "../Design/Updating/Updater.h"
#include "../UI/Panels/Panel.h"
#include "../UI/MiscGraphics.h"
#include "../Util/LogRegions.h"
#include "../Util/DummyOutputStream.h"


SingletonRepo::SingletonRepo() :
        hasInstantiated (false)
    ,   hasInitialized  (false)
    ,   suppressAudioDeviceInit(false)
    ,   suppressSavableAutoRegistration(false)
    ,   suppressInitializerInit(false)
    ,   debugStream     (nullptr)
    ,   statStream      (nullptr)
    ,   dummyStream     (nullptr)
    ,   lastDebugTime   (0) {
    repo = this;
}

SingletonRepo::~SingletonRepo() {
    if (services.count("Settings") != 0) {
        getObj(Settings).writePropertiesFile();
    }
    if (services.count("DocumentLibrary") != 0) {
        getObj(DocumentLibrary).writeSettingsFile();
    }
    if(hasInstantiated) {
        clearSingletons();
    }
}

void SingletonRepo::registerService(SingletonAccessor* accessor) {
    serviceNames.add(accessor->getName());
    services[serviceNames[serviceNames.size() - 1].getCharPointer().getAddress()] = accessor;
}

SingletonAccessor* SingletonRepo::lookup(StringRef name) const {
    const auto found = services.find(name.text.getAddress());
    jassert(found != services.end());
    return found == services.end() ? nullptr : found->second;
}

void SingletonRepo::instantiate() {
    if(hasInstantiated) {
        return;
    }
    dummyStream = std::make_unique<DummyOutputStream>();

    add(new MiscGraphics    (this), -500);
    add(new AppConstants    (this), -400);
    add(new AudioHub        (this), -300);
    add(new Settings        (this), -200);
    add(new MeshLibrary     (this), -100);
    add(new MemoryPool      (this), -100);
    add(new Transforms      (this), -100);
    add(new Updater         (this), -1);
    add(new LogRegions      (this), -1);
    add(new Document        (this));
    add(new PathRepo        (this));
    add(new EditWatcher     (this));
    add(new DocumentLibrary (this));

    hasInstantiated = true;
}

void SingletonRepo::init() {
    if(hasInitialized) {
        return;
    }

    hasInitialized = true;

    struct Comparator {
        static int compareElements(SingletonAccessor* a, SingletonAccessor* b) {
            return a->getInitOrder() - b->getInitOrder();
        }
    };

    Comparator c;
    objects.sort(c);

    ScopedLock sl(initLock);

    for (int i = 0; i < objects.size(); ++i) {
        if (suppressInitializerInit && objects[i]->getName() == "Initializer") {
            continue;
        }

        objects[i]->init();
    }

    if (!suppressSavableAutoRegistration) {
        auto& document = getObj(Document);

        for(auto saveSource : saveSources) {
            document.registerSavable(saveSource);
        }
    }
}

void SingletonRepo::add(SingletonAccessor* accessor, int order) {
    accessor->setInitOrder(order);
    objects.add(accessor);
    registerService(accessor);

    if(auto* savable = dynamic_cast<Savable*>(accessor)) {
        // DBG("SingletonRepo::add saveSource " + accessor->getName());
        saveSources.add(savable);
    }

    if(auto* panel = dynamic_cast<Panel*>(accessor)) {
        panels.add(panel);
    }

}

void SingletonRepo::addExternal(SingletonAccessor* accessor, int order) {
    accessor->setInitOrder(order);
    registerService(accessor);

    if(auto* savable = dynamic_cast<Savable*>(accessor)) {
        // DBG("SingletonRepo::addExternal saveSource " + accessor->getName());
        saveSources.add(savable);
    }

    if(auto* panel = dynamic_cast<Panel*>(accessor)) {
        panels.add(panel);
    }

}

OutputStream& SingletonRepo::getDebugStream() {
  #ifdef JUCE_DEBUG
    if(debugStream == nullptr) {
        return *dummyStream;
    }

    int64 curr = Time::currentTimeMillis();

    if(curr - lastDebugTime > 50) {
        *debugStream << "\n";
    }

    lastDebugTime = curr;
    Thread* thread = Thread::getCurrentThread();
    String name = (thread == nullptr) ? "MainThrd" : thread->getThreadName().substring(0, 8);

    *debugStream << "[" << (curr & 0xfffff) << "][" << name << "] ";

    return *debugStream;
  #else
    return *dummyStream;
  #endif
}

OutputStream& SingletonRepo::getStatStream() {
    return statStream == nullptr ? *dummyStream : *statStream;
}

void SingletonRepo::resetSingletons() {
    for (auto object : objects) {
        object->reset();
    }
}

void SingletonRepo::resizeVertices() {
    for (auto* panel : panels) {
        panel->updateVertexSizes();
        panel->triggerPendingScaleUpdate();
        panel->triggerPendingDeformUpdate();
    }
}

void SingletonRepo::clearSingletons() {
    objects.clear(true);
}

void SingletonRepo::setGuideCurveProvider(GuideCurveProvider* guideCurveProvider) {
    this->guideCurveProvider = guideCurveProvider;
}

template<>
PluginProcessor& SingletonRepo::get<PluginProcessor>(StringRef name) {
    ignoreUnused(name);
    jassert(plugin != nullptr);

    return *plugin;
}

template<>
const PluginProcessor& SingletonRepo::get<PluginProcessor>(StringRef name) const {
    ignoreUnused(name);
    jassert(plugin != nullptr);

    return *plugin;
}
