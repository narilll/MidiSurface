#include "ms/presentation/paint/DrawList.h"
#include "ms/presentation/paint/Scene.h"
#include "ms/ui_juce/platform/JuceAppPaths.h"
#include "ms/ui_juce/render/Render.h"

#include <catch2/catch_test_macros.hpp>
#include <juce_gui_basics/juce_gui_basics.h>

#include <filesystem>
#include <numbers>

using namespace ms;
using namespace ms::presentation;

TEST_CASE("adapter: renderScene draws a knob scene into an image", "[adapter][ui_juce]") {
    const juce::ScopedJuceInitialiser_GUI juceInit;
    const design::Rgba background{10, 20, 30, 255};
    const design::Rgba amber{255, 178, 36, 255};

    SurfaceScene scene;
    scene.background = background;
    ControlVisual knob;
    knob.frame = {10, 10, 80, 80};
    knob.drawList.commands.emplace_back(draw::Ellipse{{4, 4, 72, 72}, Stroke{amber, 2.F}});
    knob.drawList.commands.emplace_back(
        draw::Arc{{40, 40}, 30, 0.F, std::numbers::pi_v<float> * 1.5F, Stroke{amber, 6.F}});
    knob.drawList.commands.emplace_back(draw::Line{{40, 40}, {40, 14}, Stroke{amber, 2.F}});
    knob.drawList.commands.emplace_back(draw::RoundedRectangle{{30, 60, 20, 6}, 4.F, Fill{amber}});
    knob.drawList.commands.emplace_back(draw::Text{
        {0, 60, 80, 20}, "Cutoff", FontSpec{12.F, FontWeight::semibold}, amber, TextAlign::center});
    scene.controls.push_back(knob);

    juce::Image const image(juce::Image::ARGB, 100, 100, true);
    {
        juce::Graphics g(image);
        ui_juce::renderScene(g, scene);
    }
    CHECK(image.getPixelAt(1, 1) == ui_juce::toColour(background));
    // The arc starts at 12 o'clock: the top of the ring at (10 + 40, 10 + 40 - 30) is painted.
    CHECK(image.getPixelAt(50, 20) != ui_juce::toColour(background));
}

TEST_CASE("adapter: JuceAppPaths directories exist after construction", "[adapter][ui_juce]") {
    const ui_juce::JuceAppPaths paths;
    for (const auto& dir : {paths.projectsDirectory(), paths.stateDirectory(),
                            paths.settingsDirectory(), paths.logsDirectory()}) {
        CHECK(std::filesystem::is_directory(dir));
    }
}
