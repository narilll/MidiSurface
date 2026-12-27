#include "MidiSurfaceApplication.h"

#include "ms/platform_apple/AppGroup.h"

#include <filesystem>
#include <utility>

namespace ms::app {

void MidiSurfaceApplication::initialise(const juce::String& /*commandLine*/) {
    std::filesystem::path exchangeRoot;  // empty: no library sync (macOS, or no App Group)
#ifdef MS_APP_GROUP_ID  // iOS: the container shared with the AUv3 plugin (auv3-design.md §4)
    const auto groupId = platform_apple::resolveAppGroup(MS_APP_GROUP_ID);
    const auto group = juce::File::getContainerForSecurityApplicationGroupIdentifier(groupId);
    if (group != juce::File()) {
        exchangeRoot = group.getFullPathName().toStdString();
    } else {
        juce::Logger::writeToLog("app group unavailable: " + juce::String(groupId));
    }
#endif
    root_ = std::make_unique<CompositionRoot>(nullptr, std::move(exchangeRoot));
}

void MidiSurfaceApplication::shutdown() {
    if (root_) {
        root_->closeProject();
    }
    root_.reset();
}

void MidiSurfaceApplication::suspended() {
    if (root_) {
        root_->suspend();
    }
}

void MidiSurfaceApplication::resumed() {
    if (root_) {
        root_->resume();
    }
}

}  // namespace ms::app
