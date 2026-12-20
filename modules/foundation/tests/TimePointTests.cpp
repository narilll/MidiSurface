#include "ms/foundation/TimePoint.h"

#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <cstdint>
#include <functional>
#include <type_traits>

using ms::foundation::TimePoint;
using std::chrono::nanoseconds;

TEST_CASE("TimePoint holds nanoseconds and defaults to zero", "[unit][foundation]") {
    REQUIRE(TimePoint{}.nanoseconds() == 0);
    REQUIRE(TimePoint{42}.nanoseconds() == 42);
}

TEST_CASE("TimePoint compares by nanoseconds", "[unit][foundation]") {
    REQUIRE(TimePoint{1} < TimePoint{2});
    REQUIRE(TimePoint{2} > TimePoint{1});
    REQUIRE(TimePoint{2} == TimePoint{2});
    REQUIRE(TimePoint{2} <= TimePoint{2});
    REQUIRE(TimePoint{1} != TimePoint{2});
}

TEST_CASE("TimePoint arithmetic uses std::chrono::nanoseconds", "[unit][foundation]") {
    REQUIRE((TimePoint{100} + nanoseconds{50}) == TimePoint{150});
    REQUIRE((TimePoint{100} - nanoseconds{50}) == TimePoint{50});
    REQUIRE((TimePoint{100} - TimePoint{30}) == nanoseconds{70});
    REQUIRE((TimePoint{30} - TimePoint{100}) == nanoseconds{-70});
    STATIC_REQUIRE(std::is_same_v<decltype(TimePoint{} - TimePoint{}), nanoseconds>);
}

TEST_CASE("TimePoint is a strong type", "[unit][foundation]") {
    STATIC_REQUIRE_FALSE(std::is_convertible_v<std::int64_t, TimePoint>);
    STATIC_REQUIRE_FALSE(std::is_convertible_v<TimePoint, std::int64_t>);
    STATIC_REQUIRE_FALSE(std::is_invocable_v<std::plus<>, TimePoint, TimePoint>);
}
