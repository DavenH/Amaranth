#pragma once

#include <memory>

#include <Curve/CurveTableLease.h>

#include "JuceHeader.h"

class Initializer;
class SingletonRepo;
class Updater;

namespace CycleTestSupport {
    void seedDefaultMeshLibrary(SingletonRepo& repo);

    class ScopedPresetLoadSuppression {
    public:
        explicit ScopedPresetLoadSuppression(SingletonRepo& repo);
        ~ScopedPresetLoadSuppression();

    private:
        Updater& updater;
        juce::ScopedValueSetter<int> ignoringEditMessages;
        juce::ScopedValueSetter<int> ignoringMessages;
    };

    class CycleTestHarness {
    public:
        CycleTestHarness();
        ~CycleTestHarness();

        SingletonRepo& getRepo() const;

    private:

        static int juceInitRefCount;
        static std::unique_ptr<juce::ScopedJuceInitialiser_GUI> juceInitialiser;

        CurveTableLease curves;
        std::unique_ptr<Initializer> initializer;
        SingletonRepo* repo{};
    };
}
