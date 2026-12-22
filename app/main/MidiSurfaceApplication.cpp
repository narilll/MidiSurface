#include "MidiSurfaceApplication.h"

namespace ms::app {

void MidiSurfaceApplication::initialise(const juce::String& /*commandLine*/) {
    root_ = std::make_unique<CompositionRoot>();
#ifdef MS_APP_GROUP_ID  // AUv3 spike S4: write a file the plugin reads
    const auto dir = juce::File::getContainerForSecurityApplicationGroupIdentifier(MS_APP_GROUP_ID);
    const bool ok = dir != juce::File() &&
                    dir.getChildFile("probe-app.txt")
                        .replaceWithText(juce::Time::getCurrentTime().toString(true, true));
    juce::Logger::writeToLog(ok ? "app group OK " + dir.getFullPathName()
                                : "app group FAIL " MS_APP_GROUP_ID);
#endif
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
