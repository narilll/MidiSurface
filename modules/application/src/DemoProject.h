#pragma once

#include "ms/model/Project.h"

namespace ms::application {

// The "Demo" project seeded into an empty library (fast-plan §2 WP-08): one page with a knob
// (CC 74), a vertical fader (CC 7), a horizontal fader (pitch bend), a toggle button (CC 64), a
// trigger button (program change 1), an XY pad (CC 1 / CC 2), two drum pads (notes 36 / 38) and a
// label. Every continuous binding is inout.
[[nodiscard]] model::Project createDemoProject();

}  // namespace ms::application
