// Snapshots of every painter (DESIGN_SYSTEM.md §11), compared with toText.
#include "PaintTestUtil.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>

using namespace ms::presentation;
using namespace ms::presentation::testing;

namespace {
struct Spec {
    const char* type;
    const char* anatomy;
    float w, h;
    const char* label;
};

std::string dyn(const Spec& c, float v, ControlVisualState state) {
    const auto s = staticInput(c.w, c.h, c.label, c.anatomy);
    auto d = dynamicInput(s, v, state, "64");
    d.pressHighlight = v;
    d.padLevel = v;
    return paintDynamic(painter(c.type), d);
}
std::string stat(const Spec& c) {
    return paintStatic(painter(c.type), staticInput(c.w, c.h, c.label, c.anatomy));
}
}  // namespace

TEST_CASE("paint: Knob snapshots", "[unit][presentation]") {
    const Spec c{"knob", "", 88, 106, "Cut"};
    CHECK(stat(c) == R"(arc 44 54 r33.12 -2.36 2.36 stroke #2A2A27 5.76
ellipse 17.76 27.76 52.48 52.48 fill #1C1C1A
ellipse 18.26 28.26 51.48 51.48 stroke #36352F 1
text 0 0 88 18 "CUT" 12 medium #ECE8DC center
)");
    CHECK(dyn(c, 0.F, ControlVisualState::idle) == R"(line 37.51 60.49 27.3 70.7 stroke #ECE8DC 3
text 0 90 88 16 "64" 15 semibold #938E83 center
)");
    CHECK(dyn(c, 0.5F, ControlVisualState::idle) == R"(arc 44 54 r33.12 -2.36 0 stroke #38C8F0 5.76
line 44 44.82 44 30.38 stroke #ECE8DC 3
text 0 90 88 16 "64" 15 semibold #938E83 center
)");
    CHECK(dyn(c, 0.5F, ControlVisualState::touched) ==
          R"(arc 44 54 r33.12 -2.36 0 stroke #6AD6F4 5.76
line 44 44.82 44 30.38 stroke #ECE8DC 3
text 0 90 88 16 "64" 15 semibold #ECE8DC center
)");
    CHECK(dyn(c, 0.5F, ControlVisualState::feedback) ==
          R"(arc 44 54 r33.12 -2.36 0 stroke #38C8F0 5.76
line 44 44.82 44 30.38 stroke #ECE8DC 3
text 0 90 88 16 "64" 15 semibold #938E83 center
ellipse 72 22 4 4 fill #ECE8DC
)");
    CHECK(dyn(c, 1.F, ControlVisualState::idle) ==
          R"(arc 44 54 r33.12 -2.36 2.36 stroke #38C8F0 5.76
line 50.49 60.49 60.7 70.7 stroke #ECE8DC 3
text 0 90 88 16 "64" 15 semibold #938E83 center
)");
}

