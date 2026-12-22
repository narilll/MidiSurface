#include "ms/app/CompositionRoot.h"

#include "LibrarySync.h"
#include "MainWindow.h"

#include "ms/application/AppFacade.h"
#include "ms/application/AppPaths.h"
#include "ms/application/NetworkMidiSession.h"
#include "ms/control_engine/BehaviorRegistry.h"
#include "ms/controls/BuiltinControls.h"
#include "ms/design/Theme.h"
#include "ms/foundation/SteadyClock.h"
#include "ms/midi_juce/JuceMidiBackend.h"
#ifdef __APPLE__
#include "ms/platform_apple/AppleHaptics.h"
#include "ms/platform_apple/AppleNetworkMidiSession.h"
#include "ms/platform_apple/CoreMidiBackend.h"
#include "ms/platform_apple/FileExchangeLock.h"
#endif
#include "ms/presentation/paint/Painters.h"
#include "ms/registry/ControlTypeRegistry.h"
#include "ms/routing/Router.h"
#include "ms/storage/FileProjectRepository.h"
#include "ms/storage/RuntimeStateStore.h"
#include "ms/storage/SettingsStore.h"
#include "ms/ui_juce/platform/JuceAppPaths.h"
#include "ms/ui_juce/platform/JuceKeepAwake.h"

#include <juce_core/juce_core.h>

#include <MsFonts.h>

namespace ms::app {

namespace {

juce::Typeface::Ptr face(const char* data, int size) {
    return juce::Typeface::createSystemTypefaceFor(data, static_cast<std::size_t>(size));
}

// The bundled faces (ADR-20), embedded from app/resources/fonts by juce_add_binary_data.
ui_juce::Typefaces bundledTypefaces() {
    return {
        face(MsFonts::BarlowSemiCondensedMedium_ttf, MsFonts::BarlowSemiCondensedMedium_ttfSize),
        face(MsFonts::BarlowSemiCondensedSemiBold_ttf,
             MsFonts::BarlowSemiCondensedSemiBold_ttfSize),
        face(MsFonts::JetBrainsMonoMedium_ttf, MsFonts::JetBrainsMonoMedium_ttfSize),
        face(MsFonts::JetBrainsMonoBold_ttf, MsFonts::JetBrainsMonoBold_ttfSize)};
}

}  // namespace

// Member order is the construction order of ARCHITECTURE.md §5.19; destruction runs in reverse
// (window first, then the facade it observes, then the ports).
struct CompositionRoot::Impl {
    Impl(std::unique_ptr<application::AppPaths> p, const std::filesystem::path& exchangeRoot)
        : paths(p ? std::move(p) : std::make_unique<ui_juce::JuceAppPaths>()),
          router(backend, backend, backend, backend), repository(paths->projectsDirectory(), types),
          settings(paths->settingsDirectory() / "settings.json"),
          runtimeState(paths->stateDirectory()),
          facade(application::AppFacade::Deps{repository, router, types, behaviors, clock,
                                              keepAwake, settings, runtimeState, network, haptics}),
          theme(design::builtinDark()) {
        const auto opened = router.openVirtualPorts("MidiSurface");
        if (!opened.ok()) {
            DBG("virtual MIDI ports unavailable: " << opened.error().message);
        }
        controls::registerBuiltinControls(types, behaviors);
        presentation::registerBuiltinPainters(painters);
#ifdef __APPLE__
        if (!exchangeRoot.empty()) {  // before the first view lists the projects
            const auto exchange = exchangeRoot / "Exchange";
            std::error_code ignore;
            std::filesystem::create_directories(exchange / "Projects", ignore);
            exchangeLock = std::make_unique<platform_apple::FileExchangeLock>(exchange / ".lock");
            sync = std::make_unique<LibrarySync>(
                LibrarySync::Folders{paths->projectsDirectory(), exchange / "Projects",
                                     paths->stateDirectory() / "exchange-ledger.json"},
                *exchangeLock, types,
                [this]() -> std::optional<model::ProjectId> {
                    if (facade.mode() == application::Mode::library) {
                        return std::nullopt;
                    }
                    return facade.project().id;  // the open project is skipped by a pass
                },
                [this] {
                    if (window) {
                        window->libraryChanged();
                    }
                });
            sync->run();
        }
#else
        static_cast<void>(exchangeRoot);
#endif
        window = std::make_unique<MainWindow>(
            ui_juce::UiDeps{facade, types, theme, painters, clock}, bundledTypefaces());
        window->setVisible(true);
#ifdef __APPLE__
        if (sync) {
            sync->start();
        }
#endif
    }

