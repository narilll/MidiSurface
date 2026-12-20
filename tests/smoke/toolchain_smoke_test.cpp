#include <catch2/catch_test_macros.hpp>

#include <array>
#include <numeric>
#include <span>

static_assert(__cplusplus >= 202002L, "C++20 is required");

TEST_CASE("Toolchain compiles C++20", "[smoke]") {
    const std::array<int, 4> values{1, 2, 3, 4};
    const std::span<const int> view{values};
    REQUIRE(std::accumulate(view.begin(), view.end(), 0) == 10);
}
