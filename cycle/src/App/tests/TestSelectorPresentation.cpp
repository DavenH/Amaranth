#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <App/AppConstants.h>
#include <App/EditWatcher.h>
#include <App/MeshLibrary.h>
#include <App/SingletonRepo.h>
#include <UI/MiscGraphics.h>
#include <Util/Util.h>

#include "../../UI/Widgets/Controls/LayerSelectionClient.h"
#include "../../UI/Widgets/Controls/LayerSelectorPanel.h"
#include "../../UI/Widgets/Controls/SelectorPanel.h"

namespace {

struct PaintHarness {
    PaintHarness() : constants(&repo), graphics(&repo) {
        repo.addExternal(&constants);
        repo.addExternal(&graphics);
      #if JUCE_WINDOWS
        constants.setConstant(Constants::FontFace, juce::String("Verdana"));
      #elif JUCE_MAC
        constants.setConstant(Constants::FontFace, juce::String("Helvetica"));
      #else
        constants.setConstant(Constants::FontFace, juce::String("Ubuntu"));
      #endif
        graphics.init();
    }

    juce::ScopedJuceInitialiser_GUI gui;
    SingletonRepo repo;
    AppConstants constants;
    MiscGraphics graphics;
};

struct Selector final : SelectorPanel {
    Selector(SingletonRepo* repo, int count, int current, int preview) : SelectorPanel(repo), count(count) {
        currentIndex = current;
        inputState.indexDragged = preview;
    }
    int getSize() override { return count; }
    int getCurrentIndexExternal() override { return currentIndex; }
    void selectionChanged() override {}
    int count;
};

struct MenuLookAndFeel final : juce::LookAndFeel_V4 {
    juce::Component* getParentComponentForMenuOptions(const juce::PopupMenu::Options& options) override {
        target = options.getTargetScreenArea();
        component = options.getTargetComponent();
        ++calls;
        return juce::LookAndFeel_V4::getParentComponentForMenuOptions(options);
    }

    juce::Rectangle<int> target;
    juce::Component* component {};
    int calls {};
};

struct MenuLookAndFeelScope {
    explicit MenuLookAndFeelScope(MenuLookAndFeel& lookAndFeel) : previous(&juce::LookAndFeel::getDefaultLookAndFeel()) {
        juce::LookAndFeel::setDefaultLookAndFeel(&lookAndFeel);
    }
    ~MenuLookAndFeelScope() {
        juce::PopupMenu::dismissAllActiveMenus();
        juce::MessageManager::getInstance()->runDispatchLoopUntil(10);
        juce::LookAndFeel::setDefaultLookAndFeel(previous);
    }
    juce::LookAndFeel* previous;
};

// Frozen SelectorPanel::paint from 300267c1. No shared presentation is consumed.
void originalPaint(juce::Graphics& g, MiscGraphics& graphics, int width, int height, int candidate, int count) {
    const auto arrows = graphics.getIcon(6, 6);
    const auto top = arrows.getClippedImage({ 0, 0, 11, 7 });
    const auto bottom = arrows.getClippedImage({ 0, 7, 11, 7 });
    const bool smallCandidate = candidate > 8;
    const bool smallList = count > 9;
    const juce::String current(candidate + 1);
    const juce::Font font(juce::FontOptions(smallCandidate ? 11 : 13));
    const int textWidth = int(Util::getStringWidth(font, current));
    g.setFont(font);
    g.setColour(juce::Colour::greyLevel(smallCandidate ? 0.8f : 0.74f));
    g.drawSingleLineText(current, (width - textWidth) / 2 + (smallCandidate ? -6 : smallList ? -6 : 1), height / 2 + 3);
    g.setFont(*graphics.getSilkscreen());
    g.setColour(juce::Colour::greyLevel(0.45f));
    g.drawSingleLineText(juce::String(count), width - (smallCandidate ? 11 : smallList ? 12 : 7), height / 2 + 3);
    g.setColour(juce::Colours::white);
    g.drawImageAt(top, (width - top.getWidth()) / 2, 0);
    g.drawImageAt(bottom, (width - top.getWidth()) / 2, 3 * height / 4 - 2);
}

}

