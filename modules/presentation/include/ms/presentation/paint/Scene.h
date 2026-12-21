#pragma once

#include "ms/design/Theme.h"
#include "ms/foundation/Geometry.h"
#include "ms/layout/Layout.h"
#include "ms/model/Project.h"
#include "ms/presentation/paint/DrawList.h"
#include "ms/presentation/paint/PaintInputs.h"
#include "ms/presentation/paint/Painters.h"
#include "ms/registry/ControlTypeRegistry.h"

#include <array>
#include <bitset>
#include <cstddef>
#include <functional>
#include <vector>

namespace ms::presentation {

// The frame of a page, ready to render (WP-06). Thread: main.

// Per-control live input of one frame.
struct LiveInput {
    std::array<float, 2> position{0.F, 0.F};
    ControlVisualState state = ControlVisualState::idle;
    std::bitset<128> notes;  // noteEvents: sounding notes
    int octave = 0;          // noteEvents: octave shift
    friend bool operator==(const LiveInput&, const LiveInput&) = default;
};

struct ControlVisual {
    model::ControlId id;
    foundation::Rect frame;  // viewport pt
    DrawList drawList;       // static then dynamic, control-local pt, painted at the frame size
    friend bool operator==(const ControlVisual&, const ControlVisual&) = default;
};

struct SurfaceScene {
    layout::ResolvedLayout layout;
    design::Rgba background;
    std::vector<ControlVisual> controls;  // draw order
    friend bool operator==(const SurfaceScene&, const SurfaceScene&) = default;
};

// Every pointer is non-null and outlives the call.
struct SceneRequest {
    const model::Project* project = nullptr;
    std::size_t page = 0;
    foundation::Size viewport;
    const registry::ControlTypeRegistry* types = nullptr;
    const design::ResolvedTheme* theme = nullptr;
    const PainterRegistry* painters = nullptr;
    // Empty: positions from the type's default values, state idle.
    std::function<LiveInput(const model::ControlId&)> live;
};

// Variant = the project's first layout variant. Controls without a painter are skipped.
[[nodiscard]] SurfaceScene buildScene(const SceneRequest& request);

}  // namespace ms::presentation
