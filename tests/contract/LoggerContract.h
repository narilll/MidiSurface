#pragma once

// Contract suite of the Logger port (ARCHITECTURE.md §7.1). An implementation's test target runs it
// inside a TEST_CASE named "contract.Logger: <Implementation>" tagged [contract][Logger];
// makeSubject returns a std::unique_ptr<ms::foundation::Logger>.

#include "ms/foundation/Logger.h"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <atomic>
#include <cstddef>
#include <latch>
#include <string>
#include <thread>

template <class Factory>
void runLoggerContract(Factory makeSubject) {
    using ms::foundation::LogLevel;
    const auto subject = makeSubject();
    ms::foundation::Logger& logger = *subject;
    constexpr std::array<LogLevel, 4> levels{LogLevel::debug, LogLevel::info, LogLevel::warning,
                                             LogLevel::error};

    SECTION("accepts every level and never throws") {
        for (const auto level : levels) {
            REQUIRE_NOTHROW(logger.log(level, "message"));
            REQUIRE_NOTHROW(logger.log(level, ""));
            REQUIRE_NOTHROW(logger.log(level, std::string(100'000, 'x')));
        }
    }

    SECTION("concurrent calls from two threads are safe") {
        std::atomic<bool> threw{false};
        std::latch go{2};
        const auto work = [&] {
            go.arrive_and_wait();
            try {
                for (int i = 0; i < 1000; ++i) {
                    logger.log(levels.at(static_cast<std::size_t>(i % 4)), "concurrent");
                }
            } catch (...) {
                threw = true;
            }
        };
        std::thread a(work);
        std::thread b(work);
        a.join();
        b.join();
        REQUIRE_FALSE(threw.load());
    }
}
