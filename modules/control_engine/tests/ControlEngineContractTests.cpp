#include "ms/control_engine/BehaviorRegistry.h"
#include "ms/control_engine/ControlBehavior.h"
#include "ms/control_engine/Engine.h"
#include "ms/control_engine/MidiEventSink.h"

#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <type_traits>

using namespace ms::control_engine;

TEST_CASE("contract: control_engine headers compile and the behaviour registry works",
          "[unit][control_engine]") {
    STATIC_REQUIRE(std::is_abstract_v<MidiEventSink>);
    BehaviorRegistry behaviors;
    behaviors.add("knob", std::make_unique<ControlBehavior>());
    CHECK(behaviors.find("knob") != nullptr);
    CHECK(behaviors.find("label") == nullptr);
    CHECK(ControlLive{} == ControlLive{});
}
