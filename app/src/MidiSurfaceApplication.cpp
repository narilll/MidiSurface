#include "MidiSurfaceApplication.h"

namespace ms::app {

void MidiSurfaceApplication::initialise(const juce::String& /*commandLine*/) {
    root_ = std::make_unique<CompositionRoot>(CompositionRoot::Options{});
}

void MidiSurfaceApplication::shutdown() { root_.reset(); }

}  // namespace ms::app
