#pragma once

#include "ms/model/Project.h"

#include <string>
#include <string_view>

namespace ms::presentation {

// The value text of a knob or fader whose `scale` is not `custom` (DATA_MODEL.md §4). `position`
// is 0-1; `displayMin`/`displayMax` serve the scales hz, ms and semitones; `stepLabels` the raw
// property text. Returns "" for `custom`, an unknown scale, or `steps` with fewer than 2 labels,
// so the caller falls back to the display range. Thread: any.
[[nodiscard]] std::string scaledText(std::string_view scale, const model::Control& control,
                                     double position, double displayMin, double displayMax,
                                     std::string_view stepLabels);

// The 7-bit value the control sends at `position` (inverted when `invert` is on): the first value
// binding that sends, when it is a 7-bit message (CC, note, channel pressure, program change)
// with a range; else round(position * 127) (MIDI_SPEC.md §8.1).
[[nodiscard]] int sentValue(const model::Control& control, double position);

}  // namespace ms::presentation
