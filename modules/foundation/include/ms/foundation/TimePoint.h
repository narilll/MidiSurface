#pragma once

#include <chrono>
#include <compare>
#include <cstdint>

namespace ms::foundation {

// Monotonic nanoseconds from an unspecified origin (ARCHITECTURE.md §5.1). Only differences mean
// anything; the origin is whatever the Clock that produced the value uses.
class TimePoint {
public:
    constexpr TimePoint() = default;
    constexpr explicit TimePoint(std::int64_t nanoseconds) : ns_(nanoseconds) {}

    [[nodiscard]] constexpr std::int64_t nanoseconds() const noexcept { return ns_; }

    friend constexpr auto operator<=>(TimePoint, TimePoint) = default;

    friend constexpr TimePoint operator+(TimePoint t, std::chrono::nanoseconds d) noexcept {
        return TimePoint{t.ns_ + d.count()};
    }
    friend constexpr TimePoint operator-(TimePoint t, std::chrono::nanoseconds d) noexcept {
        return TimePoint{t.ns_ - d.count()};
    }
    friend constexpr std::chrono::nanoseconds operator-(TimePoint a, TimePoint b) noexcept {
        return std::chrono::nanoseconds{a.ns_ - b.ns_};
    }

private:
    std::int64_t ns_ = 0;
};

}  // namespace ms::foundation
