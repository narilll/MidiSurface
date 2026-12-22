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

TEST_CASE("adapter: the backdrop image is fitted, dimmed and drawn under the controls",
          "[adapter][ui_juce]") {
    const juce::ScopedJuceInitialiser_GUI juceInit;
    // A 4x2 solid red PNG, base64-encoded the way the editor stores it.
    juce::Image red(juce::Image::RGB, 4, 2, true);
    {
        juce::Graphics g(red);
        g.fillAll(juce::Colour(255, 0, 0));
    }
    juce::MemoryOutputStream png;
    juce::PNGImageFormat().writeImageToStream(red, png);

    SurfaceScene scene;
    scene.background = {0, 0, 255, 255};
    scene.layout.canvasRect = {0, 0, 100, 100};
    scene.backdrop.image = std::make_shared<const std::string>(
        juce::Base64::toBase64(png.getData(), png.getDataSize()).toStdString());
    scene.backdrop.dimColour = {0, 0, 0, 0};
    ui_juce::BackdropCache cache;
    const auto draw = [&] {
        juce::Image image(juce::Image::ARGB, 100, 100, true);
        juce::Graphics g(image);
        ui_juce::renderScene(g, scene, &cache);
        return image;
    };
    scene.backdrop.fit = model::BackgroundFit::cover;
    CHECK(draw().getPixelAt(50, 5) == juce::Colour(255, 0, 0));  // covers the whole canvas
    scene.backdrop.fit = model::BackgroundFit::contain;
    const auto contained = draw();  // 100x50 centred: bands above and below show the colour
    CHECK(contained.getPixelAt(50, 50) == juce::Colour(255, 0, 0));
    CHECK(contained.getPixelAt(50, 5) == juce::Colour(0, 0, 255));
    scene.backdrop.dimColour = {0, 0, 0, 255};
    CHECK(draw().getPixelAt(50, 50) == juce::Colour(0, 0, 0));
}

TEST_CASE("adapter: JuceAppPaths directories exist after construction", "[adapter][ui_juce]") {
    const ui_juce::JuceAppPaths paths;
    for (const auto& dir : {paths.projectsDirectory(), paths.stateDirectory(),
                            paths.settingsDirectory(), paths.logsDirectory()}) {
        CHECK(std::filesystem::is_directory(dir));
    }
}

TEST_CASE("adapter: JuceAppPaths(root) puts the four directories under root",
          "[adapter][ui_juce]") {
    const auto root = std::filesystem::temp_directory_path() / "ms_juce_paths_root_test";
    std::filesystem::remove_all(root);
    {
        const ui_juce::JuceAppPaths paths(root);
        CHECK(paths.projectsDirectory() == root / "Projects");
        CHECK(paths.settingsDirectory() == root / "Settings");
        for (const auto& dir : {paths.projectsDirectory(), paths.stateDirectory(),
                                paths.settingsDirectory(), paths.logsDirectory()}) {
            CHECK(std::filesystem::is_directory(dir));
        }
    }
    std::filesystem::remove_all(root);
}
