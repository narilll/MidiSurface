#pragma once

#include "ms/foundation/Clock.h"

#include <atomic>
#include <cassert>
#include <chrono>
#include <cstdint>

namespace ms::foundation {

// Test double: time moves only through advance() and set(), and never goes back. now() may be read
// from any thread while one thread advances the clock.
class ManualClock final : public Clock {
public:
    explicit ManualClock(TimePoint start = TimePoint{}) : ns_(start.nanoseconds()) {}

    [[nodiscard]] TimePoint now() const noexcept override {
        return TimePoint{ns_.load(std::memory_order_relaxed)};
    }
    void advance(std::chrono::nanoseconds by) noexcept {
        assert(by.count() >= 0);
        ns_.fetch_add(by.count(), std::memory_order_relaxed);
    }
    void set(TimePoint to) noexcept {
        assert(to >= now());
        ns_.store(to.nanoseconds(), std::memory_order_relaxed);
    }

private:
    std::atomic<std::int64_t> ns_;
};

}  // namespace ms::foundation
