#include "ms/platform_apple/AppleHaptics.h"

#include <catch2/catch_test_macros.hpp>

using ms::control_engine::Feel;
using ms::platform_apple::AppleHaptics;

TEST_CASE("platform_apple: haptics are unavailable on macOS and play is a no-op",
          "[adapter][platform_apple]") {
    AppleHaptics haptics;
    CHECK_FALSE(haptics.available());  // the test host is a Mac
    for (const auto feel : {Feel::none, Feel::step, Feel::press, Feel::toggle}) {
        haptics.play(feel);
    }
}
