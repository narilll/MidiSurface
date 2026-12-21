#include "ManualClock.h"

#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <latch>
#include <thread>

using namespace ms::foundation;
using std::chrono::nanoseconds;

TEST_CASE("ManualClock is readable from another thread while it advances", "[stress][foundation]") {
    ManualClock clock;
    std::latch go{2};
    TimePoint last;
    std::thread reader([&] {
        go.arrive_and_wait();
        for (int i = 0; i < 100000; ++i) {
            last = clock.now();
        }
    });
    go.arrive_and_wait();
    for (int i = 0; i < 100000; ++i) {
        clock.advance(nanoseconds{1});
    }
    reader.join();
    REQUIRE(last <= clock.now());
    REQUIRE(clock.now() == TimePoint{100000});
}
