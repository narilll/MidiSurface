#include "ms/ui_juce/platform/JuceAppPaths.h"

#include <juce_core/juce_core.h>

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
    const auto root = base.getChildFile("MidiSurface");
    root_ = std::filesystem::path(root.getFullPathName().toStdString());
    for (const auto* name : {"Projects", "State", "Settings", "Logs"}) {
        (void)root.getChildFile(name).createDirectory();
    }
}

std::filesystem::path JuceAppPaths::projectsDirectory() const { return root_ / "Projects"; }

std::filesystem::path JuceAppPaths::stateDirectory() const { return root_ / "State"; }

std::filesystem::path JuceAppPaths::settingsDirectory() const { return root_ / "Settings"; }

std::filesystem::path JuceAppPaths::logsDirectory() const { return root_ / "Logs"; }

}  // namespace ms::ui_juce
