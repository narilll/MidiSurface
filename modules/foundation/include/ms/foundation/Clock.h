#pragma once

#include "ms/foundation/TimePoint.h"

namespace ms::foundation {

// Monotonic time source (ARCHITECTURE.md §7.3). Reaches its users through a constructor, never a
// global.
class Clock {
public:
    Clock() = default;
    Clock(const Clock&) = delete;
    Clock& operator=(const Clock&) = delete;
    Clock(Clock&&) = delete;
    Clock& operator=(Clock&&) = delete;
    virtual ~Clock() = default;

    // Thread: any (including MIDI input); no allocation.
    [[nodiscard]] virtual TimePoint now() const noexcept = 0;
};

}  // namespace ms::foundation
