#include "ms/platform_apple/AppGroup.h"

#include <catch2/catch_test_macros.hpp>

using ms::platform_apple::resolveAppGroup;

// ponytail: the Info.plist read (ALTAppGroups of the real bundle) is checked on the device:
// AltStore install, AUv3 Settings does not show "Library not shared with the app".
TEST_CASE("adapter: resolveAppGroup prefers the AltStore group, else the compiled one",
          "[adapter][platform_apple]") {
    const std::string compiled = "group.io.github.narilll.midisurface";
    CHECK(resolveAppGroup(compiled, {}) == compiled);
    CHECK(resolveAppGroup(compiled, {"group.other.app.TEAM"}) == compiled);
    CHECK(resolveAppGroup(compiled, {compiled + "X.TEAM"}) == compiled);  // needs the "." boundary
    CHECK(resolveAppGroup(compiled, {"group.other.app.TEAM", compiled + ".ABCDE12345"}) ==
          compiled + ".ABCDE12345");
    CHECK(resolveAppGroup(compiled) == compiled);  // no ALTAppGroups in the test bundle
}
