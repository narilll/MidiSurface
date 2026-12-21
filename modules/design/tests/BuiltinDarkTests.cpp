#include "ms/design/Theme.h"

#include <catch2/catch_test_macros.hpp>

using namespace ms::design;

TEST_CASE("design: builtin dark surfaces, text and states match DESIGN_SYSTEM 5.1",
          "[unit][design]") {
    const ResolvedTheme t = builtinDark();
    CHECK(t.colour("color.surface.base") == Rgba{0x12, 0x12, 0x11, 255});
    CHECK(t.colour("color.surface.raised") == Rgba{0x1C, 0x1C, 0x1A, 255});
    CHECK(t.colour("color.surface.scrim") == Rgba{0, 0, 0, 0x8C});
    CHECK(t.colour("color.text.primary") == Rgba{0xEC, 0xE8, 0xDC, 255});
    CHECK(t.colour("color.border.control") == Rgba{0x6E, 0x6A, 0x61, 255});
    CHECK(t.colour("color.control.track") == Rgba{0x2A, 0x2A, 0x27, 255});
    CHECK(t.colour("color.control.cap") == Rgba{0x2E, 0x2D, 0x29, 255});
    CHECK(t.colour("color.accent.default") == t.colour("color.text.primary"));  // no chrome hue
    CHECK(t.colour("color.state.feedback") == Rgba{0xEC, 0xE8, 0xDC, 255});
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
    // Night Desk: red retuned; dim and bright derived by §5.3 from the new raised surface.
    const SlotColours red = t.slot("palette.red");
    CHECK(red.base == Rgba{0xF5, 0x55, 0x55, 255});
    CHECK(red.dim == Rgba{0x4C, 0x29, 0x27, 255});
    CHECK(red.bright == Rgba{0xF8, 0x80, 0x80, 255});
    CHECK(red.onColor == t.colour("color.text.onColor"));
    CHECK(t.slot("white").base == Rgba{0xE6, 0xE2, 0xD6, 255});
    CHECK(t.slot("white").dim == Rgba{0x48, 0x48, 0x43, 255});
    CHECK(t.slot("yellow").base == Rgba{0xF2, 0xC2, 0x30, 255});
    CHECK(t.slot("blue").base == Rgba{0x5A, 0xB4, 0xFF, 255});
    CHECK(t.slot("teal").dim == Rgba{0x1F, 0x44, 0x3F, 255});
    CHECK(t.slot("teal").bright == Rgba{0x60, 0xDE, 0xD0, 255});
    for (const auto& s : slots) {
        CHECK(t.slot(s).onColor == Rgba{0x12, 0x12, 0x11, 255});
    }
}

TEST_CASE("design: component, type, space, radius, stroke and motion tokens", "[unit][design]") {
    const ResolvedTheme t = builtinDark();
    CHECK(t.number("component.knob.sweepDegrees") == 270.F);
    CHECK(t.number("component.knob.arcWidthRatio") == 0.08F);
    CHECK(t.number("component.fader.capWidth") == 40.F);
    CHECK(t.number("component.fader.tickCount") == 5.F);
    CHECK(t.number("component.button.lampHeight") == 4.F);
    CHECK(t.number("component.knob.pointerWidth") == 3.F);
    CHECK(t.hasNumber("component.knob.capDotExtra") == false);
    CHECK(t.number("component.xyPad.puckDiameter") == 28.F);
    CHECK(t.number("component.group.titleRowHeight") == 24.F);
    CHECK(t.number("component.chrome.inspectorWidth") == 300.F);  // the Night Desk side panel
    CHECK(t.number("component.chrome.stripHeight") == 56.F);
    CHECK(t.number("motion.duration.scribbleHold") == 1500.F);
    CHECK(t.number("component.chrome.endpointLabelWidth") == 72.F);
    CHECK(t.number("component.editor.gridDotAlpha") == 0.35F);
    CHECK(t.number("motion.duration.longPress") == 500.F);
    CHECK(t.number("component.control.labelRowHeight") == 18.F);
    CHECK(t.number("type.size.2xs") == 11.F);
    CHECK(t.number("type.size.3xl") == 34.F);
    CHECK(t.number("type.weight.semibold") == 600.F);
    CHECK(t.number("space.12") == 48.F);
    CHECK(t.number("radius.lg") == 6.F);
    CHECK(t.number("radius.md") == 3.F);
    CHECK(t.number("type.tracking.caps") == 0.08F);
    CHECK(t.number("stroke.regular") == 1.5F);
    CHECK(t.number("stroke.arc.max") == 8.F);
    CHECK(t.number("motion.duration.padDecay") == 180.F);
    CHECK(t.number("motion.duration.feedbackHold") == 200.F);
    CHECK(t.hasNumber("motion.duration.feedbackTick") == false);
}
