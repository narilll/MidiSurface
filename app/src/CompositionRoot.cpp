#include "ms/app/CompositionRoot.h"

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
    explicit Impl(std::unique_ptr<application::AppPaths> p)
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
        window = std::make_unique<MainWindow>(
            ui_juce::UiDeps{facade, types, theme, painters, clock}, bundledTypefaces());
        window->setVisible(true);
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
    std::unique_ptr<MainWindow> window;
};

CompositionRoot::CompositionRoot(std::unique_ptr<application::AppPaths> paths)
    : impl_(std::make_unique<Impl>(std::move(paths))) {}

CompositionRoot::~CompositionRoot() = default;

bool CompositionRoot::mainWindowVisible() const { return impl_->window->isVisible(); }

application::AppFacade& CompositionRoot::facade() { return impl_->facade; }

void CompositionRoot::suspend() { impl_->facade.suspend(); }

void CompositionRoot::resume() { impl_->facade.resume(); }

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
