#include "ms/fixture/fixture.h"

#include <catch2/catch_test_macros.hpp>

TEST_CASE("Fixture covers", "[unit][fixture]")
{
    REQUIRE(fixtureUsed(1) == 2);
    REQUIRE(fixtureBranch(1) == 1);
#ifdef FIXTURE_BOTH_SIDES
    REQUIRE(fixtureBranch(-1) == 2);
#endif
}
