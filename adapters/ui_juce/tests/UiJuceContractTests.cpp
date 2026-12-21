#include "ms/ui_juce/UiDeps.h"
#include "ms/ui_juce/connections/Connections.h"
#include "ms/ui_juce/editor/EditorView.h"
#include "ms/ui_juce/library/LibraryView.h"
#include "ms/ui_juce/notices/NoticeOverlay.h"
#include "ms/ui_juce/performance/PerformanceView.h"
#include "ms/ui_juce/platform/JuceAppPaths.h"
#include "ms/ui_juce/platform/JuceKeepAwake.h"
#include "ms/ui_juce/render/Render.h"

#include <catch2/catch_test_macros.hpp>

#include <type_traits>

using namespace ms::ui_juce;

TEST_CASE("contract: ui_juce headers compile", "[unit][ui_juce]") {
    STATIC_REQUIRE(std::is_base_of_v<juce::Component, PerformanceView>);
    STATIC_REQUIRE(std::is_base_of_v<juce::Component, EditorView>);
    STATIC_REQUIRE(std::is_constructible_v<LibraryView, UiDeps>);
    STATIC_REQUIRE(std::is_base_of_v<juce::Component, NoticeOverlay>);
    STATIC_REQUIRE(std::is_base_of_v<ms::application::AppPaths, JuceAppPaths>);
    STATIC_REQUIRE(std::is_base_of_v<ms::application::KeepAwake, JuceKeepAwake>);
    const ms::design::Rgba amber{255, 178, 36, 255};
    CHECK(toColour(amber).getRed() == amber.r);
}
