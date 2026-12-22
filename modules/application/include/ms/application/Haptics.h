#pragma once

#include "ms/control_engine/ControlBehavior.h"

namespace ms::application {

// Taptic feedback (port, ARCHITECTURE.md §7.3). Thread: main.
class Haptics {
public:
    Haptics() = default;
    Haptics(const Haptics&) = delete;
    Haptics& operator=(const Haptics&) = delete;
    Haptics(Haptics&&) = delete;
    Haptics& operator=(Haptics&&) = delete;
    virtual ~Haptics() = default;

    // false: `play` does nothing (iPad, Mac).
    [[nodiscard]] virtual bool available() const = 0;
    virtual void play(control_engine::Feel feel) = 0;  // Feel::none: nothing
};

// The adapter for platforms without a Taptic Engine.
class NoHaptics final : public Haptics {
public:
    [[nodiscard]] bool available() const override { return false; }
    void play(control_engine::Feel /*feel*/) override {}
};

}  // namespace ms::application
