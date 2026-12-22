#pragma once

#include "ms/application/AppFacade.h"
#include "ms/application/AppPaths.h"

#include <filesystem>
#include <memory>

namespace ms::app {

// Builds every object of the application and hands each its dependencies through constructors
// (ADR-16). Owns them in construction order, so destruction runs in reverse. Thread: main.
class CompositionRoot {
public:
    // `paths` null: the platform's JuceAppPaths. `exchangeRoot` is the App Group container of the
    // AUv3 mode (iOS); non-empty, it turns on the library sync with <exchangeRoot>/Exchange (design
    // auv3-design.md §4): a pass at launch, on resume, in suspend and every 5 s while active.
    explicit CompositionRoot(std::unique_ptr<application::AppPaths> paths = nullptr,
                             std::filesystem::path exchangeRoot = {});
    ~CompositionRoot();
    CompositionRoot(const CompositionRoot&) = delete;
    CompositionRoot& operator=(const CompositionRoot&) = delete;
    CompositionRoot(CompositionRoot&&) = delete;
    CompositionRoot& operator=(CompositionRoot&&) = delete;

    [[nodiscard]] bool mainWindowVisible() const;
    // The facade the window drives (integration tests act through it).
    [[nodiscard]] application::AppFacade& facade();

    void suspend();
    void resume();
    // Saves the open project and returns to the library (call before destruction). When the save
    // fails, writes a recovery copy: iOS Documents/MidiSurface/Recovery,
    // macOS ~/Documents/MidiSurface Recovery.
    void closeProject();

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace ms::app