TEST_CASE("C1 selector delegation matches the frozen original pixels including preview and large layer counts",
          "[cycle][selector][presentation][original-oracle]") {
    PaintHarness harness;
    struct Sample { int width; int height; int count; int current; int preview; };
    const Sample samples[] {
        { 24, 36, 1, 0, 0 }, { 24, 36, 9, 8, 0 }, { 24, 36, 10, 8, 1 },
        { 24, 36, 11, 2, 0 }, { 32, 36, 123, 95, 5 }, { 17, 19, 20, 10, -5 }, { 7, 9, 3, 1, 1 }
    };
    for (const auto& sample : samples) {
        Selector selector(&harness.repo, sample.count, sample.current, sample.preview);
        selector.setSize(sample.width, sample.height);
        juce::Image actual(juce::Image::ARGB, sample.width, sample.height, true, juce::SoftwareImageType());
        juce::Image expected(juce::Image::ARGB, sample.width, sample.height, true, juce::SoftwareImageType());
        juce::Graphics actualGraphics(actual);
        juce::Graphics expectedGraphics(expected);
        actualGraphics.fillAll(juce::Colour(0xff303030));
        expectedGraphics.fillAll(juce::Colour(0xff303030));
        selector.paint(actualGraphics);
        originalPaint(expectedGraphics, harness.graphics, sample.width, sample.height,
                      sample.current + sample.preview, sample.count);
        for (int y = 0; y < sample.height; ++y) {
            for (int x = 0; x < sample.width; ++x) {
                CAPTURE(sample.width, sample.height, sample.count, sample.current, sample.preview, x, y);
                REQUIRE(actual.getPixelAt(x, y) == expected.getPixelAt(x, y));
            }
        }
    }
}

TEST_CASE("C1 selector context menu anchors its actual popup options at a non-origin screen click",
          "[cycle][selector][menu][anchor]") {
    PaintHarness harness;
    MenuLookAndFeel lookAndFeel;
    juce::Component host;
    Selector selector(&harness.repo, 3, 1, 0);
    host.setBounds(250, 150, 300, 200);
    host.addAndMakeVisible(selector);
    selector.setBounds(40, 80, 24, 36);
    MenuLookAndFeelScope menuScope(lookAndFeel);
    const juce::Point<float> position(13.f, 11.f);
    const juce::Time time(100);
    const juce::MouseEvent click(juce::Desktop::getInstance().getMainMouseSource(), position,
            juce::ModifierKeys::rightButtonModifier, 1.f, 0.f, 0.f, 0.f, 0.f,
            &selector, &selector, time, position, time, 1, false);
    const auto screen = selector.localPointToGlobal(position.toInt());
    selector.mouseDown(click);
    REQUIRE(lookAndFeel.calls > 0);
    REQUIRE(lookAndFeel.component == &selector);
    REQUIRE(lookAndFeel.target == juce::Rectangle<int>(screen.x, screen.y, 1, 1));
    REQUIRE(screen.x > 250);
    REQUIRE(screen.y > 150);
    REQUIRE(selector.getCurrentIndex() == 1);
}

TEST_CASE("C1 layer moves establish the cached destination before reconciliation and retain completed move facts",
          "[cycle][selector][layer-move][lifecycle]") {
    for (bool redirect : { false, true }) {
        CAPTURE(redirect);
        PaintHarness harness;
        EditWatcher watcher(&harness.repo);
        MeshLibrary library(&harness.repo);
        harness.repo.addExternal(&watcher);
        harness.repo.addExternal(&library);
        library.addGroup(MeshLibrary::TypeMesh);
        for (int index = 0; index < 3; ++index) {
            REQUIRE(library.addLayer(0));
            library.getProps(0, index)->mode = index;
        }
        struct Client final : LayerSelectionClient {
            Client(SingletonRepo& repo, MeshLibrary& library) :
                    LayerSelectionClient (&repo)
                ,   library              (library) {}
            int getLayerType() override { return 0; }
            void layerChanged() override { callbackModes.push_back(library.getCurrentProps(0)->mode); }
            MeshLibrary& library;
            std::vector<int> callbackModes;
        } client(harness.repo, library);
        LayerSelectorPanel selector(&harness.repo, &client);
        struct Reconcile final : MeshLibrary::Listener {
            Reconcile(MeshLibrary& library, LayerSelectorPanel& selector, bool redirect) :
                    library  (library)
                ,   selector (selector)
                ,   redirect (redirect) {}
            void layerChanged(int, int, MeshLibrary::ChangeCause cause, int) override {
                selector.refresh();
                if (redirect && cause == MeshLibrary::ChangeCause::Reorder) {
                    library.setCurrentIndex(0, 2);
                }
            }
            MeshLibrary& library;
            LayerSelectorPanel& selector;
            bool redirect;
        } reconcile(library, selector, redirect);
        const auto subscription = library.subscribe(reconcile);

        const auto result = selector.moveCurrentLayer(true);

        REQUIRE(result.status == MeshLibrary::LayerMoveResult::Status::Moved);
        REQUIRE(result.currentTarget.generation == library.getLoadGeneration());
        REQUIRE(result.currentTarget.layer == 1);
        REQUIRE(selector.getCurrentIndex() == (redirect ? 2 : 1));
        REQUIRE(client.callbackModes == std::vector<int> { redirect ? 2 : 0 });
        REQUIRE(library.isCurrentLayerTarget(result.currentTarget) == !redirect);
        // Same-document callers retain the successful edit fact even when a
        // later synchronous selection makes the returned render target stale.
        watcher.setHaveEditedWithoutUndo(result.status == MeshLibrary::LayerMoveResult::Status::Moved);
        REQUIRE(watcher.getHaveEdited());
    }
}