TEST_CASE("paint: FaderVertical snapshots", "[unit][presentation]") {
    const Spec c{"fader", "vertical", 64, 240, "Vol"};
    CHECK(stat(c) == R"(rrect 28 28 8 184 r2 fill #2A2A27
line 14 212 20 212 stroke #4A4842 1
line 14 166 20 166 stroke #4A4842 1
line 14 120 20 120 stroke #4A4842 1
line 14 74 20 74 stroke #4A4842 1
line 14 28 20 28 stroke #4A4842 1
text 0 222 64 18 "VOL" 12 medium #ECE8DC center
)");
    CHECK(dyn(c, 0.F, ControlVisualState::idle) == R"(rrect 12 202 40 20 r2 fill #2E2D29
rrect 12.5 202.5 39 19 r2 stroke #6E6A61 1
rect 16 211 32 2 fill #38C8F0
text 0 0 64 18 "64" 15 semibold #938E83 center
)");
    CHECK(dyn(c, 0.5F, ControlVisualState::idle) == R"(rrect 28 120 8 92 r2 fill #38C8F0
rrect 12 110 40 20 r2 fill #2E2D29
rrect 12.5 110.5 39 19 r2 stroke #6E6A61 1
rect 16 119 32 2 fill #38C8F0
text 0 0 64 18 "64" 15 semibold #938E83 center
)");
    CHECK(dyn(c, 0.5F, ControlVisualState::touched) == R"(rrect 28 120 8 92 r2 fill #6AD6F4
rrect 12 110 40 20 r2 fill #2E2D29
rrect 12.5 110.5 39 19 r2 stroke #ECE8DC 1
rect 16 119 32 2 fill #38C8F0
text 0 0 64 18 "64" 15 semibold #ECE8DC center
)");
    CHECK(dyn(c, 0.5F, ControlVisualState::feedback) == R"(rrect 28 120 8 92 r2 fill #38C8F0
rrect 12 110 40 20 r2 fill #2E2D29
rrect 12.5 110.5 39 19 r2 stroke #6E6A61 1
rect 16 119 32 2 fill #38C8F0
text 0 0 64 18 "64" 15 semibold #938E83 center
ellipse 56 4 4 4 fill #ECE8DC
)");
    CHECK(dyn(c, 1.F, ControlVisualState::idle) == R"(rrect 28 28 8 184 r2 fill #38C8F0
rrect 12 18 40 20 r2 fill #2E2D29
rrect 12.5 18.5 39 19 r2 stroke #6E6A61 1
rect 16 27 32 2 fill #38C8F0
text 0 0 64 18 "64" 15 semibold #938E83 center
)");
}

TEST_CASE("paint: FaderHorizontal snapshots", "[unit][presentation]") {
    const Spec c{"fader", "horizontal", 240, 64, "Vol"};
    CHECK(stat(c) == R"(rrect 10 37 220 8 r2 fill #2A2A27
line 10 23 10 29 stroke #4A4842 1
line 65 23 65 29 stroke #4A4842 1
line 120 23 120 29 stroke #4A4842 1
line 175 23 175 29 stroke #4A4842 1
line 230 23 230 29 stroke #4A4842 1
text 0 0 120 18 "VOL" 12 medium #ECE8DC left
)");
    CHECK(dyn(c, 0.F, ControlVisualState::idle) == R"(rrect 0 21 20 40 r2 fill #2E2D29
rrect 0.5 21.5 19 39 r2 stroke #6E6A61 1
rect 9 25 2 32 fill #38C8F0
text 120 0 120 18 "64" 15 semibold #938E83 right
)");
    CHECK(dyn(c, 0.5F, ControlVisualState::idle) == R"(rrect 10 37 110 8 r2 fill #38C8F0
rrect 110 21 20 40 r2 fill #2E2D29
rrect 110.5 21.5 19 39 r2 stroke #6E6A61 1
rect 119 25 2 32 fill #38C8F0
text 120 0 120 18 "64" 15 semibold #938E83 right
)");
    CHECK(dyn(c, 0.5F, ControlVisualState::touched) == R"(rrect 10 37 110 8 r2 fill #6AD6F4
rrect 110 21 20 40 r2 fill #2E2D29
rrect 110.5 21.5 19 39 r2 stroke #ECE8DC 1
rect 119 25 2 32 fill #38C8F0
text 120 0 120 18 "64" 15 semibold #ECE8DC right
)");
    CHECK(dyn(c, 0.5F, ControlVisualState::feedback) == R"(rrect 10 37 110 8 r2 fill #38C8F0
rrect 110 21 20 40 r2 fill #2E2D29
rrect 110.5 21.5 19 39 r2 stroke #6E6A61 1
rect 119 25 2 32 fill #38C8F0
text 120 0 120 18 "64" 15 semibold #938E83 right
ellipse 232 4 4 4 fill #ECE8DC
)");
    CHECK(dyn(c, 1.F, ControlVisualState::idle) == R"(rrect 10 37 220 8 r2 fill #38C8F0
rrect 220 21 20 40 r2 fill #2E2D29
rrect 220.5 21.5 19 39 r2 stroke #6E6A61 1
rect 229 25 2 32 fill #38C8F0
text 120 0 120 18 "64" 15 semibold #938E83 right
)");
}

