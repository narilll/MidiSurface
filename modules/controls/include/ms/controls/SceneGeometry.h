#pragma once

#include "ms/foundation/Geometry.h"

#include <optional>

namespace ms::controls {

// sceneMorph geometry (DESIGN_SYSTEM.md §11.7c), shared by the behaviour (hit testing) and the
// painter. Control-local pt. The slot row on top, the crossfader row below: "A", the track, "B".
// Thread: any.
inline constexpr float kCrossfaderRowHeight = 44;  // component.sceneMorph.crossfaderRowHeight
inline constexpr float kEndLabelWidth = 24;        // component.sceneMorph.endLabelWidth
inline constexpr float kThumbWidth = 20;           // component.sceneMorph.thumbWidth

struct SceneMorphLayout {
    foundation::Rect slots;       // the slot row
    foundation::Rect labelA;      // "A" at the left end of the crossfader row
    foundation::Rect track;       // between the labels; where a drag may start
    foundation::Rect crossfader;  // the travel of the thumb's centre: its ends are 0 and 1
    foundation::Rect labelB;
};
[[nodiscard]] SceneMorphLayout sceneMorphLayout(foundation::Size size);

// Slot `index` (0-based; slot k of the user is index k - 1 and preset id `preset-k`) of `count`
// equal cells of the slot row.
[[nodiscard]] foundation::Rect sceneSlotRect(foundation::Size size, int count, int index);
// The slot under `p`; nullopt outside the slot row.
[[nodiscard]] std::optional<int> sceneSlotAt(foundation::Size size, int count, foundation::Point p);

}  // namespace ms::controls
