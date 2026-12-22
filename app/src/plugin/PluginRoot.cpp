#include "PluginRoot.h"

#include "ms/application/Haptics.h"
#include "ms/application/KeepAwake.h"
#include "ms/application/NetworkMidiSession.h"
#include "ms/control_engine/BehaviorRegistry.h"
#include "ms/controls/BuiltinControls.h"
#include "ms/design/Theme.h"
#include "ms/foundation/SteadyClock.h"
#ifdef __APPLE__
#include "ms/platform_apple/FileExchangeLock.h"
#endif
#include "ms/presentation/paint/Painters.h"
#include "ms/registry/ControlTypeRegistry.h"
#include "ms/routing/Router.h"
#include "ms/storage/FileProjectRepository.h"
#include "ms/storage/RuntimeStateStore.h"
#include "ms/storage/SettingsStore.h"
#include "ms/ui_juce/platform/JuceAppPaths.h"

#include <algorithm>
#include <string>
#include <system_error>
#include <vector>

namespace ms::app {

namespace {

// The built-in projects the app seeds into the exchange library (kBuiltinProjectIds). A
// shared library gets them from the app, so each instance records them as seeded or it would
// create duplicates that then sync into the app. Existing settings are kept.
void markBuiltinsSeeded(storage::FileSettingsStore& store) {
    auto loaded = store.load();
    auto& done = loaded.settings.seededProjects;
    if (!done) {
        done = std::vector<std::string>{};
    }
    bool changed = false;
    for (const char* id : application::kBuiltinProjectIds) {
        if (std::find(done->begin(), done->end(), id) == done->end()) {
            done->emplace_back(id);
            changed = true;
        }
    }
    if (changed) {
        static_cast<void>(store.save(loaded.settings));
    }
}

}  // namespace

struct PluginRoot::Impl {
    Impl(const std::filesystem::path& groupRoot, std::unique_ptr<application::AppPaths> fallback)
        : backend(clock), shared(!groupRoot.empty()),
          paths(makePaths(groupRoot, std::move(fallback))),
          router(backend, backend, backend, backend),
          settings(paths->settingsDirectory() / "settings.json"),
          runtimeState(paths->stateDirectory()), theme(design::builtinDark()) {
        controls::registerBuiltinControls(types, behaviors);
        presentation::registerBuiltinPainters(painters);
#ifdef __APPLE__
        if (shared) {
            const auto exchange = groupRoot / "Exchange";
            std::error_code ignore;
            std::filesystem::create_directories(exchange / "Projects", ignore);
            lock = std::make_unique<platform_apple::FileExchangeLock>(exchange / ".lock");
            auto guard = std::make_unique<storage::GuardedProjectRepository>(exchange / "Projects",
                                                                             types, *lock);
            guarded = guard.get();
            repository = std::move(guard);
            markBuiltinsSeeded(settings);  // before the facade reads the settings
        }
#endif
        if (!repository) {  // the fallback: the instance's own library, built-ins seeded there
            shared = false;
            repository =
                std::make_unique<storage::FileProjectRepository>(paths->projectsDirectory(), types);
        }
        const auto opened = router.openVirtualPorts("MidiSurface");
        static_cast<void>(opened);  // the host bus cannot fail to open
        facade = std::make_unique<application::AppFacade>(
            application::AppFacade::Deps{*repository, router, types, behaviors, clock, keepAwake,
                                         settings, runtimeState, network, haptics});
    }

    static std::unique_ptr<application::AppPaths>
    makePaths(const std::filesystem::path& groupRoot,
              std::unique_ptr<application::AppPaths> fallback) {
        if (!groupRoot.empty()) {
            return std::make_unique<ui_juce::JuceAppPaths>(groupRoot / "Plugin");
        }
        return fallback ? std::move(fallback) : std::make_unique<ui_juce::JuceAppPaths>();
    }

    // Construction order; destruction runs in reverse (the facade first, then the ports).
    foundation::SteadyClock clock;
    midi_host::HostMidiBackend backend;
    bool shared;
    registry::ControlTypeRegistry types;
    control_engine::BehaviorRegistry behaviors;
    std::unique_ptr<application::AppPaths> paths;
    routing::Router router;
#ifdef __APPLE__
    std::unique_ptr<platform_apple::FileExchangeLock> lock;
#endif
    std::unique_ptr<storage::ProjectRepository> repository;
    storage::GuardedProjectRepository* guarded = nullptr;  // into `repository`, when shared
    application::NoKeepAwake keepAwake;
    storage::FileSettingsStore settings;
    storage::FileRuntimeStateStore runtimeState;
    application::UnavailableNetworkMidiSession network;
    application::NoHaptics haptics;
    design::ResolvedTheme theme;
    presentation::PainterRegistry painters;
    std::unique_ptr<application::AppFacade> facade;
};

PluginRoot::PluginRoot(const std::filesystem::path& groupRoot,
                       std::unique_ptr<application::AppPaths> fallbackPaths)
    : impl_(std::make_unique<Impl>(groupRoot, std::move(fallbackPaths))) {}

PluginRoot::~PluginRoot() = default;

application::AppFacade& PluginRoot::facade() { return *impl_->facade; }

midi_host::HostMidiBackend& PluginRoot::backend() { return impl_->backend; }

const foundation::Clock& PluginRoot::clock() const { return impl_->clock; }

ui_juce::UiDeps PluginRoot::uiDeps() {
    return {*impl_->facade, impl_->types, impl_->theme, impl_->painters,
            impl_->clock,   true,         impl_->shared};
}

storage::GuardedProjectRepository* PluginRoot::guarded() { return impl_->guarded; }

bool PluginRoot::librarySharedWithApp() const { return impl_->shared; }

}  // namespace ms::app
