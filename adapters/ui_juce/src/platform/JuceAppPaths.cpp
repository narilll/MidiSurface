#include "ms/ui_juce/platform/JuceAppPaths.h"

#include <juce_core/juce_core.h>

#include <utility>

namespace ms::ui_juce {

JuceAppPaths::JuceAppPaths() {
#if JUCE_IOS
    const auto base = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory);
#elif JUCE_MAC
    // JUCE's userApplicationDataDirectory is ~/Library on macOS; app data belongs in
    // ~/Library/Application Support/MidiSurface (fast-plan §4 smoke step 10).
    const auto base = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
                          .getChildFile("Application Support");
#else
    const auto base = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory);
#endif
    auto root = base.getChildFile("MidiSurface");
#if JUCE_DEBUG
    // MS_DEBUG_DATA=<dir> (debug builds): screenshot runs use a scratch library, never the user's.
    if (const auto dir = juce::SystemStats::getEnvironmentVariable("MS_DEBUG_DATA", {});
        dir.isNotEmpty()) {
        root = juce::File(dir);
    }
#endif
    root_ = std::filesystem::path(root.getFullPathName().toStdString());
    createDirectories();
}

JuceAppPaths::JuceAppPaths(std::filesystem::path root) : root_(std::move(root)) {
    createDirectories();
}

void JuceAppPaths::createDirectories() const {
    for (const auto* name : {"Projects", "State", "Settings", "Logs"}) {
        std::error_code ignore;
        std::filesystem::create_directories(root_ / name, ignore);
    }
}

std::filesystem::path JuceAppPaths::projectsDirectory() const { return root_ / "Projects"; }

std::filesystem::path JuceAppPaths::stateDirectory() const { return root_ / "State"; }

std::filesystem::path JuceAppPaths::settingsDirectory() const { return root_ / "Settings"; }

std::filesystem::path JuceAppPaths::logsDirectory() const { return root_ / "Logs"; }

}  // namespace ms::ui_juce
