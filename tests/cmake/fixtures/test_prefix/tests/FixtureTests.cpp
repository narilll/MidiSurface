#include <catch2/catch_test_macros.hpp>

#include "ms/fixture/add.h"

TEST_CASE("Fixture adds", "[unit][fixture]") { REQUIRE(fixtureAdd(1, 2) == 3); }

TEST_CASE("Fixture adapter case", "[integration][adapter][fixture]") { REQUIRE(true); }
