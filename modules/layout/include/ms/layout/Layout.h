#pragma once

#include "ms/foundation/Geometry.h"
#include "ms/model/Project.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace ms::layout {

// Page layout in the viewport (WP-04). Fit is the variant's FitMode (fast track: no FitStrategy
// objects). Pure functions; thread: any.

struct ResolvedControl {
    model::ControlId id;
    foundation::Rect frame;  // viewport pt
    std::size_t depth = 0;   // 0 = top level
    friend bool operator==(const ResolvedControl&, const ResolvedControl&) = default;
};

struct ResolvedLayout {
    foundation::Rect canvasRect;  // the variant canvas in viewport pt
    float scaleX = 1;             // viewport pt per canvas pt
    float scaleY = 1;
    std::vector<ResolvedControl> controls;  // draw order (pre-order); unplaced controls omitted
    friend bool operator==(const ResolvedLayout&, const ResolvedLayout&) = default;
};

// Children are placed relative to their container. An out-of-range page or unknown variant gives
// an empty layout.
[[nodiscard]] ResolvedLayout resolvePage(const model::Project& project, std::size_t page,
                                         const model::LayoutVariantId& variant,
                                         foundation::Size viewport);
// Topmost control under the point (reverse draw order), or nullopt.
[[nodiscard]] std::optional<model::ControlId> hitTest(const ResolvedLayout& layout,
                                                      foundation::Point viewportPoint);
// Viewport pt to canvas pt; the only viewport/canvas conversion.
[[nodiscard]] foundation::Point toCanvas(const ResolvedLayout& layout,
                                         foundation::Point viewportPoint);
// Rounds to the nearest multiple of grid; grid <= 0 returns value.
[[nodiscard]] std::int32_t snapToGrid(std::int32_t value, std::int32_t grid);

}  // namespace ms::layout