TEST_CASE("paint: bipolar fader fills from the middle", "[unit][presentation]") {
    for (const bool vertical : {true, false}) {
        auto s = vertical ? staticInput(64, 240, "Vol", "vertical")
                          : staticInput(240, 64, "Vol", "horizontal");
        s.fillCentre = true;
        const auto at = [&](float v) {
            return paintDynamic(painter("fader"), dynamicInput(s, v, ControlVisualState::idle, ""));
        };
        const auto up = at(0.75F);
        const auto down = at(0.25F);
        CHECK(up != down);
        CHECK(at(0.5F).starts_with("line"));  // no fill at the middle: the detent comes first
        // the printed centre tick: twice as long, emphasis width, secondary ink
        CHECK(paintStatic(painter("fader"), s).find("stroke #ABA699 2") != std::string::npos);
        if (vertical) {
            CHECK(up.starts_with("rrect 28 74 8 46 r2 fill #38C8F0\n"
                                 "line 22 120 42 120 stroke #ECE8DC 2"));  // 120 up to 74, detent
            CHECK(down.starts_with("rrect 28 120 8 46 r2 fill #38C8F0"));  // 120 down to 166
        } else {
            CHECK(up.starts_with("rrect 120 37 55 8 r2 fill #38C8F0\n"
                                 "line 120 31 120 51 stroke #ECE8DC 2"));
            CHECK(down.starts_with("rrect 65 37 55 8 r2 fill #38C8F0"));
        }
    }
}

TEST_CASE("paint: bipolar knob arc runs from 12 o'clock", "[unit][presentation]") {
    auto s = staticInput(88, 106, "Pan", "");
    s.fillCentre = true;
    const auto at = [&](float v) {
        return paintDynamic(painter("knob"), dynamicInput(s, v, ControlVisualState::idle, ""));
    };
    CHECK(at(0.5F).find("arc") == std::string::npos);  // no arc at the middle
    CHECK(at(0.75F).starts_with("arc"));
    CHECK(at(0.25F).starts_with("arc"));
    CHECK(at(0.75F) != at(0.25F));
    CHECK(at(0.5F).starts_with("line 44 26.64 44 18 stroke #ECE8DC 2"));  // the detent at 12
}

TEST_CASE("paint: a stepped fader prints one tick per step", "[unit][presentation]") {
    auto s = staticInput(64, 240, "Vol", "vertical");
    s.stepTicks = 4;
    const auto stat = paintStatic(painter("fader"), s);
    CHECK(std::count(stat.begin(), stat.end(), '\n') == 1 + 4 + 1);
}

TEST_CASE("paint: a fader without style.variant draws the cap anatomy", "[unit][presentation]") {
    // Night Desk: `cap` is the default fader look (DATA_MODEL §4.3), slot + cap + printed ticks.
    for (const char* orientation : {"vertical", "horizontal"}) {
        const auto s = staticInput(64, 240, "Vol", orientation);
        REQUIRE(s.variant.empty());
        const auto stat = paintStatic(painter("fader"), s);
        CHECK(stat.find("r2 fill #2A2A27") != std::string::npos);        // the 8 pt slot
        CHECK(std::count(stat.begin(), stat.end(), '\n') == 1 + 5 + 1);  // + 5 ticks
        const auto dyn =
            paintDynamic(painter("fader"), dynamicInput(s, 0.5F, ControlVisualState::idle, ""));
        CHECK(dyn.find("fill #2E2D29") != std::string::npos);      // the cap body
        CHECK(dyn.find("stroke #6E6A61 1") != std::string::npos);  // its border
        CHECK((dyn.find("rect 16 119 32 2 fill #38C8F0") != std::string::npos ||
               dyn.find("2 32 fill #38C8F0") != std::string::npos));  // lamp-colour centre line
    }
}

