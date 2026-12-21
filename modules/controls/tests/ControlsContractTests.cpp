#include "ms/controls/BuiltinControls.h"

#include <catch2/catch_test_macros.hpp>

TEST_CASE("contract: controls header compiles", "[unit][controls]") {
    ms::registry::ControlTypeRegistry types;
    ms::control_engine::BehaviorRegistry behaviors;
    ms::controls::registerBuiltinControls(types, behaviors);
    CHECK(types.all().size() < 100);
}
