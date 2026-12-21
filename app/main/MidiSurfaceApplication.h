#pragma once

#include "ms/app/CompositionRoot.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>

namespace ms::app {

class MidiSurfaceApplication final : public juce::JUCEApplication {
public:
    const juce::String getApplicationName() override { return "MidiSurface"; }
    const juce::String getApplicationVersion() override { return MS_APP_VERSION; }
    void initialise(const juce::String& commandLine) override;
    void shutdown() override;
    void suspended() override;
    void resumed() override;

private:
    std::unique_ptr<CompositionRoot> root_;
};

}  // namespace ms::app