TEST_CASE("paint: a held button reads apart from a lit one", "[unit][presentation]") {
    // U2: lit by the DAW = filled body, no ring; held by a finger = filled body with an
    // ivory ring around it; off = graphite body with an unlit lamp strip.
    const auto s = staticInput(88, 56, "Rec", "momentary");
    auto at = [&](float h, ControlVisualState state) {
        auto d = dynamicInput(s, h, state, "");
        d.pressHighlight = h;
        return paintDynamic(painter("button"), d);
    };
    const auto off = at(0, ControlVisualState::idle);
    const auto lit = at(1, ControlVisualState::feedback);
    const auto held = at(1, ControlVisualState::touched);
    CHECK(off.starts_with("rrect 0 0 88 56 r3 fill #1C1C1A"));  // surface.raised, not the hue
    CHECK(off.find("fill #224249") != std::string::npos);       // the lamp strip in dim
    CHECK(lit.starts_with("rrect 0 0 88 56 r3 fill #38C8F0"));
    CHECK(lit.find("#ECE8DC 2") == std::string::npos);  // no ring
    // The ring lies 2 pt outside the body; the body keeps its size (scene bleed).
    CHECK(held.starts_with("rrect -3 -3 94 62 r6 stroke #ECE8DC 2\n"
                           "rrect 0 0 88 56 r3 fill #38C8F0"));
    CHECK(held != lit);
}

TEST_CASE("paint: Button snapshots", "[unit][presentation]") {
    const Spec c{"button", "momentary", 88, 56, "Go"};
    CHECK(stat(c) == R"()");
    CHECK(dyn(c, 0.F, ControlVisualState::idle) == R"(rrect 0 0 88 56 r3 fill #1C1C1A
rrect 0.5 0.5 87 55 r2.5 stroke #36352F 1
rrect 8 6 72 4 r1 fill #224249
text 8 0 72 56 "GO" 12 medium #ECE8DC center
)");
    CHECK(dyn(c, 0.5F, ControlVisualState::idle) == R"(rrect 0 0 88 56 r3 fill #2A7285
rrect 0.5 0.5 87 55 r2.5 stroke #36352F 1
rrect 8 6 72 4 r1 fill #468C9F
text 8 0 72 56 "GO" 12 medium #121211 center
)");
    CHECK(dyn(c, 0.5F, ControlVisualState::touched) == R"(rrect -3 -3 94 62 r6 stroke #ECE8DC 2
rrect 0 0 88 56 r3 fill #2A7285
rrect 0.5 0.5 87 55 r2.5 stroke #36352F 1
rrect 8 6 72 4 r1 fill #468C9F
text 8 0 72 56 "GO" 12 medium #121211 center
)");
    CHECK(dyn(c, 0.5F, ControlVisualState::feedback) == R"(rrect 0 0 88 56 r3 fill #2A7285
rrect 0.5 0.5 87 55 r2.5 stroke #36352F 1
rrect 8 6 72 4 r1 fill #468C9F
text 8 0 72 56 "GO" 12 medium #121211 center
ellipse 80 4 4 4 fill #ECE8DC
)");
    CHECK(dyn(c, 1.F, ControlVisualState::idle) == R"(rrect 0 0 88 56 r3 fill #38C8F0
rrect 8 6 72 4 r1 fill #6AD6F4
text 8 0 72 56 "GO" 12 medium #121211 center
)");
}

