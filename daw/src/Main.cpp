#include "Hosting/Catalog.h"

namespace Daw {

using namespace juce;

class Application final : public JUCEApplication {
public:
    const String getApplicationName() override { return "Amaranth DAW"; }
    const String getApplicationVersion() override { return "1.0"; }

    void initialise(const String&) override {
        const auto args = getCommandLineParameterArray();
        if (args[0] == "--scan-child" && args.size() == 3) {
            finish(Catalog::scanChild(args[1], File(args[2])) ? "" : "No plugin found");
            return;
        }
        if (args[0] == "--probe" && args.size() == 2) {
            catalog = std::make_unique<Catalog>(File::getSpecialLocation(File::userApplicationDataDirectory)
                    .getChildFile("Amaranth DAW/plugins.xml"));
            probe(args[1]);
            return;
        }
        finish("Usage: --probe /path/to/instrument.vst3");
    }

    void shutdown() override {
        editor.reset();
        if (instance) {
            instance->releaseResources();
        }
        instance.reset();
        catalog.reset();
    }

private:
    void finish(const String& error) {
        if (error.isNotEmpty()) {
            std::cerr << error << std::endl;
            setApplicationReturnValue(1);
        }
        quit();
    }

    void probe(String path) {
        catalog->scan(path, [this, path](String error) {
            auto type = catalog->plugins.getTypeForFile(path);
            if (!type || error.isNotEmpty()) {
                finish(error.isEmpty() ? "Missing plugin" : error);
                return;
            }
            catalog->formats.createPluginInstanceAsync(*type, 48000, 512,
                    [this](std::unique_ptr<AudioPluginInstance> plugin, const String& failure) {
                        if (!plugin) {
                            finish(failure);
                            return;
                        }
                        instance = std::move(plugin);
                        testInstrument();
                    });
        });
    }

    void testInstrument() {
        instance->prepareToPlay(48000, 512);
        MemoryBlock state;
        instance->getStateInformation(state);
        instance->setStateInformation(state.getData(), (int) state.getSize());
        AudioBuffer<float> block(jmax(2, instance->getTotalNumOutputChannels()), 512);
        MidiBuffer midi;
        midi.addEvent(MidiMessage::noteOn(1, 60, (uint8) 110), 0);
        float peak = 0;
        for (int i = 0; i < 48; ++i) {
            block.clear();
            if (i == 32) {
                midi.addEvent(MidiMessage::noteOff(1, 60), 0);
            }
            instance->processBlock(block, midi);
            midi.clear();
            peak = jmax(peak, block.getMagnitude(0, 512));
        }
        std::cout << instance->getName() << " peak=" << peak << " state=" << state.getSize()
                << " parameters=" << instance->getParameters().size()
                << " programs=" << instance->getNumPrograms() << std::endl;
        editor = std::make_unique<EditorWindow>(*instance);
        Timer::callAfterDelay(500, [this, peak] {
            finish(peak > 0 && std::isfinite(peak) ? "" : "No valid signal");
        });
    }

    std::unique_ptr<Catalog> catalog;
    std::unique_ptr<AudioPluginInstance> instance;
    std::unique_ptr<EditorWindow> editor;
};

}

START_JUCE_APPLICATION(Daw::Application)
