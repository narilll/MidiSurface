#pragma once

#include "ms/foundation/Clock.h"

#include <chrono>

namespace ms::foundation {

// Clock over std::chrono::steady_clock, the pure standard-library implementation of Clock.
class SteadyClock final : public Clock {
public:
    [[nodiscard]] TimePoint now() const noexcept override {
        const auto since = std::chrono::steady_clock::now().time_since_epoch();
        return TimePoint{std::chrono::duration_cast<std::chrono::nanoseconds>(since).count()};
    }
};

}  // namespace ms::foundation
