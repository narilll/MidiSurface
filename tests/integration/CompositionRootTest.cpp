#include "ms/app/CompositionRoot.h"

#include "ms/application/AppPaths.h"

#include <catch2/catch_test_macros.hpp>
#include <juce_events/juce_events.h>

#include <filesystem>
#include <random>
#include <string>
#include <utility>

namespace {

class TempPaths final : public ms::application::AppPaths {
public:
    explicit TempPaths(std::filesystem::path root) : root_(std::move(root)) {
        for (const auto* name : {"Projects", "State", "Settings", "Logs"}) {
            std::filesystem::create_directories(root_ / name);
        }
    }
    [[nodiscard]] std::filesystem::path projectsDirectory() const override {
        return root_ / "Projects";
    }
    [[nodiscard]] std::filesystem::path stateDirectory() const override { return root_ / "State"; }
    [[nodiscard]] std::filesystem::path settingsDirectory() const override {
        return root_ / "Settings";
    }
    [[nodiscard]] std::filesystem::path logsDirectory() const override { return root_ / "Logs"; }

private:
    std::filesystem::path root_;
};

}  // namespace

TEST_CASE("CompositionRoot constructs and shuts down cleanly", "[integration]") {
    // Not a JUCE application process: the test brings up the message manager itself. It needs a GUI
    // session with a screen, because the root opens the main window exactly as the application
    // does.
    const juce::ScopedJuceInitialiser_GUI juce;
    // Unique per run: concurrent test processes share the temp directory.
    const auto dir = std::filesystem::temp_directory_path() /
                     ("ms-composition-root-test-" + std::to_string(std::random_device{}()));
    {
        ms::app::CompositionRoot root(std::make_unique<TempPaths>(dir));
        REQUIRE(root.mainWindowVisible());
        root.suspend();
        root.resume();
        root.closeProject();
    }  // the destructor is the shutdown; sanitizers and JUCE's leak detector watch it
    std::filesystem::remove_all(dir);
}
