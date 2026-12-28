#include <memory>
#include <iostream>

#include "SingletonRepo.h"
#include "AppConstants.h"
#include "MemoryPool.h"
#include "DocumentLibrary.h"
#include "VertexSizeListener.h"
#include "Doc/Document.h"

#include "../Definitions.h"
#include "../Algo/AutoModeller.h"
#include "../App/EditWatcher.h"
#include "../App/MeshLibrary.h"
#include "../App/Settings.h"
#include "../Audio/AudioHub.h"
#include "../Audio/PluginProcessor.h"
#include "../Curve/Rasterization/Rasterizer/Rasterizer.h"
#include "../Util/LogRegions.h"
#include "../Util/DummyOutputStream.h"


SingletonRepo::SingletonRepo() :
        hasInstantiated (false)
    ,   hasInitialized  (false)
    ,   suppressAudioDeviceInit(false)
    ,   suppressSavableAutoRegistration(false)
    ,   suppressInitializerInit(false)
    ,   lastDebugTime   (0)
    ,   repo            (this)
    ,   dummyStream     (std::make_unique<DummyOutputStream>())
    ,   debugStream     (nullptr)
    ,   statStream      (nullptr) {
}

SingletonRepo::~SingletonRepo() {
    if(hashes.contains("Settings")) {
        getObj(Settings).writePropertiesFile();
    }
    if(hashes.contains("DocumentLibrary")) {
        getObj(DocumentLibrary).writeSettingsFile();
    }
    if(hasInstantiated) {
        clearSingletons();
    }
}

void SingletonRepo::instantiateRuntimeStorage() {
    add(new AppConstants    (this), -400);
    add(new AudioHub        (this), -300);
    add(new Settings        (this), -200);
    add(new MeshLibrary     (this), -100);
    add(new MemoryPool      (this), -100);
}

void SingletonRepo::instantiateRuntimeDocument() {
    add(new LogRegions      (this), -1);
    add(new Document        (this));
}

void SingletonRepo::instantiateRuntimeHistory() {
    add(new EditWatcher(this));
}

void SingletonRepo::instantiateRuntimeServices() {
    if (hasRuntimeServices) {
        return;
    }
    instantiateRuntimeStorage();
    instantiateRuntimeDocument();
    instantiateRuntimeHistory();
    hasRuntimeServices = true;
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
    hashes.set(accessor->getName(), accessor);

    if(auto* savable = dynamic_cast<Savable*>(accessor)) {
        // DBG("SingletonRepo::add saveSource " + accessor->getName());
        saveSources.add(savable);
    }

    if (auto* listener = dynamic_cast<VertexSizeListener*>(accessor)) {
        vertexSizeListeners.add(listener);
    }
}

void SingletonRepo::addExternal(SingletonAccessor* accessor, int order) {
    accessor->setInitOrder(order);
    hashes.set(accessor->getName(), accessor);

    if(auto* savable = dynamic_cast<Savable*>(accessor)) {
        // DBG("SingletonRepo::addExternal saveSource " + accessor->getName());
        saveSources.add(savable);
    }

    if (auto* listener = dynamic_cast<VertexSizeListener*>(accessor)) {
        vertexSizeListeners.add(listener);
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
    for (auto* listener : vertexSizeListeners) {
        listener->vertexSizeChanged();
    }
}

void SingletonRepo::clearSingletons() {
    objects.clear(true);
}

void SingletonRepo::setGuideCurveProvider(GuideCurveProvider* guideCurveProvider) {
    this->guideCurveProvider = guideCurveProvider;
}

template<>
PluginProcessor& SingletonRepo::get<PluginProcessor>(const String& name) {
    ignoreUnused(name);
    jassert(plugin != nullptr);

    return *plugin;
}

template<>
const PluginProcessor& SingletonRepo::get<PluginProcessor>(const String& name) const {
    ignoreUnused(name);
    jassert(plugin != nullptr);

    return *plugin;
}
