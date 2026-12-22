#include "ms/platform_apple/FileExchangeLock.h"

#include <catch2/catch_test_macros.hpp>

#include <atomic>
#include <chrono>
#include <filesystem>
#include <random>
#include <string>
#include <thread>

using namespace ms::platform_apple;
namespace fs = std::filesystem;

TEST_CASE("adapter: two FileExchangeLock instances on one file exclude each other",
          "[adapter][platform_apple]") {
    const auto dir =
        fs::temp_directory_path() / ("ms_lock_" + std::to_string(std::random_device{}()));
    FileExchangeLock first(dir / "Exchange" / ".lock");
    FileExchangeLock second(dir / "Exchange" / ".lock");

    REQUIRE(first.lock().ok());
    std::atomic<bool> acquired{false};
    std::atomic<bool> locked{false};
    std::thread other([&] {
        locked = second.lock().ok();  // asserted on the main thread: Catch2 is not thread-safe
        acquired = true;
        second.unlock();
    });
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    CHECK_FALSE(acquired.load());  // blocked while the first holds it
    first.unlock();
    other.join();
    CHECK(acquired.load());
    CHECK(locked.load());

    std::error_code ignore;
    fs::remove_all(dir, ignore);
}

TEST_CASE("adapter: a lock held for good makes lock() fail after about a second",
          "[adapter][platform_apple]") {
    const auto dir =
        fs::temp_directory_path() / ("ms_lock_" + std::to_string(std::random_device{}()));
    FileExchangeLock holder(dir / "Exchange" / ".lock");
    FileExchangeLock waiter(dir / "Exchange" / ".lock");
    REQUIRE(holder.lock().ok());
    const auto t0 = std::chrono::steady_clock::now();
    const auto r = waiter.lock();
    const auto ms =
        std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0)
            .count();
    CHECK_FALSE(r.ok());
    CHECK(ms >= 800);
    CHECK(ms < 5000);
    holder.unlock();
    std::error_code ignore;
    fs::remove_all(dir, ignore);
}
