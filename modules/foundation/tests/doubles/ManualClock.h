#pragma once

#include "ms/foundation/Clock.h"

#include <chrono>

namespace ms::foundation {

// Test double: time moves only through advance() and set().
class ManualClock final : public Clock {
public:
    explicit ManualClock(TimePoint start = TimePoint{}) : now_(start) {}

    [[nodiscard]] TimePoint now() const noexcept override { return now_; }
    void advance(std::chrono::nanoseconds by) noexcept { now_ = now_ + by; }
    void set(TimePoint to) noexcept { now_ = to; }

private:
    TimePoint now_;
};

}  // namespace ms::foundation