TEST_CASE("paint: XyPad snapshots", "[unit][presentation]") {
    const Spec c{"xyPad", "", 240, 258, "XY"};
    CHECK(stat(c) == R"(rrect 0 0 240 240 r3 fill #0A0A09
rrect 0.5 0.5 239 239 r2.5 stroke #36352F 1
rect 59 59 2 2 fill #938E83
rect 59 119 2 2 fill #938E83
rect 59 179 2 2 fill #938E83
rect 119 59 2 2 fill #938E83
rect 119 119 2 2 fill #938E83
rect 119 179 2 2 fill #938E83
rect 179 59 2 2 fill #938E83
rect 179 119 2 2 fill #938E83
rect 179 179 2 2 fill #938E83
text 0 240 240 18 "XY" 12 medium #ECE8DC center
)");
    CHECK(dyn(c, 0.F, ControlVisualState::idle) == R"(line 0 240 240 240 stroke #38C8F099 1
line 0 0 0 240 stroke #38C8F099 1
ellipse -13 227 26 26 stroke #38C8F0 2
ellipse -5 235 10 10 fill #38C8F0
text 8 8 224 18 "64" 12 medium mono #ABA699 left
)");
    CHECK(dyn(c, 0.5F, ControlVisualState::idle) == R"(line 0 120 240 120 stroke #38C8F099 1
line 120 0 120 240 stroke #38C8F099 1
ellipse 107 107 26 26 stroke #38C8F0 2
ellipse 115 115 10 10 fill #38C8F0
text 8 8 224 18 "64" 12 medium mono #ABA699 left
)");
    CHECK(dyn(c, 0.5F, ControlVisualState::touched) == R"(line 0 120 240 120 stroke #38C8F0 1
line 120 0 120 240 stroke #38C8F0 1
ellipse 107 107 26 26 stroke #ECE8DC 2
ellipse 115 115 10 10 fill #38C8F0
text 8 8 224 18 "64" 12 medium mono #ABA699 left
)");
    CHECK(dyn(c, 0.5F, ControlVisualState::feedback) == R"(line 0 120 240 120 stroke #38C8F099 1
line 120 0 120 240 stroke #38C8F099 1
ellipse 107 107 26 26 stroke #38C8F0 2
ellipse 115 115 10 10 fill #38C8F0
text 8 8 224 18 "64" 12 medium mono #ABA699 left
ellipse 232 4 4 4 fill #ECE8DC
)");
    CHECK(dyn(c, 1.F, ControlVisualState::idle) == R"(line 0 0 240 0 stroke #38C8F099 1
line 240 0 240 240 stroke #38C8F099 1
ellipse 227 -13 26 26 stroke #38C8F0 2
ellipse 235 -5 10 10 fill #38C8F0
text 8 8 224 18 "64" 12 medium mono #ABA699 left
)");
}

TEST_CASE("paint: DrumPad snapshots", "[unit][presentation]") {
    const Spec c{"drumPad", "", 96, 96, "Kick"};
    CHECK(stat(c) == R"()");
    CHECK(dyn(c, 0.F, ControlVisualState::idle) == R"(rrect 0 0 96 96 r3 fill #224249
text 8 8 80 18 "KICK" 12 medium #ECE8DC left
text 8 70 80 18 "64" 15 semibold #ECE8DC right
)");
    CHECK(dyn(c, 0.5F, ControlVisualState::idle) == R"(rrect 0 0 96 96 r3 fill #3B7685
text 8 8 80 18 "KICK" 12 medium #121211 left
text 8 70 80 18 "64" 15 semibold #121211 right
)");
    CHECK(dyn(c, 0.5F, ControlVisualState::touched) == R"(rrect 0 0 96 96 r3 fill #3B7685
text 8 8 80 18 "KICK" 12 medium #121211 left
text 8 70 80 18 "64" 15 semibold #121211 right
)");
    CHECK(dyn(c, 0.5F, ControlVisualState::feedback) == R"(rrect 0 0 96 96 r3 fill #3B7685
text 8 8 80 18 "KICK" 12 medium #121211 left
text 8 70 80 18 "64" 15 semibold #121211 right
ellipse 88 4 4 4 fill #ECE8DC
)");
    CHECK(dyn(c, 1.F, ControlVisualState::idle) == R"(rrect 0 0 96 96 r3 fill #6AD6F4
text 8 8 80 18 "KICK" 12 medium #121211 left
text 8 70 80 18 "64" 15 semibold #121211 right
)");
}

TEST_CASE("paint: Label snapshots", "[unit][presentation]") {
    const Spec c{"label", "", 120, 24, "Hello"};
    CHECK(stat(c) == R"(text 0 0 120 24 "Hello" 12 medium #ECE8DC left
)");
    CHECK(dyn(c, 0.5F, ControlVisualState::idle).empty());
}

