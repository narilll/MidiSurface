#pragma once

#include "ms/control_engine/BehaviorRegistry.h"
#include "ms/registry/ControlTypeRegistry.h"

namespace ms::controls {

// keyboard and padGrid (noteEvents controls, DATA_MODEL.md §4.8, §4.16) with their behaviours.
void registerNoteControls(registry::ControlTypeRegistry& types,
                          control_engine::BehaviorRegistry& behaviors);

}  // namespace ms::controls
