#include "ms/design/Theme.h"

#include <catch2/catch_test_macros.hpp>

using namespace ms::design;

TEST_CASE("design: builtin dark surfaces, text and states match DESIGN_SYSTEM 5.1",
          "[unit][design]") {
    const ResolvedTheme t = builtinDark();
    CHECK(t.colour("color.surface.base") == Rgba{0x0E, 0x0F, 0x12, 255});
    CHECK(t.colour("color.surface.raised") == Rgba{0x1A, 0x1C, 0x21, 255});
    CHECK(t.colour("color.surface.scrim") == Rgba{0, 0, 0, 0x8C});
    CHECK(t.colour("color.text.primary") == Rgba{0xEC, 0xEE, 0xF2, 255});
    CHECK(t.colour("color.border.control") == Rgba{0x62, 0x68, 0x75, 255});
    CHECK(t.colour("color.control.track") == Rgba{0x2C, 0x30, 0x38, 255});
    CHECK(t.colour("color.state.feedback") == Rgba{0xEC, 0xEE, 0xF2, 255});
    CHECK(t.colour("color.state.learnArmed") == Rgba{0xB9, 0x8C, 0xFF, 255});
    CHECK(t.colour("color.editor.guide") == Rgba{0xF0, 0x6B, 0xD0, 255});
}

TEST_CASE("design: all fourteen palette slots resolve in order with the 5.2 values",
          "[unit][design]") {
    const ResolvedTheme t = builtinDark();
    const auto slots = t.paletteSlots();
    REQUIRE(slots.size() == 14);
    CHECK(slots.front() == "red");
    CHECK(slots.back() == "gray");
    const SlotColours cyan = t.slot("palette.cyan");
    CHECK(cyan.base == Rgba{0x38, 0xC8, 0xF0, 255});
    CHECK(cyan.dim == Rgba{0x21, 0x42, 0x4F, 255});
    CHECK(cyan.bright == Rgba{0x6A, 0xD6, 0xF4, 255});
    CHECK(cyan.onColor == t.colour("color.text.onColor"));
    CHECK(t.slot("gray").dim == Rgba{0x33, 0x36, 0x3C, 255});
    for (const auto& s : slots) {
        CHECK(t.slot(s).onColor == Rgba{0x0E, 0x0F, 0x12, 255});
    }
}

TEST_CASE("design: component, type, space, radius, stroke and motion tokens", "[unit][design]") {
    const ResolvedTheme t = builtinDark();
    CHECK(t.number("component.knob.sweepDegrees") == 270.F);
    CHECK(t.number("component.knob.arcWidthRatio") == 0.08F);
    CHECK(t.number("component.fader.barMaxWidth") == 40.F);
    CHECK(t.number("component.xyPad.puckDiameter") == 28.F);
    CHECK(t.number("component.group.titleRowHeight") == 24.F);
    CHECK(t.number("component.chrome.inspectorWidth") == 320.F);
    CHECK(t.number("component.chrome.endpointLabelWidth") == 72.F);
    CHECK(t.number("component.editor.gridDotAlpha") == 0.35F);
    CHECK(t.number("motion.duration.longPress") == 500.F);
    CHECK(t.number("component.control.labelRowHeight") == 18.F);
    CHECK(t.number("type.size.2xs") == 11.F);
    CHECK(t.number("type.size.3xl") == 34.F);
    CHECK(t.number("type.weight.semibold") == 600.F);
    CHECK(t.number("space.12") == 48.F);
    CHECK(t.number("radius.lg") == 12.F);
    CHECK(t.number("stroke.regular") == 1.5F);
    CHECK(t.number("stroke.arc.max") == 8.F);
    CHECK(t.number("motion.duration.padDecay") == 180.F);
    CHECK(t.number("motion.duration.feedbackHold") == 200.F);
    CHECK(t.hasNumber("motion.duration.feedbackTick") == false);
}
