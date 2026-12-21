#pragma once

#include "ms/application/AppPaths.h"

#include <filesystem>

namespace ms::ui_juce {

// ~/Library/Application Support/MidiSurface/{Projects,State,Settings,Logs} on macOS,
// userDocumentsDirectory/... on iOS; the directories exist after construction (WP-11).
class JuceAppPaths final : public application::AppPaths {
public:
    JuceAppPaths();

    [[nodiscard]] std::filesystem::path projectsDirectory() const override;
    [[nodiscard]] std::filesystem::path stateDirectory() const override;
    [[nodiscard]] std::filesystem::path settingsDirectory() const override;
    [[nodiscard]] std::filesystem::path logsDirectory() const override;

private:
    std::filesystem::path root_;
};

}  // namespace ms::ui_juce
