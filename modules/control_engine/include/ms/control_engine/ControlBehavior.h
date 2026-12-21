#pragma once

#include "ms/control_engine/InputEvents.h"
#include "ms/foundation/Geometry.h"
#include "ms/model/Project.h"
#include "ms/registry/ControlTypeRegistry.h"

#include <array>
#include <cstddef>
#include <optional>

namespace ms::control_engine {

// What the Engine tells a behaviour about the control it is operating.
struct BehaviorContext {
    const registry::ControlTypeDefinition& type;
    const model::Control& control;
    std::array<double, 2> positions{};  // current positions 0-1, by channel declaration order
    std::size_t otherPointers = 0;      // pointers holding the control besides this one
};

// Per-pointer state, owned by the Engine from `down` to `up` or `cancel`.
struct PointerState {
    foundation::Point last;  // position of the previous event
};

// A behaviour's answer: new positions by channel, and the trigger pulse.
struct BehaviorOutput {
    std::array<std::optional<double>, 2> positions;
    bool pulse = false;     // start the automatic 0 (MIDI_SPEC.md §8.2); an active one ends first
    bool endPulse = false;  // an active pulse applies its 0 now
};

// Gestures → value changes and events, one implementation per control type (ARCHITECTURE.md §7.4).
// Internal to WP-05 (control_engine and controls); nobody else implements it. Stateless:
// per-pointer state lives in PointerState. Thread: main. The defaults do nothing.
class ControlBehavior {
public:
    ControlBehavior() = default;
    ControlBehavior(const ControlBehavior&) = delete;
    ControlBehavior& operator=(const ControlBehavior&) = delete;
    ControlBehavior(ControlBehavior&&) = delete;
    ControlBehavior& operator=(ControlBehavior&&) = delete;
    virtual ~ControlBehavior() = default;

    // false: touches that begin while the control is held are ignored (UX-TOUCH-05).
    [[nodiscard]] virtual bool multiTouch() const { return false; }
    // down, move and up.
    [[nodiscard]] virtual BehaviorOutput onPointer(const PointerEvent& /*event*/,
                                                   const BehaviorContext& /*context*/,
                                                   PointerState& /*state*/) const {
        return {};
    }
    [[nodiscard]] virtual BehaviorOutput onCancel(const BehaviorContext& /*context*/,
                                                  PointerState& /*state*/) const {
        return {};
    }
};

}  // namespace ms::control_engine
