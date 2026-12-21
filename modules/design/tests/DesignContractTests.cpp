#include "ms/design/Theme.h"

#include <catch2/catch_test_macros.hpp>

using namespace ms::design;

TEST_CASE("contract: design header compiles and slots resolve", "[unit][design]") {
    const ResolvedTheme theme = builtinDark();
    CHECK(theme.hasColour("color.surface.base"));
    CHECK_FALSE(theme.hasNumber("no.such.token"));
    CHECK(theme.slot("palette.amber") == theme.slot("amber"));
    CHECK(theme.slot("no-such-slot") == theme.slot("amber"));
    CHECK(theme.slot("amber").base == theme.colour("palette.amber.base"));
    CHECK_FALSE(theme.paletteSlots().empty());
}
