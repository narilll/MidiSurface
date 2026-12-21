#pragma once

// Contract suite of the Clock port (ARCHITECTURE.md §7.1). An implementation's test target runs it
// inside a TEST_CASE named "contract.Clock: <Implementation>" tagged [contract][Clock]; makeSubject
// returns a std::unique_ptr<ms::foundation::Clock>.

#include "CountingAllocator.h"

#include "ms/foundation/Clock.h"

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <latch>
#include <thread>
#include <vector>

inline void requireNowMakesNoAllocation(const ms::foundation::Clock& clock) {
    auto last = clock.now();
    const ms::foundation::AllocationScope scope;
    for (int i = 0; i < 1'000; ++i) {
        last = clock.now();
    }
    const auto allocations = scope.allocations();
    const auto deallocations = scope.deallocations();
    REQUIRE(allocations == 0);
    REQUIRE(deallocations == 0);
    REQUIRE(last >= ms::foundation::TimePoint{});
}

template <class Factory>
void runClockContract(Factory makeSubject) {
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

    SECTION("now makes no allocation") { requireNowMakesNoAllocation(clock); }

    SECTION("reads from two threads are each non-decreasing") {
        constexpr std::size_t reads = 10'000;
        std::vector<std::vector<ms::foundation::TimePoint>> seen(
            2, std::vector<ms::foundation::TimePoint>(reads));
        std::latch go{2};
        const auto work = [&clock, &go, &seen](std::size_t slot) {
            go.arrive_and_wait();
            for (auto& t : seen.at(slot)) {
                t = clock.now();
            }
        };
        std::thread a(work, 0);
        std::thread b(work, 1);
        a.join();
        b.join();
        for (const auto& sequence : seen) {
            for (std::size_t i = 1; i < sequence.size(); ++i) {
                REQUIRE(sequence.at(i) >= sequence.at(i - 1));
            }
        }
    }
}
