#include "ms/fixture/fixture.h"

#include <catch2/catch_test_macros.hpp>

TEST_CASE("Fixture covers", "[unit][fixture]")
{
    REQUIRE(fixtureUsed(1) == 2);
    REQUIRE(fixtureBranch(1) == 1);
#if FIXTURE_CASE != 2 && FIXTURE_CASE != 9
    REQUIRE(fixtureBranch(-1) == 2); // cases 2 and 9 leave this side of the branch untested
#endif
#if FIXTURE_CASE == 8 || FIXTURE_CASE == 9
    REQUIRE(FixturePair{1, 2} == FixturePair{1, 2});
    REQUIRE_FALSE(FixturePair{1, 2} == FixturePair{1, 3});
    REQUIRE_FALSE(FixturePair{1, 2} == FixturePair{2, 2});
#endif
#if FIXTURE_CASE == 10
    int (*volatile unused)(int) = &pick<2>;
    REQUIRE(unused != nullptr);
    REQUIRE(pick<1>(3) == -3);
#endif
#if FIXTURE_CASE == 6 || FIXTURE_CASE == 7
    REQUIRE(fixtureChecked(1, 2) == 3);
#endif
}
