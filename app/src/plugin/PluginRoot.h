#pragma once

#include "ms/application/AppFacade.h"
#include "ms/application/AppPaths.h"
#include "ms/foundation/Clock.h"
#include "ms/midi_host/HostMidiBackend.h"
#include "ms/storage/GuardedProjectRepository.h"
#include "ms/ui_juce/UiDeps.h"

#include <filesystem>
#include <memory>

namespace ms::app {

// The composition root of one AUv3 plug-in instance (design auv3-design.md §4, §5): its own
// facade, Router over a HostMidiBackend, Engine, settings and state stores, built like
// CompositionRoot::Impl; N instances in one process share nothing but the files. Thread: main
// (the host bus ports are the processor's, see PluginProcessor).
//  - `groupRoot` non-empty (the App Group container): the library is <group>/Exchange/Projects
//    behind a GuardedProjectRepository and a FileExchangeLock, settings and values live in
//    <group>/Plugin/{Settings,State}, and the built-in projects count as already seeded (the app
//    seeds them).
//  - `groupRoot` empty (App Groups unavailable): no sync; the library is `fallbackPaths`'
//    (null: JuceAppPaths, the appex container) with the built-ins seeded there.
class PluginRoot {
public:
    explicit PluginRoot(const std::filesystem::path& groupRoot,
                        std::unique_ptr<application::AppPaths> fallbackPaths = nullptr);
    ~PluginRoot();
    PluginRoot(const PluginRoot&) = delete;
    PluginRoot& operator=(const PluginRoot&) = delete;
    PluginRoot(PluginRoot&&) = delete;
    PluginRoot& operator=(PluginRoot&&) = delete;

    [[nodiscard]] application::AppFacade& facade();
    [[nodiscard]] midi_host::HostMidiBackend& backend();
    [[nodiscard]] const foundation::Clock& clock() const;
    // What the editor's views need.
    [[nodiscard]] ui_juce::UiDeps uiDeps();
    // The exchange library's repository; null in the fallback (an own, unshared library).
    [[nodiscard]] storage::GuardedProjectRepository* guarded();
    // false: the fallback; Settings says "Library not shared with the app" (UiDeps::libraryShared).
    [[nodiscard]] bool librarySharedWithApp() const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace ms::app