    foundation::SteadyClock clock;
#ifdef __APPLE__
    // CoreMIDI directly: JUCE's lists leave out the network session (CoreMidiBackend.h).
    platform_apple::CoreMidiBackend backend;
#else
    midi_juce::JuceMidiBackend backend;
#endif
    registry::ControlTypeRegistry types;
    control_engine::BehaviorRegistry behaviors;
    std::unique_ptr<application::AppPaths> paths;
    routing::Router router;
    storage::FileProjectRepository repository;
    ui_juce::JuceKeepAwake keepAwake;
    storage::FileSettingsStore settings;
    storage::FileRuntimeStateStore runtimeState;
#ifdef __APPLE__
    platform_apple::AppleNetworkMidiSession network;
#else
    application::UnavailableNetworkMidiSession network;
#endif
#ifdef __APPLE__
    platform_apple::AppleHaptics haptics;
#else
    application::NoHaptics haptics;
#endif
    application::AppFacade facade;
    design::ResolvedTheme theme;
    presentation::PainterRegistry painters;
#ifdef __APPLE__
    std::unique_ptr<platform_apple::FileExchangeLock> exchangeLock;
    std::unique_ptr<LibrarySync> sync;  // after the facade it reads, before the window it notifies
#endif
    std::unique_ptr<MainWindow> window;
};

CompositionRoot::CompositionRoot(std::unique_ptr<application::AppPaths> paths,
                                 std::filesystem::path exchangeRoot)
    : impl_(std::make_unique<Impl>(std::move(paths), exchangeRoot)) {}

CompositionRoot::~CompositionRoot() = default;

bool CompositionRoot::mainWindowVisible() const { return impl_->window->isVisible(); }

application::AppFacade& CompositionRoot::facade() { return impl_->facade; }

void CompositionRoot::suspend() {
    impl_->facade.suspend();  // saves the open project first
#ifdef __APPLE__
    if (impl_->sync) {
        impl_->sync->stop();
        impl_->sync->run();  // synchronous: the process may be suspended right after
    }
#endif
}

void CompositionRoot::resume() {
    impl_->facade.resume();
#ifdef __APPLE__
    if (impl_->sync) {
        impl_->sync->run();
        impl_->sync->start();
    }
#endif
}

void CompositionRoot::closeProject() {
    // Moving the focus commits an inspector field typed into but not yet committed.
    if (auto* focused = juce::Component::getCurrentlyFocusedComponent()) {
        focused->giveAwayKeyboardFocus();
    }
    auto& facade = impl_->facade;
    if (facade.closeProject().ok()) {
        return;
    }
    // The save failed and the app is quitting: keep the edits in a recovery copy. On iOS it sits
    // in Documents/MidiSurface/Recovery, which the Files app shows.
#if JUCE_IOS
    const auto dir = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
                         .getChildFile("MidiSurface/Recovery");
#else
    const auto dir = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
                         .getChildFile("MidiSurface Recovery");
#endif
    static_cast<void>(dir.createDirectory());
    storage::FileProjectRepository recovery(dir.getFullPathName().toStdString(), impl_->types);
    if (const auto saved = recovery.save(facade.project()); !saved.ok()) {
        DBG("recovery copy failed: " << saved.error().message);
    }
}

}  // namespace ms::app
