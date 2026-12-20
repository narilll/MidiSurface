#include <catch2/catch_test_macros.hpp>

#include "ms/fixture/add.h"

TEST_CASE("Fixture adds", "[unit][fixture]") { REQUIRE(fixtureAdd(1, 2) == 3); }

// Not tagged with a kind: must not be registered with CTest.
TEST_CASE("Fixture ignores", "[fixture]") { REQUIRE(false); }
