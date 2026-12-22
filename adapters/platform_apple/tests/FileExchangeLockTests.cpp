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
    std::thread other([&] {
        REQUIRE(second.lock().ok());
        acquired = true;
        second.unlock();
    });
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    CHECK_FALSE(acquired.load());  // blocked while the first holds it
    first.unlock();
    other.join();
    CHECK(acquired.load());

    std::error_code ignore;
    fs::remove_all(dir, ignore);
}