TEST_CASE("paint: Group snapshots", "[unit][presentation]") {
    const Spec c{"group", "", 320, 240, "Mixer"};
    CHECK(stat(c) == R"(text 0 0 320 24 "MIXER" 12 medium #ABA699 left rule stroke #36352F 1 gap 8
)");
    CHECK(dyn(c, 0.5F, ControlVisualState::idle).empty());
}

TEST_CASE("paint: a label that does not fit is truncated, and a short frame hides the row",
          "[unit][presentation]") {
    const auto& p = painter("knob");
    auto text = paintStatic(p, staticInput(56, 74, "A very long label indeed"));
    CHECK(text.find("\"A VERY \xE2\x80\xA6\"") != std::string::npos);  // 8 glyphs fit in 56 pt
    // a 40 pt frame has no room for body plus label row: no label text, the dial fills the frame
    text = paintStatic(p, staticInput(56, 40, "Cut"));
    CHECK(text.find("text") == std::string::npos);
}

TEST_CASE("paint: keyboard lights sounding keys, shows the octave and its limits",
          "[unit][presentation]") {
    auto s = staticInput(384, 200, "");
    s.lowNote = 60;
    s.highNote = 72;
    auto d = dynamicInput(s, 0, ControlVisualState::idle, "");
    d.notes.set(61);  // C#3 sounding
    const auto text = paintDynamic(painter("keyboard"), d);
    CHECK(text.find("\"C3\" 15 semibold") != std::string::npos);             // readout, value font
    CHECK(text.find("\"C4\" 11 medium mono #5A564D") != std::string::npos);  // octave label on C4
    CHECK(text.find("fill #38C8F0") != std::string::npos);                   // the lit key
    CHECK(text.find("#57544D") == std::string::npos);                        // both buttons enabled
    d.octave = 4;  // the top: + disabled, readout C7
    d.notes.reset();
    const auto top = paintDynamic(painter("keyboard"), d);
    CHECK(top.find("\"C7\" 15 semibold") != std::string::npos);
    CHECK(top.find("\"+\" 15 semibold #57544D") != std::string::npos);
    CHECK(top.find("fill #38C8F0") == std::string::npos);
}

TEST_CASE("paint: keyboard HOLD cell is lit when on", "[unit][presentation]") {
    auto s = staticInput(384, 200, "");
    s.lowNote = 60;
    s.highNote = 72;
    auto d = dynamicInput(s, 0, ControlVisualState::idle, "");
    const auto off = paintDynamic(painter("keyboard"), d);
    CHECK(off.find("\"HOLD\" 15 semibold #") != std::string::npos);
    CHECK(off.find("\"HOLD\" 15 semibold #121211") == std::string::npos);
    d.hold = true;
    const auto on = paintDynamic(painter("keyboard"), d);
    CHECK(on.find("\"HOLD\" 15 semibold #121211") != std::string::npos);  // text.onColor
    CHECK(on.find("rrect 330 2 52 28 r3 fill #38C8F0") !=
          std::string::npos);  // the cell, slot.base
}

TEST_CASE("paint: padGrid names its pads and lights sounding ones", "[unit][presentation]") {
    auto s = staticInput(240, 272, "");
    s.lowNote = 36;
    s.highNote = 51;
    auto d = dynamicInput(s, 0, ControlVisualState::idle, "");
    d.notes.set(36);
    const auto text = paintDynamic(painter("padGrid"), d);
    CHECK(text.find("rect 2 214 42 56 r3 fill #6AD6F4") != std::string::npos);  // C1, lit
    CHECK(text.find("text 8 247.5 30 16.5 \"C1\" 11 medium mono #121211") !=
          std::string::npos);                          // bottom-left, value face, onColor while lit
    CHECK(text.find("\"D#2\"") != std::string::npos);  // 51, top-right
    CHECK(text.find("\"C1\xE2\x80\x93"
                    "D#2\"") != std::string::npos);  // the bank readout
    d.octave = 1;
    CHECK(paintDynamic(painter("padGrid"), d)
              .find("\"E2\xE2\x80\x93"
                    "G3\"") != std::string::npos);  // 52..67
}

