#include "ms/control_engine/InputEvents.h"

#include <catch2/catch_test_macros.hpp>

#include <type_traits>

using namespace ms::control_engine;

TEST_CASE("input events default to an inert value", "[unit][control_engine]") {
    const PointerEvent pointer;
    CHECK(pointer.pointerId == 0);
    CHECK(pointer.phase == PointerPhase::down);
    CHECK(pointer.kind == PointerKind::touch);
    CHECK_FALSE(pointer.modifiers.shift);
    const WheelEvent wheel;
    CHECK(wheel.deltaX == 0.0F);
    CHECK_FALSE(wheel.precise);
}

TEST_CASE("input events carry the fields the UI sets", "[unit][control_engine]") {
    PointerEvent pointer;
    pointer.pointerId = 3;
    pointer.phase = PointerPhase::move;
    pointer.position = {4.0F, 5.0F};
    pointer.controlSize = {40.0F, 80.0F};
    pointer.kind = PointerKind::pen;
    pointer.modifiers.alt = true;
    const PointerEvent copy = pointer;
    CHECK(copy.pointerId == 3);
    CHECK(copy.phase == PointerPhase::move);
    CHECK(copy.position.y == 5.0F);
    CHECK(copy.controlSize.height == 80.0F);
    CHECK(copy.kind == PointerKind::pen);
    CHECK(copy.modifiers.alt);
    CHECK_FALSE(copy.modifiers.shift);

    WheelEvent wheel;
    wheel.deltaY = -2.0F;
    wheel.precise = true;
    wheel.modifiers.command = true;
    const WheelEvent wheelCopy = wheel;
    CHECK(wheelCopy.deltaY == -2.0F);
    CHECK(wheelCopy.precise);
    CHECK(wheelCopy.modifiers.command);
    CHECK_FALSE(wheelCopy.modifiers.control);
}

TEST_CASE("input events are trivially copyable", "[unit][control_engine]") {
    STATIC_REQUIRE(std::is_trivially_copyable_v<PointerEvent>);
    STATIC_REQUIRE(std::is_trivially_copyable_v<WheelEvent>);
    STATIC_REQUIRE(std::is_trivially_copyable_v<Modifiers>);
}
