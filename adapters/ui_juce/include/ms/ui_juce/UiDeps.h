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
};

}  // namespace ms::ui_juce
