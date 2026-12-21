#include "ms/ui_juce/platform/JuceAppPaths.h"

// ponytail: contract stub, WP-11 replaces it

namespace ms::ui_juce {

JuceAppPaths::JuceAppPaths() = default;

std::filesystem::path JuceAppPaths::projectsDirectory() const { return root_; }

std::filesystem::path JuceAppPaths::stateDirectory() const { return root_; }

std::filesystem::path JuceAppPaths::settingsDirectory() const { return root_; }

std::filesystem::path JuceAppPaths::logsDirectory() const { return root_; }

}  // namespace ms::ui_juce
