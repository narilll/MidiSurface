#pragma once

#include "ms/model/Project.h"

#include <string>

namespace ms::application {

// The built-in "MIDI Mixer" template (UX-LIB-18): the layout and factory MIDI map of a
// MIDImix-style mixer (8 channel strips of three knobs, Mute, Rec and a fader, plus Bank Left /
// Bank Right / Solo and a Master fader), all on the project's default channel, on one page "Mixer".
// The CC and note numbers follow the MIDImix factory defaults as recalled; verify against the
// hardware editor.
[[nodiscard]] model::Project createMixerTemplate(std::string name);

}  // namespace ms::application