TEST_CASE(
    "paint: padGrid REPEAT cell is lit when on, every rate shows on the strip, the current one lit",
    "[unit][presentation]") {
    auto s = staticInput(272, 272, "");
    s.lowNote = 36;
    s.highNote = 51;
    auto d = dynamicInput(s, 0, ControlVisualState::idle, "");
    const auto off = paintDynamic(painter("padGrid"), d);
    CHECK(off.find("\"RPT\" 15 semibold #") != std::string::npos);
    CHECK(off.find("\"RPT\" 15 semibold #121211") == std::string::npos);
    for (const char* label : {"1/32", "1/16T", "1/16", "1/8T", "1/8", "1/4"}) {
        CHECK(off.find(std::string{"\""} + label + "\"") != std::string::npos);
    }
    CHECK(off.find("ellipse") == std::string::npos);                     // no sync dot
    CHECK(off.find("rrect 218 68 52 30 r3 fill") == std::string::npos);  // 1/32 is not lit
    d.repeat = true;
    d.repeating = true;
    d.rate = 2;
    d.synced = true;
    const auto on = paintDynamic(painter("padGrid"), d);
    CHECK(on.find("\"RPT\" 15 semibold #121211") != std::string::npos);   // text.onColor
    CHECK(on.find("\"1/8T\" 15 semibold #121211") != std::string::npos);  // lit rate cell
    CHECK(on.find("ellipse") != std::string::npos);                       // the clock-sync dot
}

TEST_CASE("paint: keyboard ARP cell is lit when on", "[unit][presentation]") {
    auto s = staticInput(384, 200, "");
    s.lowNote = 60;
    s.highNote = 72;
    auto d = dynamicInput(s, 0, ControlVisualState::idle, "");
    const auto off = paintDynamic(painter("keyboard"), d);
    CHECK(off.find("\"ARP\" 15 semibold #121211") == std::string::npos);
    d.arp = true;
    const auto on = paintDynamic(painter("keyboard"), d);
    CHECK(on.find("\"ARP\" 15 semibold #121211") != std::string::npos);  // text.onColor
}

TEST_CASE("paint: sceneMorph shows letters, rings the selected slot, tags L and R, moves the thumb",
          "[unit][presentation]") {
    auto s = staticInput(360, 120, "");
    s.slots = 4;
    s.filledSlots = 0b0111;  // preset-1..3
    s.sceneA = 1;
    s.sceneB = 3;
    s.selected = 2;
    CHECK(paintStatic(painter("sceneMorph"), s) == R"(rrect 2 2 86 72 r3 fill #224249
text 2 2 86 72 "A" 15 semibold #ECE8DC center
text 6 6 78 22.5 "L" 11 medium mono #ECE8DC left
rrect 92 2 86 72 r3 fill #224249
rrect 93 3 84 70 r3 stroke #38C8F0 2
text 92 2 86 72 "B" 15 semibold #ECE8DC center
rrect 182 2 86 72 r3 fill #224249
text 182 2 86 72 "C" 15 semibold #ECE8DC center
text 186 6 78 22.5 "R" 11 medium mono #ECE8DC left
rrect 272 2 86 72 r3 fill #1C1C1A
text 272 2 86 72 "D" 15 semibold #57544D center
rrect 44 94 272 8 r2 fill #2A2A27
rrect 2 78 40 40 r3 fill #1C1C1A
rrect 2.5 78.5 39 39 r3 stroke #6E6A61 1
text 2 78 40 40 "A" 15 semibold #ECE8DC center
rrect 318 78 40 40 r3 fill #1C1C1A
rrect 318.5 78.5 39 39 r3 stroke #6E6A61 1
text 318 78 40 40 "C" 15 semibold #ECE8DC center
)");
    const auto thumb = [&](float at) {
        return paintDynamic(painter("sceneMorph"),
                            dynamicInput(s, at, ControlVisualState::idle, ""));
    };
    CHECK(thumb(0.F) == R"(rrect 44 82 20 32 r2 fill #2E2D29
rrect 44.5 82.5 19 31 r2 stroke #6E6A61 1
)");
    CHECK(thumb(1.F).starts_with("rrect 296 82 20 32 r2"));
}
