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
#include <memory>
#include <string>
#include <vector>

namespace ms::presentation {

// The frame of a page, ready to render (WP-06). Thread: main.

// Per-control live input of one frame.
struct LiveInput {
    std::array<float, 2> position{0.F, 0.F};
    ControlVisualState state = ControlVisualState::idle;
    std::bitset<128> notes;  // noteEvents: sounding notes
    int octave = 0;          // noteEvents: octave shift
    bool hold = false;       // keyboard: HOLD latch on
    bool arp = false;        // keyboard: arpeggiator on
    bool more = false;       // keyboard: its arpeggiator panel is open
    bool repeat = false;     // padGrid: beat repeat on
    std::uint8_t rate = 3;   // padGrid: index into control_engine::kRepeatRates
    bool synced = false;     // padGrid: the repeat grid follows a MIDI clock
    bool repeating = false;  // padGrid: repeat running (latched, or a finger on the rate strip)
    friend bool operator==(const LiveInput&, const LiveInput&) = default;
};

struct ControlVisual {
    model::ControlId id;
    foundation::Rect frame;  // viewport pt
    DrawList drawList;       // static then dynamic, control-local pt, painted at the frame size
    friend bool operator==(const ControlVisual&, const ControlVisual&) = default;
};

// The page image (DATA_MODEL §3.5), drawn in layout.canvasRect over `background`; the renderer
// decodes it once per distinct pointer. `dimColour` carries the overlay's alpha.
struct SceneBackdrop {
    std::shared_ptr<const std::string> image;  // null: no image
    model::BackgroundFit fit = model::BackgroundFit::cover;
    design::Rgba dimColour;
    friend bool operator==(const SceneBackdrop&, const SceneBackdrop&) = default;
};

struct SurfaceScene {
    layout::ResolvedLayout layout;
    design::Rgba background;  // the page's colour, else color.surface.base
    SceneBackdrop backdrop;
    std::vector<ControlVisual> controls;  // draw order
    // Draw lists are in control pt times drawScale = viewport pt (SceneRequest::scaleDrawing).
    float drawScale = 1;
    // How far a control may draw outside its frame (the held button ring), in viewport pt.
    float bleed = 0;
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
    // Edit Mode preview: controls are painted at their canvas size and scaled as a whole by the
    // layout's scale (drawScale), so legends, value rows and dials shrink together with the
    // canvas instead of keeping their minimum size (DESIGN_SYSTEM §6.4).
    bool scaleDrawing = false;
};

// The value a control shows (DESIGN_SYSTEM §11): knob and fader in their display range and unit,
// xyPad "X64 Y100", drumPad the velocity 0-127; "" for the other types.
[[nodiscard]] std::string valueText(const registry::ControlTypeDefinition& def,
                                    const model::Control& control,
                                    const std::array<float, 2>& position);

// Variant = the project's first layout variant. Controls without a painter are skipped.
[[nodiscard]] SurfaceScene buildScene(const SceneRequest& request);

}  // namespace ms::presentation
