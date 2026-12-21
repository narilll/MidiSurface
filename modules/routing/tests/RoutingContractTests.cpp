#include "ms/routing/MidiPorts.h"
#include "ms/routing/Router.h"

#include <catch2/catch_test_macros.hpp>

#include <type_traits>

using namespace ms::routing;

TEST_CASE("contract: routing headers compile", "[unit][routing]") {
    STATIC_REQUIRE(std::is_abstract_v<MidiSender>);
    STATIC_REQUIRE(std::is_base_of_v<EndpointListener, Router>);
    STATIC_REQUIRE(std::is_trivially_copyable_v<InputHandle>);
    CHECK(EndpointRef{"id", "name"} == EndpointRef{"id", "name"});
    CHECK(OutputHandle{1} != OutputHandle{2});
}
