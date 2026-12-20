#pragma once

// Contract suite of the Clock port (ARCHITECTURE.md §7.1). An implementation's test target runs it
// inside a TEST_CASE named "contract.Clock: <Implementation>" tagged [contract][Clock]; makeSubject
// returns a std::unique_ptr<ms::foundation::Clock>.

#include "ms/foundation/Clock.h"

#include <catch2/catch_test_macros.hpp>

#include <type_traits>

template <class Factory>
void runClockContract(Factory makeSubject) {
    static_assert(noexcept(std::declval<const ms::foundation::Clock&>().now()));
    const auto subject = makeSubject();
    const ms::foundation::Clock& clock = *subject;

    SECTION("is non-decreasing over 10 000 reads") {
        auto previous = clock.now();
        for (int i = 0; i < 10'000; ++i) {
            const auto current = clock.now();
            REQUIRE(current >= previous);
            previous = current;
        }
    }
}
