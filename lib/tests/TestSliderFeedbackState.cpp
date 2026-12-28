#include <catch2/catch_test_macros.hpp>

#include <UI/Presentation/SliderFeedbackState.h>

TEST_CASE("Slider feedback holds the last publication through expiry and identical re-publication",
          "[slider-feedback][presentation][lifecycle]") {
    SliderFeedbackState state;
    REQUIRE(SliderFeedbackState::holdMilliseconds == 2000);
    REQUIRE_FALSE(state.drawsValue);
    REQUIRE_FALSE(state.expire());

    state.publish(0.625f);
    REQUIRE(state.drawsValue);
    REQUIRE(state.currentValue == 0.625f);
    state.publish(0.625f);
    REQUIRE(state.drawsValue);
    REQUIRE(state.expire());
    REQUIRE_FALSE(state.drawsValue);
    REQUIRE(state.currentValue == 0.625f);
    REQUIRE_FALSE(state.expire());

    state.publish(0.625f);
    REQUIRE(state.drawsValue);
    REQUIRE(state.currentValue == 0.625f);
    REQUIRE(state.expire());
    REQUIRE(state.currentValue == 0.625f);
}

TEST_CASE("Slider feedback keeps independent raw indicators including zero without editing a control value",
          "[slider-feedback][presentation][raw-value]") {
    SliderFeedbackState red;
    SliderFeedbackState blue;
    red.publish(0.f);
    blue.publish(1.25f);
    REQUIRE(red.drawsValue);
    REQUIRE(blue.drawsValue);
    REQUIRE(red.expire());
    REQUIRE_FALSE(red.drawsValue);
    REQUIRE(blue.drawsValue);
    REQUIRE(blue.currentValue == 1.25f);
    blue.publish(-0.25f);
    REQUIRE(blue.expire());
    REQUIRE(blue.currentValue == -0.25f);
    REQUIRE(red.currentValue == 0.f);
}
