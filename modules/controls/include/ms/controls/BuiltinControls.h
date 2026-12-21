#pragma once

#include "ms/control_engine/BehaviorRegistry.h"
#include "ms/registry/ControlTypeRegistry.h"

namespace ms::controls {

// Registers knob, fader, button, xyPad, drumPad, label and group (DATA_MODEL.md §4, MVP keys) with
// their behaviours, in palette order (WP-05). Thread: main, at start-up.
void registerBuiltinControls(registry::ControlTypeRegistry& types,
                             control_engine::BehaviorRegistry& behaviors);

}  // namespace ms::controls
