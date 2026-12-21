#pragma once

#include "ms/model/Project.h"

#include <string>

namespace ms::application {

// A built-in project for a live set in Bitwig or Ableton: everything but clip launching, all on
// MIDI channel 2, for plain MIDI learn in the DAW. Three pages: "Perform" (transport, macros,
// filter pad, FX holds, returns and master, crossfader), "Tracks" (eight strips of pan, two
// sends, volume, mute, solo, arm) and "Play" (keyboard, drum grid, pitch bend, mod wheel). The CC
// map is listed in docs/UI_UX_SPEC.md UX-LIB-18.
[[nodiscard]] model::Project createLiveSetTemplate(std::string name);

}  // namespace ms::application
