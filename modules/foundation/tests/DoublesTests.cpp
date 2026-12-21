#include "ManualClock.h"
#include "RecordingLogger.h"

#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <latch>
#include <thread>

using namespace ms::foundation;
using std::chrono::nanoseconds;

TEST_CASE("ManualClock advances only when told", "[unit][foundation]") {
    ManualClock clock;
    REQUIRE(clock.now() == TimePoint{0});
    REQUIRE(clock.now() == TimePoint{0});
    clock.advance(nanoseconds{25});
    REQUIRE(clock.now() == TimePoint{25});
    clock.advance(nanoseconds{5});
    REQUIRE(clock.now() == TimePoint{30});
    clock.set(TimePoint{1000});
    REQUIRE(clock.now() == TimePoint{1000});
    REQUIRE(ManualClock{TimePoint{7}}.now() == TimePoint{7});
}

TEST_CASE("RecordingLogger keeps level and message in call order", "[unit][foundation]") {
    RecordingLogger logger;
    REQUIRE(logger.entries().empty());
    logger.log(LogLevel::info, "first");
    logger.log(LogLevel::error, "second");
    const std::vector<RecordingLogger::Entry> expected{{LogLevel::info, "first"},
                                                       {LogLevel::error, "second"}};
    REQUIRE(logger.entries() == expected);
}

TEST_CASE("ManualClock is readable from another thread while it advances", "[unit][foundation]") {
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
