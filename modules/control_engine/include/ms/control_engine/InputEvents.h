#pragma once

#include "ms/foundation/Geometry.h"
#include "ms/foundation/TimePoint.h"

#include <cstdint>

namespace ms::control_engine {

// Input value types of ARCHITECTURE.md §7.4. `ui_juce` produces them from the platform's events;
// the engine consumes them. Plain aggregates; nothing is validated here.

struct Modifiers {
    bool shift = false;
    bool alt = false;  // Option on Apple
    bool command = false;
    bool control = false;
};

// Identifies one finger or button for the life of a gesture, from `down` to `up` or `cancel`. The
// documents name the type without defining it: it is the platform's pointer index.
using PointerId = std::uint32_t;

enum class PointerPhase : std::uint8_t { down, move, up, cancel };
enum class PointerKind : std::uint8_t { touch, mouse, pen };

struct PointerEvent {
    PointerId pointerId = 0;
    PointerPhase phase = PointerPhase::down;
    foundation::Point position;  // control-local logical points
    foundation::Size controlSize;
    foundation::TimePoint timestamp;
    PointerKind kind = PointerKind::touch;
    Modifiers modifiers;
};

struct WheelEvent {
    foundation::Point position;  // control-local (or canvas-local in the editor)
    float deltaX = 0;            // positive = right; logical points when precise, else wheel lines
    float deltaY = 0;            // positive = down; likewise
    bool precise = false;        // true for trackpad scroll, false for wheel notches (1 line each)
    Modifiers modifiers;
    foundation::TimePoint timestamp;
};

}  // namespace ms::control_engine
