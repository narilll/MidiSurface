#include "ms/mapping/CompiledSurface.h"

#include <catch2/catch_test_macros.hpp>

using namespace ms::mapping;

TEST_CASE("contract: mapping header compiles and the inline helpers work", "[unit][mapping]") {
    CompiledSurface surface;
    surface.channels.push_back(ChannelInfo{ms::model::ControlId{"xy"}, "x",
                                           ms::registry::ChannelKind::continuous, true, 0});
    surface.channels.push_back(ChannelInfo{ms::model::ControlId{"xy"}, "y",
                                           ms::registry::ChannelKind::continuous, false, 0});
    CHECK(surface.channelOf(ms::model::ControlId{"xy"}, "y") == ChannelIndex{1});
    CHECK_FALSE(surface.channelOf(ms::model::ControlId{"xy"}, "z").has_value());
    CHECK(forward(surface.channels[0], 0.25) == 0.75);
    CHECK(inverse(surface.channels[1], 0.25) == 0.25);
}
