#include "MidiSurfaceApplication.h"

namespace ms::app {

void MidiSurfaceApplication::initialise(const juce::String& /*commandLine*/) {
    root_ = std::make_unique<CompositionRoot>();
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
