#pragma once

#include "ms/model/Project.h"

#include <string>

namespace ms::application {

// A built-in project for Reason's Remote system, all on MIDI channel 2: "Perform" (transport,
// the current device's 8 knobs, 8 buttons and an XY pad, track/patch/page navigation, undo, bar
// and take buttons), "Mixer" (eight channels of level, pan, two sends, mute and solo, bank,
// master, all-off; for a surface locked to the Master Section) and "Play" (as the Live Set's).
// The CC map is in docs/superpowers/specs/2026-12-28-reason-template-design.md.
[[nodiscard]] model::Project createReasonTemplate(std::string name);

}  // namespace ms::application
