#pragma once

#include "ms/application/AppFacade.h"
#include "ms/design/Theme.h"
#include "ms/foundation/Clock.h"
#include "ms/presentation/paint/Painters.h"
#include "ms/registry/ControlTypeRegistry.h"

namespace ms::ui_juce {

// What every view needs; shared by WP-11 and WP-12, owned by the integrator. Everything referenced
// outlives the views.
struct UiDeps {
    application::AppFacade& facade;
    const registry::ControlTypeRegistry& types;
    const design::ResolvedTheme& theme;
    const presentation::PainterRegistry& painters;
    const foundation::Clock& clock;
    // The views run inside a host (AUv3 plug-in): no endpoint choice, no Connections, no document
    // pickers, no display safe area (design §6). Injected by the composition root.
    bool hosted = false;
    // Hosted only: false when the plug-in's library is its own (no App Group); Settings says so.
    bool libraryShared = true;
};

}  // namespace ms::ui_juce
