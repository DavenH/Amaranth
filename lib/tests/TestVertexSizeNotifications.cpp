#include <array>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <App/Settings.h>
#include <App/SingletonAccessor.h>
#include <App/SingletonRepo.h>
#include <App/VertexSizeListener.h>
#include <UI/Panels/Panel.h>

namespace {

class NotificationRepo : public SingletonRepo {
public:
    ~NotificationRepo() override {
        clearSingletons();
        hashes.clear();
    }
};

class Observer :
        public SingletonAccessor
    ,   public VertexSizeListener {
public:
    Observer(SingletonRepo& repo, int id, std::vector<int>& notifications) :
            SingletonAccessor (&repo, juce::String(id))
        ,   id                (id)
        ,   notifications     (notifications) {
    }

    void vertexSizeChanged() override {
        notifications.push_back(id);
    }

private:
    int id;
    std::vector<int>& notifications;
};

class VertexDisplayPanel : public Panel {
public:
    explicit VertexDisplayPanel(SingletonRepo& repo) :
            SingletonAccessor (&repo, "VertexDisplayPanel")
        ,   Panel             (&repo, "VertexDisplayPanel") {
    }

    void drawDepthLinesAndVerts() override {}

    std::array<float, 4> radii() const {
        return { vertexWhiteRadius, vertexSelectedRadius, vertexBlackRadius, vertexHighlightRadius };
    }

    void clearDisplayChanges() {
        pendingScaleUpdate = false;
        pendingDeformUpdate = false;
        getDirtyState().clear();
    }

    bool scaleUpdatePending() const { return pendingScaleUpdate; }
    bool deformationUpdatePending() const { return pendingDeformUpdate; }
};

}

TEST_CASE("Repository vertex-size broadcasts preserve owned and external registration order without panels",
          "[repository][vertex-size-notifications]") {
    std::vector<int> notifications;
    NotificationRepo repo;
    repo.setSuppressSavableAutoRegistration(true);
    Observer external(repo, 2, notifications);
    repo.add(new Observer(repo, 1, notifications), 20);
    repo.addExternal(&external, -20);
    repo.add(new SingletonAccessor(&repo, "NonVisualClient"));
    repo.add(new Observer(repo, 3, notifications), -10);
    repo.init();

    auto* messages = juce::MessageManager::getInstanceWithoutCreating();
    repo.resizeVertices();
    repo.resizeVertices();
    REQUIRE(notifications == std::vector<int> { 1, 2, 3, 1, 2, 3 });
    REQUIRE(juce::MessageManager::getInstanceWithoutCreating() == messages);
}

TEST_CASE("Repository vertex-size broadcasts retain real panel radii and scale-resource invalidation",
          "[repository][vertex-size-notifications][panel-consumer]") {
    NotificationRepo repo;
    auto* settings = new Settings(&repo);
    repo.add(settings);
    settings->getGlobalSetting(AppSettings::PointSizeScale) = ScaleSizes::ScaleSmall;
    auto* panel = new VertexDisplayPanel(repo);
    repo.add(panel);

    struct Expected {
        int scale;
        std::array<float, 4> radii;
    };
    const Expected states[] {
        { ScaleSizes::ScaleSmall, { 2.f, 3.f, 5.f, 7.f } },
        { ScaleSizes::ScaleMed, { 4.f, 5.f, 8.f, 11.f } },
        { ScaleSizes::ScaleLarge, { 6.f, 7.f, 11.f, 15.f } }
    };
    for (const auto& state : states) {
        settings->getGlobalSetting(AppSettings::PointSizeScale) = state.scale;
        panel->clearDisplayChanges();
        repo.resizeVertices();
        REQUIRE(panel->radii() == state.radii);
        REQUIRE(panel->scaleUpdatePending());
        REQUIRE(panel->deformationUpdatePending());
        REQUIRE(panel->isDirty(PanelDirtyState::Flag::StaticVisual));
        REQUIRE(panel->isDirty(PanelDirtyState::Flag::Resource));
        REQUIRE_FALSE(panel->isDirty(PanelDirtyState::Flag::Full));
    }

    panel->setInterceptPointScale(1.5f);
    settings->getGlobalSetting(AppSettings::PointSizeScale) = ScaleSizes::ScaleMed;
    panel->clearDisplayChanges();
    repo.resizeVertices();
    REQUIRE(panel->radii() == std::array<float, 4> { 6.f, 7.5f, 12.f, 16.5f });
    REQUIRE(panel->scaleUpdatePending());
    REQUIRE(panel->deformationUpdatePending());
}
