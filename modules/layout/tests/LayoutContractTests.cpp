#include "ms/layout/Layout.h"

#include <catch2/catch_test_macros.hpp>

TEST_CASE("contract: layout header compiles", "[unit][layout]") {
    const ms::layout::ResolvedLayout layout;
    CHECK(layout.controls.empty());
    CHECK(layout == ms::layout::ResolvedLayout{});
}
