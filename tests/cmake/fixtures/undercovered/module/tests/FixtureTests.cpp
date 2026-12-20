#include "ms/fixture/fixture.h"

#include <catch2/catch_test_macros.hpp>

TEST_CASE("Fixture covers", "[unit][fixture]")
{
    REQUIRE(fixtureUsed(1) == 2);
    REQUIRE(fixtureBranch(1) == 1);
#if FIXTURE_CASE != 2
    REQUIRE(fixtureBranch(-1) == 2); // case 2 leaves this side of the branch untested
#endif
#if FIXTURE_CASE == 6 || FIXTURE_CASE == 7
    REQUIRE(fixtureChecked(1, 2) == 3);
#endif
}
