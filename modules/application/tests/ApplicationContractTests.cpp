#include "ms/application/AppFacade.h"
#include "ms/application/AppPaths.h"
#include "ms/application/KeepAwake.h"

#include <catch2/catch_test_macros.hpp>

#include <type_traits>

using namespace ms::application;

TEST_CASE("contract: application headers compile", "[unit][application]") {
    STATIC_REQUIRE(std::is_abstract_v<AppPaths>);
    STATIC_REQUIRE(std::is_abstract_v<KeepAwake>);
    STATIC_REQUIRE(std::is_constructible_v<AppFacade, AppFacade::Deps>);
    CHECK(Notice{} == Notice{});
}
