#pragma once

#include "ms/application/AppFacade.h"
#include "ms/control_engine/InputEvents.h"
#include "ms/design/Theme.h"
#include "ms/foundation/Clock.h"
#include "ms/foundation/Geometry.h"
#include "ms/foundation/TimePoint.h"
#include "ms/presentation/paint/Painters.h"
#include "ms/registry/ControlTypeRegistry.h"

namespace ms::presentation {

// Shared by the performance (WP-09) and editor (WP-10) models; owned by the integrator.

// One pointer sample from the view, in viewport pt.
struct PointerInput {
    control_engine::PointerId id = 0;
    control_engine::PointerPhase phase = control_engine::PointerPhase::down;
    foundation::Point position;  // viewport pt
    foundation::TimePoint time;
    control_engine::PointerKind kind = control_engine::PointerKind::mouse;
    control_engine::Modifiers modifiers;
};

// Everything referenced outlives the model.
struct ModelDeps {
    application::AppFacade& facade;
    const registry::ControlTypeRegistry& types;
    const design::ResolvedTheme& theme;
    const PainterRegistry& painters;
    const foundation::Clock& clock;
};

}  // namespace ms::presentation
