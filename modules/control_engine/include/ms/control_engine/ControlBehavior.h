#pragma once

namespace ms::control_engine {

// Gestures → value changes and events, one implementation per control type (ARCHITECTURE.md §7.4).
// Internal to WP-05 (control_engine and controls): WP-05 defines the operations, BehaviorContext,
// PointerState and BehaviorOutput here and may change them freely; nobody else implements it.
class ControlBehavior {
public:
    ControlBehavior() = default;
    ControlBehavior(const ControlBehavior&) = delete;
    ControlBehavior& operator=(const ControlBehavior&) = delete;
    ControlBehavior(ControlBehavior&&) = delete;
    ControlBehavior& operator=(ControlBehavior&&) = delete;
    virtual ~ControlBehavior() = default;
};

}  // namespace ms::control_engine
